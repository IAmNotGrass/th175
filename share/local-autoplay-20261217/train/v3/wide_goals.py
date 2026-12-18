"""Run seven independent, restartable Hard campaigns until all are verified by Linux."""
from route import *
import threading, fcntl, queue, traceback, shutil, signal, gzip, math
from concurrent.futures import ThreadPoolExecutor, wait, FIRST_COMPLETED
from wide_host import show
from wide_pool import Pool
from wide_memory import learn
from wide_net import restore,save
import league
import late_practice as late
import torch
from engine.rdqn_policy import fingerprint

challenge=None
duel=os.environ.get('AE_DUEL')=='1'
if duel:
    import duel_net, duel_routes
db=home/('duel-story' if duel else 'wide-story')
db.mkdir(exist_ok=True)
def atomic(path,value):
    tmp=path.with_suffix('.new')
    tmp.write_text(json.dumps(value,separators=(',',':'),allow_nan=False))
    tmp.replace(path)
def stop(*_): (db/'pause').touch()
def write_status(states):atomic(db/'progress.json',states)
def model(role):return db/'candidates'/role
def checkpoint(role):
    dst=model(role)
    dst.mkdir(parents=True,exist_ok=True)
    path=dst/'train.pt'
    if duel:
        doc=controller(role)
        show('DUEL',role,doc['updates'],doc['sha256'][:12],doc['primary'])
        return doc['updates']
    if not path.exists():
        origin=home/'compare-v2'/role
        gate=read(origin/'gate.json')
        assert gate['role']==role and gate['wins']+gate['ties']+gate['losses']==14
        chosen='train.pt' if league.primary(role,dst)['wide'] else 'base.pt'
        # Keep all pilot experience, but only seed with a changed policy
        # where the paired test cleared the rollout gate.
        shutil.copyfile(origin/'experience.sqlite',dst/'experience.sqlite')
        shutil.copyfile(origin/chosen,dst/'init.tmp')
        (dst/'init.tmp').replace(path)
    net,state=restore(path,role,goals[role]['identity'])
    assert state['oldHash']==read(home/'frozen-v1/candidates'/role/'actor.json')['sha256']
    show('MODEL',role,state['updates'],state['sha256'][:12],league.primary(role,dst)['wide'])
    return state['updates']

def controller(role):
    if duel:
        return duel_net.controller(model(role),role,goals[role]['identity'])
    net,state=restore(model(role)/'train.pt',role,goals[role]['identity'])
    return dict(model=net,updates=state['updates'],sha256=state['sha256'],
                oldHash=state['oldHash'],primary=league.primary(role,model(role))['wide'])

def promote(role,s,path,result):
    stage=result['stages']
    if challenge and stage==s['target']:
        return challenge.finish(role,s,path,result)
    run=s.pop('pendingRun',None)
    complete=stage==s['target']
    assert not complete or result['settled']
    folder=db/role
    dest=folder/(f'{role}-hard-linux.rpy' if complete else f'stage-{stage}.rpy')
    tmp=dest.with_suffix('.tmp')
    shutil.copyfile(path,tmp)
    assert digest(tmp)==result['sha256']
    tmp.replace(dest)
    atomic(dest.with_suffix('.json'),result)
    for k in ('lane','dwell','bank'):s.pop(k,None)
    s.pop('late',None)
    s.pop('lateLeft',None)
    s.update(cleared=stage,stage=stage if complete else stage+1,done=complete,stageBase=dest.name,
             input=dest.name,sha=result['sha256'],baseCut=result['frames'],cut=result['frames'],
             cp=None,trials=0,best=None,failures=0,lastAudit='linux-pass',pending=None)
    if challenge:challenge.advanced(s,stage,run)
    show('LINUX_FINISHED' if complete else 'ADVANCE',role,stage,result['frames'],result['sha256'][:12])

def reset_base(role,s):
    s.update(input=s['stageBase'],cut=s['baseCut'],cp=None,sha=digest(db/role/s['stageBase']))
def score(cp):
    return (cp['phase'],.005*cp['hp']-cp['ehp']/cp['emax']) if cp else (-1,0)

