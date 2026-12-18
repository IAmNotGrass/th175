"""Wait for all first clears, then improve verified complete Hard runs.

Record flow (2026-12-17, work/autoplay-models/diagnose/REPORT.md):
- An attempt replays the record's last `depth` stages (depth 1 = the last stage only). After
  AE_DEPTH_PATIENCE attempts without an improvement the next one starts at the next promising
  depth; an improvement starts over from the last stage.
- Every clear is measured against the record's chapter (`excess`: best frames and damage over
  the record per stage). A depth is promising only if its stages, each as good as its best
  clear, would beat the record; while the last stage has never been cleared, only the last
  stage is played (2026-12-17 05:40: flandre, toutetu, yorigami spent half their batches on
  earlier stages that could not lead anywhere).
- A stage clear advances only while the attempt can still beat the record (on_pace): an earlier
  stage may be behind by what the later stages have shown they can make up (their best clears;
  AE_PACE_FRAMES / AE_PACE_DAMAGE for a stage without a clear yet). The last stage must improve
  on the record. Other clears are trained on but not followed.
- Practice starts (checkpoints) that are already behind the record are not kept (viable).
- A stage gets AE_STAGE_BATCHES batches before the attempt is given up.
- Record lane (2026-12-17 08:xx, record_starts.py): while an attempt replays the record up to
  its last stage, one more lane starts on the record's own route through that stage, at a point
  that walks backwards from the boss's last phase: one point earlier after a visit with a clear,
  one point later after AE_LANE_PATIENCE visits without one. Its clears can beat the record
  (they go through the same pace gate and audit), but they are not the stage's own clears: they
  stay out of `stages` and `excess`, which keep measuring play from the stage start.
"""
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
import record_metrics

PATIENCE=int(os.environ.get('AE_DEPTH_PATIENCE','3'))
STAGE_BATCHES=int(os.environ.get('AE_STAGE_BATCHES','64'))
FRAME_SLACK=int(os.environ.get('AE_PACE_FRAMES','600'))
DAMAGE_SLACK=int(os.environ.get('AE_PACE_DAMAGE','10'))
LANE_PATIENCE=int(os.environ.get('AE_LANE_PATIENCE','3'))
starts=None        # record_starts.Cache, set by main(); None: no record lane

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
    s.setdefault('depth',1)
    s.setdefault('stale',0)
    stage=record_metrics.start_from(best,s['depth'])
    cut=best['chapters'][stage-1]['start']
    s.update(attempt=s['attempt']+1,stage=stage,cleared=stage-1,done=False,
             input=best['file'],sha=best['sha256'],baseCut=cut,cut=cut,
             stageBase=best['file'],lane='base',dwell=0,bank={},cp=None,
             pending=None,best=None,trials=0,failures=0,attemptFrom=stage,attemptStages=[])
    s.pop('pendingRun',None)
    tally(s,'depths',s['depth'],0)
    print('RECORD_TRY',role,s['attempt'],stage,cut,'depth',s['depth'],flush=True)


def tally(s,key,item,field):
    """progress.json counters: depths {depth: [attempts, improvements]},
    stages {stage: [batches, clears, on pace, given up]}."""
    row=s.setdefault(key,{}).setdefault(str(item),[0,0,0,0] if key=='stages' else [0,0])
    row[field]+=1


def cleared_last(s):
    n=len(s['record']['chapters'])
    return str(n) in s.get('excess',{}) or s.get('stages',{}).get(str(n),[0,0])[1]>0


def promising(s,depth):
    return record_metrics.promising(s['record'],s.get('excess',{}),cleared_last(s),depth,
                                    FRAME_SLACK,DAMAGE_SLACK)


def choose(s,after=0):
    """The first promising depth after `after` (cyclic), else 1: practise the last stage."""
    n=len(s['record']['chapters'])
    for k in range(1,n+1):
        depth=(after+k-1)%n+1
        if promising(s,depth):
            return depth
    return 1


def settle(role,s,improved):
    if improved:
        tally(s,'depths',s['depth'],1)
        s.update(depth=1,stale=0)
        return
    s['stale']=s.get('stale',0)+1
    if s['stale']>=PATIENCE or not promising(s,s['depth']):
        s.update(depth=choose(s,s['depth']),stale=0)


