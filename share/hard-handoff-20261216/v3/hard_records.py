"""Wait for all first clears, then improve verified complete Hard runs."""
import fcntl
import os
import shutil
import tempfile
import sys
import time
import traceback
from pathlib import Path

from route import home, goals, digest, read, check, events
from record_metrics import ready, measure, improves, start_stage, rank, shape

first=home/'duel-story'
root=home/'hard-records'


def audit(role,path):
    def once():
        rows,save=events(role,path,track_scene=True)
        stages=goals[role]['stages']
        proof=check(role,len(stages),path,rows,save)
        return dict(proof,**measure(role,stages,rows))
    result=once()
    if result!=once():
        raise ValueError('score or settlement changed on repeated playback')
    return dict(result,independentRuns=2)


def save_record(folder,path,proof,name):
    import wide_goals as g
    dest=folder/name
    tmp=dest.with_suffix('.tmp')
    shutil.copyfile(path,tmp)
    if digest(tmp)!=proof['sha256']:
        raise ValueError('changed replay')
    tmp.replace(dest)
    g.atomic(dest.with_suffix('.json'),proof)
    return dict(proof,file=name)


def restart(role,s):
    # Reuse only a real prefix. Re-simulate every subsequent stage and audit
    # from the title screen before comparing anything with the incumbent.
    best=s['record']
    stage=start_stage(best,s['attempt'])
    cut=best['chapters'][stage-1]['start']
    s.update(attempt=s['attempt']+1,stage=stage,cleared=stage-1,done=False,
             input=best['file'],sha=best['sha256'],baseCut=cut,cut=cut,
             stageBase=best['file'],lane='base',dwell=0,bank={},cp=None,
             pending=None,best=None,trials=0,failures=0)
    print('RECORD_TRY',role,s['attempt'],stage,cut,flush=True)


def finish(role,s,path,proof):
    best=s['record']
    if improves(proof,best):
        name='record-b.rpy' if best['file']=='record-a.rpy' else 'record-a.rpy'
        s['record']=save_record(root/role,path,proof,name)
        s['improvements']+=1
        print('RECORD_IMPROVED',role,proof['winFrame'],proof['damage'],name,flush=True)
    s['lastAudit']='linux-pass'
    s['lastResult']={key:proof[key] for key in ('winFrame','damage','sha256')}
    restart(role,s)


def seed_model(role,dst):
    import wide_net, duel_net, wide_goals as g
    src=first/'candidates'/role
    if dst.exists():
        return
    with tempfile.TemporaryDirectory(dir=dst.parent) as name:
        folder=Path(name)/'model'
        if (src/'v2.pt').is_file():
            folder.mkdir()
            for item in ('train.pt','v2.pt','experience.sqlite','league.json'):
                shutil.copyfile(src/item,folder/item)
        else:
            if role!='kanako':
                raise FileNotFoundError(src/'v2.pt')
            folder.mkdir()
            wide_net.migrate(home/'frozen-v1/candidates/kanako/train.pt',folder/'v2.pt')
            duel_net.migrate(folder,role,goals[role]['identity'])
            g.atomic(folder/'league.json',dict(wide=False,pairs=[]))
        folder.rename(dst)


def prepare(states):
    import wide_goals as g
    (root/'candidates').mkdir(exist_ok=True)
    from concurrent.futures import ThreadPoolExecutor
    def baseline(role):
        folder=root/role
        folder.mkdir(exist_ok=True)
        path=first/role/(role+'-hard-linux.rpy')
        proof=folder/'first.json'
        if (proof.exists() and (folder/'first.rpy').exists() and
            read(proof)['sha256']==digest(path)==digest(folder/'first.rpy')):
            best=dict(read(proof),file='first.rpy')
        else:
            best=save_record(folder,path,audit(role,path),'first.rpy')
        print('BASELINE_OK',role,best['winFrame'],best['damage'],flush=True)
        return best
    # Each audit has a separate temp directory and two independent runs.
    # Keep model migration serial so CPU seeds and optimizer state stay private.
    with ThreadPoolExecutor(max_workers=min(len(states),int(os.environ.get('AE_SLOTS','1')))) as pool:
        proofs=dict(zip(states,pool.map(baseline,states)))
    for role,s in states.items():
        best=proofs[role]
        seed_model(role,root/'candidates'/role)
        s.update(record=best,attempt=0,improvements=0)
        restart(role,s)
    g.atomic(root/'progress.json',states)


def main():
    root.mkdir(exist_ok=True)
    with open(root/'scheduler.lock','a') as lock, open(first/'lock','a') as gate:
        fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
        print('WAIT_FOR_SEVEN',flush=True)
        while True:
            if (root/'pause').exists():
                return
            try:
                states=read(first/'progress.json')
                if not (first/'pause').exists() and ready(first,states,goals):
                    fcntl.flock(gate,fcntl.LOCK_EX|fcntl.LOCK_NB)
                    if ready(first,read(first/'progress.json'),goals):
                        break
                    fcntl.flock(gate,fcntl.LOCK_UN)
            except BlockingIOError:
                pass
            except Exception:
                traceback.print_exc()
            time.sleep(20)
        os.environ['AE_DUEL']='1'
        import wide_goals as g
        g.db=root
        g.challenge=sys.modules[__name__]
        while not (root/'pause').exists():
            try:
                if not (root/'progress.json').exists():
                    print('CHECK_BASELINES',flush=True)
                    prepare(read(first/'progress.json'))
                print('HARD_RECORDS',flush=True)
                g.run()
                return
            except Exception:
                traceback.print_exc()
                time.sleep(60)


if __name__=='__main__':
    main()
