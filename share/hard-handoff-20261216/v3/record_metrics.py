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