def observe(role,s,run):
    """Measure a clear of the current stage against the record; keep each stage's best
    (not for record-lane clears, which did not play the stage from its start)."""
    stage=s['stage']
    done=s.get('attemptStages',[])
    prev=done[-1][1] if done and done[-1][0]==stage-1 else None
    f,d=record_metrics.excess(s['record'],stage,run['finish'],stage_damage(s,run),prev)
    if s.get('lane')=='record':
        return f,d
    best=s.setdefault('excess',{}).get(str(stage))
    s['excess'][str(stage)]=[min(f,best[0]),min(d,best[1])] if best else [f,d]
    return f,d


def finish(role,s,path,proof):
    best=s['record']
    improved=improves(proof,best)
    if improved:
        name='record-b.rpy' if best['file']=='record-a.rpy' else 'record-a.rpy'
        s['record']=save_record(root/role,path,proof,name)
        s['improvements']+=1
        # The replayed stages have new chapters: their best clears were measured on the old ones.
        for k in [k for k in s.get('excess',{}) if int(k)>=s.get('attemptFrom',s['stage'])]:
            s['excess'].pop(k)
        print('RECORD_IMPROVED',role,proof['winFrame'],proof['damage'],name,flush=True)
    s['lastAudit']='linux-pass'
    s['lastResult']={key:proof[key] for key in ('winFrame','damage','sha256')}
    settle(role,s,improved)
    restart(role,s)


def give_up(role,s):
    """The stage had its batches without a clear that keeps the attempt on pace."""
    tally(s,'stages',s['stage'],3)
    print('RECORD_GIVE_UP',role,s['attempt'],s['stage'],s['trials'],flush=True)
    settle(role,s,False)
    restart(role,s)


def stage_damage(s,run):
    # A checkpoint start carries the damage taken before it in this stage.
    cp=s.get('cp')
    return run['damage']+(record_metrics.PLAYER_LIFE-cp['hp'] if cp else 0)


def paced(role,s,run):
    """Clear of the current stage that keeps the attempt able to beat the record."""
    best=s['record']
    total=record_metrics.totals(best,s.get('attemptFrom',s['stage']),s.get('attemptStages',[]))
    return record_metrics.on_pace(best,s['stage'],run['finish'],total+stage_damage(s,run),
                                  *later(s))


def later(s):
    return record_metrics.after(s['record'],s.get('excess',{}),s['stage'],FRAME_SLACK,DAMAGE_SLACK)


def viable(s,cp):
    """A checkpoint of the current stage worth practising from in this attempt."""
    if not cp or cp.get('stage')!=s['stage']:
        return False
    best=s['record']
    total=record_metrics.totals(best,s.get('attemptFrom',s['stage']),s.get('attemptStages',[]))
    return record_metrics.viable(best,s['stage'],cp['frame'],total+record_metrics.PLAYER_LIFE-cp['hp'],
                                 *later(s))


def advanced(s,stage,run):
    """The audited clear of `stage` became the attempt's prefix."""
    if run:
        s.setdefault('attemptStages',[]).append([stage,run['win'],run['damage']])


def count(s,runs,clears,ok):
    """Tally a batch: record-lane batches per start (recordLane.tries {frame: [batches, clears,
    on pace]}), all others in `stages`, with the furthest phase they reached in `reach`."""
    rl=s.get('recordLane')
    if s.get('lane')=='record' and rl:
        row=rl.setdefault('tries',{}).setdefault(str(s['cut']),[0,0,0])
        for field,hit in enumerate((True,bool(clears),bool(ok))):
            row[field]+=int(hit)
        rl['failed']=0
        if clears:
            rl['hit']=rl.get('hit',0)+1
        return
    for field,hit in enumerate((True,bool(clears),bool(ok))):
        if hit:tally(s,'stages',s['stage'],field)
    reach=s.setdefault('reach',{})
    key=str(s['stage'])
    reach[key]=max([reach.get(key,0)]+[int(run['score'][2]) for run in runs])


def own_peak(s):
    """Furthest phase of this stage reached without the record lane (None: unknown)."""
    return s.get('reach',{}).get(str(s['stage']))


