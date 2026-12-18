"""Neural-only GRU model, exact narrow-to-wide initialization and inference."""
import copy, hashlib, json, os, socket, select, struct, threading, time
from pathlib import Path
import numpy as np
import torch
from torch import nn
from torch.nn import functional as F
from engine import rdqn as old
from engine.rdqn_policy import DIMS, ACTIONS
# An attack and an evade can be separated by less than 1e-4.
# Disable reduced precision in both the migrated GRU and its linear layers.
torch.backends.cudnn.allow_tf32=False
torch.backends.cuda.matmul.allow_tf32=False
BASE=sum(DIMS)
EXTRA=96
WIDTH=128
assert BASE==60
SCHEMA='wide-156-128x2-v1'

class Network(nn.Module):
    def __init__(self):
        super().__init__()
        self.project=nn.Linear(BASE+EXTRA,WIDTH)
        self.gru=nn.GRU(WIDTH,WIDTH,batch_first=True)
        self.second=nn.GRU(WIDTH,WIDTH,batch_first=True)
        self.head=nn.Linear(WIDTH,ACTIONS)

    def forward(self,x,h=None):
        y,g=self.gru(F.relu(self.project(x)),None if h is None else h[:1])
        z,k=self.second(y,None if h is None else h[1:])
        return self.head(y+z),torch.cat((g,k),0)

def expand_tensor(name,dst,src):
    w=src['project.bias'].shape[0]
    if name.startswith('second.'):
        dst[2*WIDTH:].zero_()
    elif name.startswith('gru.'):
        for gate in range(3):
            d=dst[gate*WIDTH:gate*WIDTH+w]
            d.zero_()
            v=src[name][gate*w:(gate+1)*w]
            if d.dim()==2:d[:,:w].copy_(v)
            else:d.copy_(v)
    elif name=='project.weight':
        dst[:w].zero_()
        dst[:w,:BASE].copy_(src[name])
    elif name=='project.bias':dst[:w].copy_(src[name])
    elif name=='head.weight':
        dst.zero_()
        dst[:,:w].copy_(src[name])
    else:dst.copy_(src[name])

@torch.no_grad()
def widen(src):
    model=Network()
    for name,w in model.named_parameters():expand_tensor(name,w,src)
    return model

def sha(model):
    h=hashlib.sha256(SCHEMA.encode())
    for t in model.state_dict().values():h.update(t.detach().cpu().numpy().tobytes())
    return h.hexdigest()

def save(dst,value):
    temp=dst.with_suffix('.tmp')
    torch.save(value,temp)
    temp.replace(dst)

def migrate(path,dst):
    prev=torch.load(path,map_location='cpu',weights_only=True)
    torch.manual_seed(prev['updates']+3)
    net=widen(prev['online'])
    target=widen(prev['target'])
    legacy=old.Network()
    legacy.load_state_dict(prev['online'])
    ref=torch.rand(8,80,BASE)
    test=torch.cat((ref,torch.rand(8,80,EXTRA)),2)
    with torch.inference_mode():
        diff=(net(test)[0]-legacy(ref)).abs().max().item()
        assert diff<1e-4,diff
    # Preserve the moments of the inherited subnetwork, initialize new weights cold.
    opt=torch.optim.AdamW(net.parameters(),lr=0.0001,weight_decay=0.0001)
    oldopt=prev['optimizer']
    names=list(dict(legacy.named_parameters()))
    oldstate={n:oldopt['state'][i] for n,i in zip(names,oldopt['param_groups'][0]['params'])}
    for name,w in net.named_parameters():
        if name not in oldstate:continue
        history=oldstate[name]
        state=opt.state[w]
        state['step']=history['step'].clone()
        for key in ('exp_avg','exp_avg_sq'):
            buf=torch.zeros_like(w)
            expand_tensor(name,buf,{n:p[key] for n,p in oldstate.items()})
            state[key]=buf
    value=dict(schema=SCHEMA,role=prev['role'],identity=prev['identity'],online=net.state_dict(),
               target=target.state_dict(),optimizer=opt.state_dict(),updates=prev['updates'],
               initial=prev['updates'],oldHash=prev['deploy']['sha256'],sha256=sha(net))
    save(dst,value)
    return diff,value['sha256']

def restore(path,role,identity):
    info=torch.load(path,map_location='cpu',weights_only=True)
    assert (info['schema'],info['role'],info['identity'])==(SCHEMA,role,identity)
    m=Network()
    m.load_state_dict(info['online'])
    assert sha(m)==info['sha256']
    return m.cuda(),info

