"""Per-role, persistent replay. Windows never cross terminal or actor boundaries."""
import hashlib, sqlite3, zlib, math
from collections import OrderedDict
import numpy as np
import torch
from late_practice import focus
from torch.nn import functional as F
from wide_net import BASE,EXTRA,restore,sha,save,encode,SCHEMA
from engine.rdqn import SCALE,SYNC,targets
from pathlib import Path

WINDOW=64
BURN=16
LIMIT=500000
ELITE=100000
DT=np.dtype([('s','<i4'),('next','<i4'),('a','u1'),('legal','u1'),('r','<f4'),('d','<f4'),
             ('x','<f2',EXTRA),('nx','<f2',EXTRA)])

def segments(rows):
    chain=[]
    for r in rows:
        if chain and (chain[-1]['terminal'] or chain[-1]['next']!=r['s'] or
                      chain[-1]['frame']!=r['frame']-r['duration']):
            yield chain
            chain=[]
        chain.append(r)
    if chain:yield chain

def windows(rows):
    for chain in segments(rows):
        arr=np.zeros(len(chain),dtype=DT)
        for i,r in enumerate(chain):
            assert r['mask']&(1<<r['a'])
            term=r['terminal']
            arr[i]=(r['s'],r['s'] if term else r['next'],r['a'],r['nextMask'],
                    r['r']/SCALE,0 if term else .95**(r['duration']/24.),r['x'],r['x'] if term else r['nx'])
        for j in range(0,len(chain),WINDOW):
            start=max(0,j-BURN)
            yield arr[start:j+WINDOW],j-start

def open_db(path,role,identity):
    con=sqlite3.connect(path,timeout=20)
    con.executescript("""
    CREATE TABLE IF NOT EXISTS schema_id(id TEXT PRIMARY KEY);
    CREATE TABLE IF NOT EXISTS clips(
        id INTEGER PRIMARY KEY AUTOINCREMENT, sig TEXT UNIQUE NOT NULL, stage INTEGER,
        n INTEGER, burn INTEGER, elite INTEGER, quality REAL, priority REAL, data BLOB);
    CREATE INDEX IF NOT EXISTS bucket ON clips(elite,id);
    """)
    key=SCHEMA+'-'+role+'-'+identity
    con.execute('INSERT OR IGNORE INTO schema_id VALUES(?)',(key,))
    if con.execute('SELECT id FROM schema_id').fetchall()!=[(key,)]:
        con.close()
        raise ValueError('mixed replay identities')
    con.commit()
    return con

def trim(con):
    for bucket,limit in [(0,LIMIT-ELITE),(1,ELITE)]:
        over=con.execute('SELECT coalesce(sum(n),0) FROM clips WHERE elite=?',(bucket,)).fetchone()[0]-limit
        if over<=0:continue
        order='quality,id' if bucket else 'id'
        drop=[]
        for i,n in con.execute('SELECT id,n FROM clips WHERE elite=? ORDER BY '+order,(bucket,)):
            drop.append((i,))
            over-=n
            if over<=0:break
        con.executemany('DELETE FROM clips WHERE id=?',drop)

def ingest(con,stage,samples):
    leader=max(samples,key=lambda z:z[1]['score'])[1]
    ids=set()
    count=0
    with con:
        for ep,run in samples:
            elite=run['clear'] or (run is leader and len(samples)>=2)
            quality=100*int(run['clear'])+run['score'][2]+run['score'][3]+max(0,run['hp'])*.002
            for arr,burn in windows(ep['transitions']):
                raw=arr.tobytes()
                sig=hashlib.sha256(bytes([burn])+raw).hexdigest()
                cursor=con.execute('INSERT OR IGNORE INTO clips(sig,stage,n,burn,elite,quality,priority,data) VALUES(?,?,?,?,?,?,?,?)',
                    (sig,stage,len(arr)-burn,burn,int(elite),quality,1.,zlib.compress(raw,1)))
                if cursor.rowcount:
                    ids.add(cursor.lastrowid)
                    count+=len(arr)-burn
                elif elite:
                    con.execute('UPDATE clips SET elite=1,quality=max(quality,?) WHERE sig=?',(quality,sig))
        trim(con)
    return ids,count

def trace_targets(online, frozen, masks, rewards, discounts, actions, valid):
    """Up to three decisions of Watkins Q(lambda) inside one sampled chain.

    A recorded exploratory action must not replace the greedy bootstrap.
    Stop at padding, a terminal (zero discount), or a non-greedy successor.
    """
    one = targets(online, frozen, masks, rewards, discounts)
    bits = 1 << torch.arange(online.size(-1), device=online.device)
    legal = masks.unsqueeze(-1).bitwise_and(bits) != 0
    greedy = online.detach().masked_fill(~legal, -torch.inf).argmax(-1)
    follow = (greedy[:, :-1] == actions[:, 1:]) & valid[:, 1:].bool() & valid[:, :-1].bool()
    weight = .6 * discounts[:, :-1] * follow
    value = one
    for _ in range(2):
        nxt = one[:, :-1] + weight * (value[:, 1:] - frozen[:, :-1].detach().gather(
            -1, greedy[:, :-1].unsqueeze(-1)).squeeze(-1))
        value = torch.cat((nxt, one[:, -1:]), 1)
    return value


