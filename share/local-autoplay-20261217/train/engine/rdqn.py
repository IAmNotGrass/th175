"""One recurrent Double DQN per character. Only the supervisor imports PyTorch."""
from __future__ import annotations

import copy
import hashlib
import json
import math
from pathlib import Path

import torch
from torch import nn
from torch.nn import functional as F

from .rdqn_policy import DIMS, WIDTH, ACTIONS, export, fingerprint

WINDOW, BURN = 16, 4
SCALE = 200.
SYNC = 100


def encode(states):
    # Inverse of runtime.nut state_id, most significant digit is chapter 1..8.
    values=[]
    for radix in reversed(DIMS[1:]):
        values.append(states.remainder(radix))
        states=states.div(radix, rounding_mode='floor')
    values.append(states-1)
    offsets=[]
    for d in DIMS:
        offsets.append(sum(DIMS[:len(offsets)]))
    idx=torch.stack(values[::-1],-1)+states.new_tensor(offsets)
    out=torch.zeros((*states.shape,sum(DIMS)),device=states.device)
    return out.scatter_(-1,idx,1.)


class Network(nn.Module):
    def __init__(self):
        super().__init__()
        self.project=nn.Linear(sum(DIMS),WIDTH)
        self.gru=nn.GRU(WIDTH,WIDTH,batch_first=True)
        self.head=nn.Linear(WIDTH,ACTIONS)

    def forward(self,x):
        features=F.relu(self.project(x))
        return self.head(self.gru(features)[0])


def clips(rows):
    """Never splice different lives, phases, actor runs or missing frames."""
    chain=[]
    def windows():
        for i in range(0,len(chain),WINDOW):
            start=max(0,i-BURN)
            yield chain[start:i+WINDOW],i-start
    for r in rows:
        if chain:
            prev=chain[-1]
            if (prev['terminal'] or prev['next']!=r['s'] or
                    r['frame']-r['duration']!=prev['frame']):
                yield from windows()
                chain=[]
        chain.append(r)
    yield from windows()


def targets(online,target,masks,reward,discount):
    """Online net selects a legal action. Frozen target net prices it."""
    legal=masks.unsqueeze(-1).bitwise_and(1<<torch.arange(ACTIONS,device=masks.device))!=0
    best=online.detach().masked_fill(~legal,-torch.inf).argmax(-1,keepdim=True)
    return reward+discount*target.detach().gather(-1,best).squeeze(-1)


def dataset(models,gamma):
    size=WINDOW+BURN
    ids=[];states=[];actions=[];rewards=[];discounts=[];masks=[];valid=[]
    for model in models:
        for ep in model['buffer']:
            for rows,burn in clips(ep['transitions']):
                n=len(rows)
                if not n:continue
                pad=size-n
                ids.append(ep['episodeId']+'/'+str(rows[-1]['frame']))
                states.append([r['s'] for r in rows]+[rows[-1]['next'] if not rows[-1]['terminal'] else rows[-1]['s']]+[rows[-1]['s']]*pad)
                actions.append([r['a'] for r in rows]+[0]*pad)
                rewards.append([r['r']/SCALE for r in rows]+[0.]*pad)
                discounts.append([0. if r['terminal'] else gamma**(r['duration']/24.) for r in rows]+[0.]*pad)
                masks.append([r['nextMask'] for r in rows]+[0]*pad)
                valid.append([0.]*burn+[1.]*(n-burn)+[0.]*pad)
    if not ids:raise ValueError('No training trajectories')
    states=torch.tensor(states,dtype=torch.long)
    if states.min()<math.prod(DIMS[1:]) or states.max()>=9*math.prod(DIMS[1:]):
        raise ValueError('Incompatible chapter encoding')
    return ids,[states,*(torch.tensor(x) for x in (actions,rewards,discounts,masks,valid))]