def encode(codes):
    # The 14 bin values are encoded in the same order as the original model.
    v=np.asarray(codes,dtype=np.int64)
    out=np.zeros((*v.shape,BASE),dtype=np.float32)
    off=BASE
    flat=out.reshape(-1,BASE)
    rows=np.arange(len(flat))
    for i in range(len(DIMS)-1,-1,-1):
        off-=DIMS[i]
        k=v%DIMS[i] if i else v-1
        if not i and (k.min()<0 or k.max()>=DIMS[0]):raise ValueError('stage out of range')
        flat[rows,off+k.ravel()]=1.
        v=v//DIMS[i]
    return out

class Server:
    """A batch belongs to one role. No hidden state crosses a fork or episode."""
    def __init__(self,path,width,actor=None):
        self.actor=actor
        self.sock=socket.socket(socket.AF_UNIX,socket.SOCK_SEQPACKET)
        self.path=str(path)
        self.width=width
        self.sock.bind(self.path)
        os.chmod(path,0o600)
        self.sock.listen(width+1)
        self.stop=threading.Event()
        self.stats=[0,0,0]
        self.error=None
        self.net=None
        self.thread=threading.Thread(target=self.serve,daemon=True)
        self.thread.start()
    def begin(self,net):
        self.net=net.eval()
        if self.actor is not None:self.actor.begin(net)
        else:self.hidden=torch.zeros((2,self.width,WIDTH),device='cuda')
        self.log=[[] for i in range(self.width)]
        self.stats=[0,0,0]
        torch.cuda.current_stream().synchronize()
    def close(self):
        self.stop.set()
        self.thread.join(3)
        self.sock.close()
        Path(self.path).unlink(missing_ok=True)
    @torch.inference_mode()
    def serve(self):
        clients=set()
        try:
            while not self.stop.is_set():
                ready=select.select([self.sock,*clients],[],[],.1)[0]
                if self.sock in ready:
                    clients.add(self.sock.accept()[0])
                    ready.remove(self.sock)
                if not ready:continue
                if len(ready)<len(clients):
                    ready+=select.select(list(clients-set(ready)),[],[],.00035)[0]
                rows=[]
                for c in ready:
                    raw=c.recv(401)
                    if not raw:
                        clients.remove(c)
                        c.close()
                        continue
                    if len(raw)!=400:raise ValueError('bad packet')
                    idx,code,mask,reset=struct.unpack_from('=iiii',raw)
                    assert 0<=idx<self.width and 0<mask<64
                    obs=np.frombuffer(raw,dtype=np.float32,count=EXTRA,offset=16)
                    assert np.isfinite(obs).all()
                    self.log[idx].append((code,obs,mask,reset))
                    rows.append((idx,code,mask,reset,obs,c))
                if not rows:continue
                ids,codes,masks,reset,obs,conns=zip(*rows)
                assert len(set(ids))==len(ids)
                # Use a fixed GEMM shape, independent of socket arrival order.
                x=np.zeros((self.width,BASE+EXTRA),np.float32)
                loc=np.array(ids)
                x[loc,:BASE]=encode(codes)
                x[loc,BASE:]=np.asarray(obs)
                flags=np.ones(self.width,dtype=np.float32)
                flags[loc]=1.-np.asarray(reset)
                if self.actor is not None:
                    vals=self.actor.infer(x,flags,loc)
                else:
                    scores,nxt=self.net(torch.from_numpy(x).cuda().unsqueeze(1),
                                        self.hidden*torch.from_numpy(flags).cuda().view(1,-1,1))
                    for i in ids:self.hidden[:,i].copy_(nxt[:,i])
                    vals=scores[:,0].cpu().numpy()[loc]
                if not np.isfinite(vals).all():raise ValueError('invalid prediction')
                legal=(np.asarray(masks)[:,None] & (1<<np.arange(ACTIONS)))!=0
                choices=np.where(legal,vals,-np.inf).argmax(1)
                self.stats[0]+=1
                self.stats[1]+=len(rows)
                self.stats[2]=max(self.stats[2],len(rows))
                for c,a in zip(conns,choices):c.sendall(struct.pack('=i',int(a)))
        except Exception as e:
            self.error=repr(e)
            print('INFERENCE_ERROR',self.error,flush=True)
        finally:
            for c in clients:c.close()
