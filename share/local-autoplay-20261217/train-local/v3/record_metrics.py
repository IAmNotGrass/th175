"""Verified Hard record gate and multi-objective scoring."""
import hashlib
import json

ROSTER = {'reimu','marisa','murasa','kanako','flandre','toutetu','yorigami_js'}


def ready(folder, states, goals):
    if set(states)!=ROSTER or set(goals)!=ROSTER:
        return False
    for role,s in states.items():
        n=len(goals[role]['stages'])
        if not (s.get('done') and s.get('cleared')==s.get('target')==n and not s.get('pending')):
            return False
        path=folder/role/(role+'-hard-linux.rpy')
        proof=path.with_suffix('.json')
        if not (path.is_file() and proof.is_file()):
            return False
        audit=json.loads(proof.read_bytes())
        expected=dict(role=role, difficulty='hard', stages=n, falls=0, settled=True,
                      ending=goals[role]['ending'])
        if any(audit.get(k)!=v for k,v in expected.items()):
            return False
        if audit.get('independentRuns',0)<2 or audit.get('frames',0)<=0:
            return False
        if not hashlib.sha256(path.read_bytes()).hexdigest()==audit.get('sha256')==s.get('sha'):
            return False
    return True


def measure(role, stages, rows):
    """Count decreases in consecutive observed battle HP within each chapter."""
    data=[]
    previous=None
    for ev,ct,diff,hp,eh,mx,scene,tag,frame in rows:
        frame=int(frame)
        if len(data)<len(stages) and ev==stages[len(data)]:
            if data and 'win' not in data[-1]:
                if role!='toutetu' or len(data) not in (2,3,4,5):
                    raise ValueError('missing chapter win')
                data[-1]['win']=frame
            data.append(dict(start=frame,damage=0))
            previous=None
        if not data:
            continue
        row=data[-1]
        if ev==stages[len(data)-1]+'_win':
            row.setdefault('win',frame)
        hp=int(float(hp))
        if 'win' in row or int(scene)!=1 or float(mx)<=1 or hp<=0:
            previous=None
            continue
        row['observed']=True
        if previous is not None:
            row['damage']+=max(0,previous-hp)
        previous=hp
    if len(data)!=len(stages) or any(not r.get('observed') or
            r.get('win',0)<=r['start'] or r['start']<=0 for r in data):
        raise ValueError('incomplete chapter observations')
    return dict(winFrame=data[-1]['win'],damage=sum(r['damage'] for r in data),chapters=data)


def improves(candidate,record):
    a,b=(candidate[k] for k in ('winFrame','damage'))
    x,y=(record[k] for k in ('winFrame','damage'))
    return a<=x and b<=y and (a<x or b<y)


PLAYER_LIFE = 100   # the player's life at a chapter start (damage before a checkpoint = 100 - hp)


def totals(record, start, done):
    """Damage of an attempt before its current stage: the record's chapters before `start`
    (a shared prefix) plus the attempt's own cleared stages `done` ([stage, win, damage])."""
    return sum(c['damage'] for c in record['chapters'][:start-1]) + sum(d for _, _, d in done)


def on_pace(record, stage, win, damage, frame_after, damage_after):
    """Can an attempt that cleared `stage` at frame `win` with `damage` in all so far still
    beat the record? The last stage must improve on it. An earlier one may be behind the
    record's own chapter end by what the later stages can still make up (frame_after,
    damage_after: their summed allowance, negative when they are known to lose time)."""
    ch = record['chapters']
    if stage == len(ch):
        return improves(dict(winFrame=win, damage=damage), record)
    return (win <= ch[stage-1]['win'] + frame_after and
            damage <= sum(c['damage'] for c in ch[:stage]) + damage_after)


def viable(record, stage, frame, damage, frame_after, damage_after):
    """A practice start at `frame` with `damage` already taken: is it still ahead of the
    record's end of this stage (with the later stages' allowance)? Otherwise no clear from it
    can be on pace."""
    ch = record['chapters']
    return (frame < ch[stage-1]['win'] + frame_after and
            damage <= sum(c['damage'] for c in ch[:stage]) + damage_after)


def excess(record, stage, finish, damage, prev_win=None):
    """A clear of `stage` against the record's chapter: (frames, damage) more than the record
    spent on it. prev_win: where the attempt cleared the stage before, if it played that one
    itself; otherwise the stage started where the record's did."""
    ch = record['chapters']
    late = prev_win - ch[stage-2]['win'] if prev_win is not None else 0
    return finish - ch[stage-1]['win'] - late, damage - ch[stage-1]['damage']


def allowance(stats, stage, frame_slack, damage_slack):
    """What a stage can make up: minus its best clear so far, or the default slack if it has
    no clear on record yet."""
    best = stats.get(str(stage))
    return (-best[0], -best[1]) if best else (frame_slack, damage_slack)


def after(record, stats, stage, frame_slack, damage_slack):
    """Summed allowance of the stages after `stage`."""
    a = [allowance(stats, j, frame_slack, damage_slack) for j in range(stage+1, len(record['chapters'])+1)]
    return sum(f for f, _ in a), sum(d for _, d in a)


def promising(record, stats, cleared_last, depth, frame_slack, damage_slack):
    """Can an attempt over the last `depth` stages beat the record, if every stage went as
    well as its best clear so far? Never while the last stage has no clear at all."""
    if not cleared_last:
        return False
    start = start_from(record, depth)
    f, d = after(record, stats, start-1, frame_slack, damage_slack)
    return f >= 0 and d >= 0 and (f > 0 or d > 0)


def start_from(record, depth):
    """Attempts replay the last `depth` stages."""
    n = len(record['chapters'])
    return n - max(1, min(n, depth)) + 1


def start_stage(record,attempt):
    stages=record['chapters']
    if attempt%3==0:
        return len(stages)
    if attempt%3==1:
        return 1+max(range(len(stages)), key=lambda i:stages[i]['damage'])
    return 1+(attempt//3)%len(stages)


def rank(run):
    if not run['clear']:
        return run['score']
    # Only used for selecting candidates within the same fork.
    return [1,-(run['finish']+30*run['damage']),-run['damage'],-run['finish']]


def shape(samples):
    for episode,run in samples:
        for row in episode['transitions']:
            row['r']-=.04*row['duration']
            if not row['terminal']:
                row['r']-=400*max(0.,float(row['x'][20])-float(row['nx'][20]))