def commit(role,s,samples,elapsed,doc,width,h):
    folder=db/role
    trial=s['turn']+1
    batch=[ep for ep,run in samples]
    if challenge:challenge.shape(samples)
    report=learn(model(role),role,s['stage'],goals[role]['identity'],samples,duel=duel)
    primary=league.update(role,model(role),h.records)
    s.update(primary=('duel' if duel else 'wide') if primary else ('v2' if duel else 'frozen'),replay=report['transitions'],
             elite=report['elite'],inference=h.server.stats[:])
    with (db/'training.jsonl').open('a') as f:
        print(json.dumps(dict(role=role,stage=s['stage'],turn=trial,wide=primary,**report)),file=f)
    turn=s['trials']+1
    s.update(turn=trial,trials=turn,updates=report['updates'],samples=s['samples']+width,
             transitions=s['transitions']+sum(len(x['transitions'])for x in batch),
             unique=len(batch),elapsed=elapsed,failures=0)
    top=max((run for _,run in samples),key=challenge.rank if challenge else lambda r:r['score'])
    show('TRAIN',role,'stage',s['stage'],'batch',trial,'unique',len(batch),'steps',doc['updates'],
         '->',report['updates'],'best',top['score'],'elapsed',elapsed)
    parent=folder/s['input']
    assert digest(parent)==s['sha']
    if s.get('best') is None or top['score']>s['best']:
        s['best']=top['score']
        if duel and top['reference']:
            shutil.copyfile(model(role)/'v2.pt',folder/'best-reference.pt')
        elif top['reference']:
            shutil.copyfile(home/'frozen-v1/candidates'/role/'actor.json',folder/'best-reference.json')
        else:
            save(folder/'best-actor.pt',dict(online=doc['model'].state_dict(),sha256=doc['sha256']))
        atomic(folder/'best-source.json',dict(sha256=top['actor'],reference=top['reference']))
        compose(parent,s['cut'],top['pad'],top['end']+1,folder/'best.rpy')
    win=top if top['clear'] else None
    if challenge:
        # Follow only a clear that can still beat the record (hard_records.paced).
        clears=[run for _,run in samples if run['clear']]
        gaps=[challenge.observe(role,s,run) for run in clears]
        ok=[run for run in clears if challenge.paced(role,s,run)]
        challenge.count(s,[run for _,run in samples],clears,ok)
        if clears and not ok:
            # Best of this batch against the record's chapter, and what the stage may lose.
            show('OFF_PACE',role,s['stage'],len(clears),'frames',min(f for f,_ in gaps),
                 'damage',min(d for _,d in gaps),'allowed',*challenge.later(s))
        win=max(ok,key=challenge.rank) if ok else None
    if win:
        path=folder/'pending.rpy'
        compose(parent,s['cut'],win['pad'],win['end']+1,path)
        s.update(pending=digest(path),lastAudit='checking')
        if challenge:s['pendingRun']=dict(win=win['finish'],damage=challenge.stage_damage(s,win))
        return True
    if challenge and turn>=challenge.STAGE_BATCHES:
        challenge.give_up(role,s)
        return True
    # Preserve a strong prefix only if the original inputs reach the same checkpoint.
    if duel:
        if challenge:challenge.offer(role,s)
        return duel_routes.rotate(folder,s,samples,report,compose,digest,
                                  viable=(lambda cp:challenge.viable(s,cp)) if challenge else None,
                                  peak=challenge.own_peak(s) if challenge else None)
    if late.focus(role,s['stage']):
        action=late.rotate(folder,s,samples,compose,digest)
        if action=='hold':return False
        if action=='switch':return True
        if action=='reset':
            reset_base(role,s)
            return True
    if s['cp'] and turn%10==0:
        reset_base(role,s)
        return True
    if turn%2==0:
        option=max((r for _,r in samples),key=lambda r:score(r['cp']))
        cp=option['cp']
        prev=score(s['cp'])
        if cp and cp['frame']>s['cut']+600 and (cp['phase']>prev[0] or
              (cp['phase']==prev[0] and score(cp)[1]>prev[1]+.12)):
            p=folder/('mid-b.rpy' if s['input']=='mid-a.rpy' else 'mid-a.rpy')
            compose(parent,s['cut'],option['pad'],cp['frame']-1,p)
            s.update(input=p.name,cut=cp['frame'],cp=cp,sha=digest(p))
            return True
    return False

