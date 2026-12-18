"""Keep an honest late start and a better-health approach on each course."""
from late_practice import checkpoint


def options(live,cut):
    return select([checkpoint(a) for a in live if a[13]=='1' and int(a[-1])%60==0
                   and int(a[-1])>cut+240 and int(a[15])==0])


def select(rows):
    if not rows:
        return None,None
    peak = max(c['phase'] for c in rows)
    front = [c for c in rows if c['phase']==peak]
    # Prefer an actionable start with several decisions left before a known fall.
    safe = [c for c in front if c['frame'] <= front[-1]['frame']-180]
    finish = max(safe or front[:1], key=lambda x: rank(x, 'finish'))
    previous = [c for c in rows if c['phase']<peak or c['hp']>=35]
    approach = max(previous, key=lambda x: rank(x,'reserve'),default=None)
    return approach,finish


def rank(cp, kind):
    progress=1-cp['ehp']/cp['emax']
    if kind=='reserve':
        return cp['phase'],cp['hp'],progress
    return cp['phase'],progress+.004*cp['hp'],-cp['frame']


def remember(folder,s,kind,cp,parent,pad,compose,digest):
    if not cp or cp['hp']<=0 or cp['continues'] or cp['stage']!=s['stage']:
        return
    bank=s.setdefault('bank',{})
    current=bank.get(kind)
    if current and rank(current['cp'],kind)>=rank(cp,kind):
        return
    prefix='late' if kind=='finish' else 'reserve'
    used={s['input'],current and current['input']}
    dest=next(folder/f'{prefix}-{j}.rpy' for j in range(3) if f'{prefix}-{j}.rpy' not in used)
    tmp=dest.with_suffix('.tmp')
    compose(parent,s['cut'],pad,cp['frame']-1,tmp)
    tmp.replace(dest)
    bank[kind]=dict(cp=cp,cut=cp['frame'],input=dest.name,sha=digest(dest))


def switch(folder,s,kind,digest):
    if kind=='base':
        s.update(input=s['stageBase'],cut=s['baseCut'],cp=None,sha=digest(folder/s['stageBase']))
    else:
        s.update(s['bank'][kind])
    s['lane']=kind
    s['dwell']=0


def rotate(folder,s,samples,report,compose,digest,viable=None,peak=None):
    """viable(cp): in record attempts, only checkpoints that can still beat the record.
    bank['record'] (hard_records.offer): a start on the record's route, a lane of its own whose
    runs are not banked. peak: the furthest phase the stage's own play reached; the memory's
    frontier also holds record-lane phases that this play has not reached."""
    frontier=report.get('frontier',0)
    peak=frontier if peak is None else min(frontier,peak)
    bank=s.setdefault('bank',{})
    if viable is not None:
        for kind in [k for k,v in bank.items() if 'cp' in v and not viable(v['cp'])]:
            bank.pop(kind)
        if s.get('lane','base')!='base' and s['lane'] not in bank:
            switch(folder,s,'base',digest)
            return True
    for kind,field in [('reserve','cp'),('finish','late')]:
        if s.get('lane')=='record':
            break
        candidates=[run for _,run in samples if run[field] and (viable is None or viable(run[field]))]
        if not candidates:
            continue
        r=max(candidates,key=lambda r:rank(r[field],kind))
        cp=r[field]
        if cp['phase']<peak-(kind=='reserve') or (kind=='reserve' and cp['hp']<report.get('reserve',30)):
            continue
        remember(folder,s,kind,cp,folder/s['input'],r['pad'],compose,digest)
    current=s.get('lane','base')
    s['dwell']=s.get('dwell',0)+1
    rare=report.get('deepMass',0)<.12
    low=report.get('low',0)>.65
    duration={'base':6,'reserve':12 if low else 7,'finish':14 if rare else 9,'record':s.get('recordDwell',8)}
    if s['dwell']<duration[current]:
        return False
    order=['base']+[k for k in ('reserve','finish','record') if k in bank]
    if len(order)==1:
        return False
    target=order[(order.index(current)+1)%len(order)]
    switch(folder,s,target,digest)
    return True