def fit(cfg,stage,practice,*,steps=48,warm=False):
    """Warm-start from all available chapters, then prioritize the active chapter."""
    root=cfg.run_root
    folder=root/'rdqn'
    folder.mkdir(exist_ok=True)
    path=folder/'train.pt'
    if warm and path.exists():raise ValueError('Refusing to overwrite trained network')
    if not warm and not path.exists():raise ValueError('Missing neural checkpoint')
    if list(cfg.search.palette)!=list(range(ACTIONS)):raise ValueError('Action palette mismatch')
    device='cuda' if torch.cuda.is_available() else 'cpu'
    torch.set_num_threads(2)
    seed=int(hashlib.sha256(cfg.role.encode()).hexdigest()[:7],16)
    torch.manual_seed(seed)
    online=Network().to(device)
    target=copy.deepcopy(online).eval().requires_grad_(False)
    # deepcopy separates cuDNN's flat recurrent parameter storage.
    target.gru.flatten_parameters()
    optimizer=torch.optim.AdamW(online.parameters(),lr=.002,weight_decay=.0001)
    priority={};updates=0;last={}
    if not warm:
        old=torch.load(path,map_location='cpu',weights_only=True)
        if old['identity']!=cfg.identity or old['role']!=cfg.role:raise ValueError('Network identity mismatch')
        online.load_state_dict(old['online'])
        target.load_state_dict(old['target'])
        optimizer.load_state_dict(old['optimizer'])
        updates,priority,last=old['updates'],old['priority'],old['last']
    active=root/(f'practice/stage-{stage}' if practice else 'campaign')/'model.json'
    paths=sorted(root.glob('practice/stage-*/model.json'))+list(root.glob('campaign/model.json'))
    if not warm:
        paths=[active]+[p for p in paths if p!=active]
    models=[json.loads(p.read_text(encoding='utf-8')) for p in paths]
    if any(m['identity']!=cfg.identity or m['palette']!=list(cfg.search.palette) for m in models):
        raise ValueError('Foreign experience')
    if not warm:
        key=str(active.relative_to(root))
        gen=models[0]['generation']
        if not models[0].get('lastNewTransitions') or last.get(key)==gen:return
        last[key]=gen
        # Keep a small rehearsal set from prior chapters to limit forgetting.
        for m in models[1:]:
            m['buffer']=m['buffer'][-3:]
    ids,data=dataset(models,cfg.search.replay_gamma)
    torch.manual_seed(seed+updates)
    x,action,reward,discount,mask,valid=[v.to(device) for v in data]
    x=encode(x)
    maximum=max(priority.values(),default=1.)
    priorities=torch.tensor([priority.get(i,maximum) for i in ids],device=device)
    losses=[]
    for _ in range(steps):
        mass=priorities.pow(.6)
        idx=torch.multinomial(mass,64,replacement=True)
        weight=(mass[idx]/mass.min()).pow(-min(1.,.4+.6*updates/20000))
        weight=weight/weight.max()
        q=online(x[idx])
        with torch.no_grad():
            y=targets(q[:,1:],target(x[idx])[:,1:],mask[idx],reward[idx],discount[idx])
        pred=q[:,:-1].gather(-1,action[idx].unsqueeze(-1)).squeeze(-1)
        keep=valid[idx]
        td=F.smooth_l1_loss(pred,y,reduction='none')
        loss=((td*keep).sum(1)/keep.sum(1)*weight).mean()
        optimizer.zero_grad(set_to_none=True)
        loss.backward()
        nn.utils.clip_grad_norm_(online.parameters(),5.,error_if_nonfinite=True)
        optimizer.step()
        updates+=1
        with torch.no_grad():
            err=(pred-y).abs()*keep
            p=.8*err.amax(1)+.2*err.sum(1)/keep.sum(1)+.01
            priorities.scatter_reduce_(0,idx,p,reduce='amax',include_self=False)
            losses.append(loss.detach())
            if updates%SYNC==0:target.load_state_dict(online.state_dict())
    loss=float(torch.stack(losses).mean())
    if not math.isfinite(loss):raise ValueError('Invalid training loss')
    # Keep priority metadata bounded across stage changes.
    priority=dict(zip(ids,priorities.cpu().tolist()))
    params=export(online.state_dict())
    doc=dict(identity=cfg.identity,role=cfg.role,updates=updates,params=params)
    doc['sha256']=fingerprint(doc)
    tmp=path.with_suffix('.tmp')
    torch.save(dict(identity=cfg.identity,role=cfg.role,updates=updates,online=online.state_dict(),
               target=target.state_dict(),optimizer=optimizer.state_dict(),priority=priority,last=last,
               deploy=doc),tmp)
    tmp.replace(path)
    deploy=folder/'actor.json'
    tmp=deploy.with_suffix('.tmp')
    tmp.write_text(json.dumps(doc,allow_nan=False,separators=(',',':')),encoding='utf-8')
    tmp.replace(deploy)
    print(f'[AE3 RDQN] {cfg.role} device={device} windows={len(ids)} steps={updates} '
          f'loss={loss:.5f} weights={doc["sha256"][:12]}',flush=True)
    return doc
