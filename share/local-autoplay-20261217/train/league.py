"""Frozen neural controls share legal actions, observations and exploration seeds."""
import json
from route import home
from engine.rdqn_policy import fingerprint

def reference(role,template):
    old=json.loads((home/'frozen-v1/candidates'/role/'actor.json').read_text())
    assert old['sha256']==fingerprint(old)
    ext=(home/'wide_features.nut').read_text()
    ext=ext[:ext.index('local function choose(')]
    ext=ext[:ext.index('local rd_trace=')]+'local wide_first=1;\n'+ext[ext.index('local function features('):]
    src=template.replace('local rd_trace=false,',ext+'local rd_trace=false,')
    src=src.replace('local function rd_reset(){','local function rd_reset(){wide_first=1;')
    anchor='if(rand01()<AE_EPSILON)return options['
    assert src.count(anchor)==1
    # A reference action is still a valid off-policy experience. Collect its
    # features but do not pass reference scores to the optimizer.
    src=src.replace(anchor,'local proposal=net_eval(@INDEX@,s,rd_mask,wide_first,features(p,e));wide_first=0;\n    '+anchor)
    return src.replace('@WEIGHTS@',json.dumps(old['params'],separators=(',',':')))

def primary(role,folder):
    path=folder/'league.json'
    if path.exists():return json.loads(path.read_text())
    gate=json.loads((home/'compare-v2'/role/'gate.json').read_text())
    return dict(wide=gate['accept'] and gate['control']==8 and gate['wins']>gate['losses'],pairs=[])

def update(role,folder,records):
    state=primary(role,folder)
    byindex={r['slot']:r for _,r in records}
    for i in (2,4):
        if i not in byindex or i+1 not in byindex:continue
        old,new=byindex[i],byindex[i+1]
        assert old['seed']==new['seed'] and old['eps']==new['eps'] and old['reference'] and not new['reference']
        state['pairs'].append([int(new['score']>old['score'])-int(new['score']<old['score']),
                               int(new['clear'])-int(old['clear'])])
    state['pairs']=state['pairs'][-32:]
    if len(state['pairs'])>=16:
        margin=sum(x for x,y in state['pairs'])
        clear=sum(y for x,y in state['pairs'])
        # One clear more or less in 32 pairs is noise; it no longer outweighs the scores.
        if abs(clear)>=2:state['wide']=clear>0
        elif abs(margin)>=5:state['wide']=margin>0
    tmp=folder/'league.tmp'
    tmp.write_text(json.dumps(state))
    tmp.replace(folder/'league.json')
    return state['wide']