def lane_open(s):
    """The record lane needs the record's own route up to the start of its last stage."""
    n=len(s['record']['chapters'])
    return s['stage']==n and s.get('attemptFrom')==n


def step(role,rl):
    """A record-lane visit ended: one start earlier after a clear, later after misses."""
    before=rl['idx']
    if rl.pop('hit',False):
        rl['misses']=0
        rl['idx']=max(0,rl['idx']-1)
    else:
        rl['misses']=rl.get('misses',0)+1
        if rl['misses']>=LANE_PATIENCE:
            rl['misses']=0
            rl['idx']=min(len(rl['starts'])-1,rl['idx']+1)
    if rl['idx']!=before:
        cp=rl['starts'][rl['idx']]
        print('RECORD_LANE',role,'start',rl['idx']+1,'of',len(rl['starts']),'frame',cp['frame'],
              'phase',cp['phase'],'hp',cp['hp'],flush=True)


def offer(role,s):
    """Before duel_routes.rotate: keep bank['record'] at the current record-route start."""
    bank=s.setdefault('bank',{})
    rl=s.get('recordLane')
    if s.get('lane')=='record':
        if rl:
            rl['inside']=True
            # Two batches with a clear: this start is learnt (or plays itself), end the visit.
            if rl.get('hit',0)>=2:
                s['dwell']=max(s.get('dwell',0),s.get('recordDwell',8))
        return
    if rl and rl.pop('inside',False):
        step(role,rl)
    best=s['record']
    if starts is None or not lane_open(s):
        bank.pop('record',None)
        return
    if not rl or rl['sha256']!=best['sha256']:
        found=starts.get(role,best)
        if not found:
            bank.pop('record',None)
            return
        # A new record keeps the old route up to the start it may have come from.
        frame=rl['starts'][rl['idx']]['frame'] if rl else None
        idx=len(found)-1 if frame is None else max([i for i,c in enumerate(found) if c['frame']<=frame] or [0])
        s['recordLane']=rl=dict(sha256=best['sha256'],file=best['file'],starts=found,idx=idx,
                                misses=0,failed=0,tries={})
        cp=found[idx]
        print('RECORD_LANE',role,'start',idx+1,'of',len(found),'frame',cp['frame'],'phase',cp['phase'],
              'hp',cp['hp'],flush=True)
    if rl.get('failed',0)>=2:
        bank.pop('record',None)
        return
    cp=rl['starts'][rl['idx']]
    bank['record']=dict(cp=dict(cp),cut=cp['frame'],input=best['file'],sha=best['sha256'])
    # Twice the visit while play from the stage start has never cleared the last stage.
    s['recordDwell']=8 if cleared_last(s) else 16


def lane_failed(role,s):
    """wide_goals.fail on a record-lane batch: two in a row close the lane for this record."""
    rl=s.get('recordLane')
    if s.get('lane')=='record' and rl:
        rl['failed']=rl.get('failed',0)+1
        print('RECORD_LANE_FAILED',role,rl['failed'],s['cut'],flush=True)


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


def migrate():
    """Attempts begun under an older flow start over under this one: the old flow (no depth)
    at depth 1; the first depth flow (no excess) at its first promising depth."""
    import wide_goals as g
    states=read(root/'progress.json')
    old=[role for role,s in states.items() if 'record' in s and 'excess' not in s]
    if not old:
        return
    for role in old:
        s=states[role]
        s['excess']={}
        if 'depth' in s and promising(s,s['depth']):
            continue                      # the attempt in progress stays
        s.update(depth=choose(s) if 'depth' in s else 1,stale=0)
        restart(role,s)
    g.atomic(root/'progress.json',states)
    print('RECORD_FLOW_MIGRATED',old,flush=True)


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
        global starts
        if os.environ.get('AE_RECORD_LANE','1')=='1':
            import record_starts
            starts=record_starts.Cache(home,root)
        while not (root/'pause').exists():
            try:
                if not (root/'progress.json').exists():
                    print('CHECK_BASELINES',flush=True)
                    prepare(read(first/'progress.json'))
                migrate()
                print('HARD_RECORDS',flush=True)
                g.run()
                return
            except Exception:
                traceback.print_exc()
                time.sleep(60)


if __name__=='__main__':
    main()