class Clips:
    """Bounded, immutable, content-addressed replay cache for the single learner."""
    def __init__(self, limit=512*1024*1024):
        self.limit=limit
        self.used=0
        self.rows=OrderedDict()

    def get(self, con, identity, clip, sig):
        key=(identity,sig)
        if key in self.rows:
            self.rows.move_to_end(key)
            return self.rows[key]
        data,burn=con.execute('SELECT data,burn FROM clips WHERE id=? AND sig=?',
                              (int(clip),sig)).fetchone()
        arr=np.frombuffer(zlib.decompress(data),DT)
        if arr.nbytes<=self.limit:
            while self.used+arr.nbytes>self.limit:
                self.used-=self.rows.popitem(last=False)[1][0].nbytes
            self.rows[key]=(arr,burn)
            self.used+=arr.nbytes
        return arr,burn


clips=Clips()


def prepare(rows):
    b=len(rows)
    t=max(len(a)for a,burn in rows)
    x=np.zeros((b,t+1,BASE+EXTRA),np.float32)
    s=np.ones((b,t+1),np.int64)
    params=np.zeros((5,b,t),np.float32)
    for i,(a,burn) in enumerate(rows):
        n=len(a)
        s[i,:n]=a['s']
        s[i,n:]=a[-1]['next']
        x[i,:n,BASE:]=a['x']
        x[i,n,BASE:]=a[-1]['nx']
        for j,key in enumerate(('a','r','d','legal')):params[j,i,:n]=a[key]
        params[4,i,burn:n]=1
    x[:,:,:BASE]=encode(s)
    return torch.from_numpy(x).cuda(),torch.from_numpy(params).cuda()

def learn(folder,role,stage,identity,samples,steps=None,duel=False):
    path=folder/'train.pt'
    if duel:
        import duel_net, duel_sampling
        net,state=duel_net.restore(path,role,identity)
    else:
        net,state=restore(path,role,identity)
    target=type(net)().cuda()
    target.load_state_dict(state['target'])
    target.eval().requires_grad_(False)
    opt=torch.optim.AdamW(net.parameters())
    opt.load_state_dict(state['optimizer'])
    step=state['updates']
    con=open_db(folder/'experience.sqlite',role,identity)
    try:
        fresh,n=ingest(con,stage,samples) if samples else (set(),0)
        records=con.execute('SELECT id,priority,elite,stage,n,sig FROM clips ORDER BY id').fetchall()
        assert records
        sigs={row[0]:row[5] for row in records}
        ids,pr,elite,level,length=np.array([row[:5] for row in records]).T
        info=dict(transitions=int(length.sum()),elite=int(length@elite),added=n)
        if not n and not steps:
            return dict(info,updates=step,loss=None)
        rng=np.random.default_rng(step+stage)
        rec=np.isin(ids,list(fresh))
        def norm(v):return v/v.sum() if v.sum() else np.ones_like(pr)/len(pr)
        mass=pr**.6
        prob=.45*norm(mass*rec)+.20*norm(mass*elite)+.25*norm(mass*(level==stage))+.10*norm(mass)
        if duel:
            ph,hp=duel_sampling.labels(con,DT)
            prob,budget,stats=duel_sampling.distribution(ph,hp,level==stage,mass,rec,elite,length)
            info.update(stats,deepDraws=0,draws=0)
        losses=[]
        cache={}
        changes={}
        for it in range(steps or max(2,min(24,math.ceil(n/96)))):
            idx=rng.choice(len(ids),32,p=prob)
            batch=[]
            for j in ids[idx].astype(int).tolist():
                if j not in cache:
                    cache[j]=clips.get(con,(role,identity),j,sigs[j])
                batch.append(cache[j])
            x,(a,r,d,m,valid)=prepare(batch)
            if duel:
                info['deepDraws']+=int(((ph[idx]==stats['frontier']) & (level[idx]==stage)).sum())
                info['draws']+=len(idx)
                r=duel_sampling.charge(x,r,d,budget[idx])
            values=net(x)[0]
            with torch.no_grad():
                args=(values[:,1:],target(x)[0][:,1:],m.long(),r,d)
                y=trace_targets(*args,a.long(),valid) if duel or focus(role,stage) else targets(*args)
            pred=values[:,:-1].gather(-1,a.long().unsqueeze(-1)).squeeze(-1)
            td=F.smooth_l1_loss(pred,y,reduction='none')*valid
            imp=torch.as_tensor(prob[idx]**(-.4),dtype=torch.float32,device=x.device)
            loss=(td.sum(1)/valid.sum(1)*imp/imp.max()).mean()
            opt.zero_grad(set_to_none=True)
            loss.backward()
            torch.nn.utils.clip_grad_norm_(net.parameters(),5.,error_if_nonfinite=True)
            opt.step()
            step+=1
            with torch.no_grad():
                err=(pred-y).abs()*valid
                priorities=.8*err.amax(1)+.2*err.sum(1)/valid.sum(1)+.01
                for j,p in zip(ids[idx].astype(int).tolist(),priorities.tolist()):changes[j]=p
                losses.append(float(loss))
                if step%SYNC==0:target.load_state_dict(net.state_dict())
        with con:
            con.executemany('UPDATE clips SET priority=? WHERE id=?',[(p,j)for j,p in changes.items()])
        assert np.isfinite(losses).all()
        state.update(online=net.state_dict(),target=target.state_dict(),optimizer=opt.state_dict(),
                     updates=step,sha256=sha(net))
        save(path,state)
        return dict(info,loss=round(float(np.mean(losses)),6),updates=step,sha256=state['sha256'])
    finally:
        con.close()