def audit(role,s):
    p=db/role/'pending.rpy'
    assert digest(p)==s['pending']
    if challenge and s['stage']==s['target']:
        return challenge.audit(role,p)
    result=verify(role,s['stage'],p)
    if s['stage']==s['target']:
        again=verify(role,s['stage'],p)
        if result!=again:raise ValueError('final playback differs')
        result['independentRuns']=2
    return result

def run():
    os.chdir(db)
    lock=open('lock','a')
    fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
    signal.signal(signal.SIGTERM,stop)
    signal.signal(signal.SIGINT,stop)
    torch.set_num_threads(2)
    assert torch.cuda.is_available()
    width=int(os.environ.get('N','8'))
    assert 8<=width<=20 and 1<=int(os.environ['AE_SLOTS'])<=60
    states=read('progress.json')
    for role in goals:
        if states[role]['done']:continue
        states[role]['updates']=checkpoint(role)
    assert set(states)==set(goals)
    write_status(states)
    show('STORY_START','neural-only',width,os.environ['AE_SLOTS'],[(k,v['stage'])for k,v in states.items()])
    pool=Pool(db,width)
    if duel or os.environ.get('AE_GRAPH','1')=='1':
        from wide_graph import Actor
        for role,s in states.items():
            if not s['done']:pool.graphs[role]=duel_net.Pair(width) if duel else Actor(width)
    hosts={};futures={};busy=set();delay={}
    def release(role):
        if role in hosts:hosts.pop(role).close()
    def fail(role,s,kind,err):
        release(role)
        pool.discard(role)
        show('REJECT',role,kind,str(err)[-350:])
        s['failures']=s.get('failures',0)+1
        delay[role]=time.monotonic()+min(120,2**min(7,s['failures']))
        if kind=='audit':
            s['lastAudit']='rejected: '+str(err)[:150]
            s['pending']=None
            s.pop('pendingRun',None)
        if duel:
            if challenge:challenge.lane_failed(role,s)
            s.get('bank',{}).pop(s.pop('lane','base'),None)
            s['dwell']=0
        if s.pop('lateLeft',0):s.pop('late',None)
        if s['cp'] is not None:reset_base(role,s)
    try:
        with ThreadPoolExecutor(max_workers=7) as runs,ThreadPoolExecutor(max_workers=2) as audits:
            while not all(x['done'] for x in states.values()):
                paused=Path('pause').exists()
                if paused and not futures:break
                for role,s in states.items():
                    if paused or role in busy or s['done'] or delay.get(role,0)>time.monotonic():continue
                    if s.get('pending'):
                        futures[audits.submit(audit,role,s.copy())]=('audit',role,None)
                        busy.add(role)
                        continue
                    try:
                        if role not in hosts:hosts[role]=pool.take(role,s)
                        h=hosts[role]
                        if not h.ready and h.q.empty() and time.monotonic()-h.started<900:continue
                        doc=controller(role)
                        if challenge:doc['records']=True
                        show('STORY_SAMPLE',role,s['stage'],s['cut'],s['turn']+1)
                        futures[runs.submit(h.run,role,doc,s['turn']+1)]=('train',role,doc)
                        busy.add(role)
                    except Exception as err:
                        fail(role,s,'prepare',err)
                if not futures:
                    time.sleep(.4)
                    continue
                done,_=wait(futures,timeout=.4,return_when=FIRST_COMPLETED)
                for future in done:
                    kind,role,doc=futures.pop(future)
                    busy.remove(role)
                    s=states[role]
                    try:
                        result=future.result()
                        if kind=='audit':
                            pool.discard(role)
                            promote(role,s,db/role/'pending.rpy',result)
                        elif commit(role,s,*result,doc,width,hosts[role]):
                            pool.park(role,hosts.pop(role),s)
                    except Exception as err:
                        traceback.print_exc()
                        fail(role,s,kind,err)
                    write_status(states)
    finally:
        for role in list(hosts):release(role)
        pool.close()
    show('STORY_STOP',sum(x['done']for x in states.values()),'of',len(states))
if __name__=='__main__':run()
