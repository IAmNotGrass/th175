"""Deployment without any Python or GPU dependencies in the native actors."""
import hashlib
import json
import math
from pathlib import Path

DIMS=(8,16,3,2,3,2,2,2,3,4,3,4,4,4)
WIDTH=16
ACTIONS=6


def fingerprint(doc):
    return hashlib.sha256(json.dumps([doc['identity'],doc['role'],doc['params']],
                                     separators=(',',':'),allow_nan=False).encode()).hexdigest()


def export(state):
    return [state['project.weight'].T.tolist(),state['project.bias'].tolist(),
            state['gru.weight_ih_l0'].tolist(),state['gru.weight_hh_l0'].tolist(),
            state['gru.bias_ih_l0'].tolist(),state['gru.bias_hh_l0'].tolist(),
            state['head.weight'].tolist(),state['head.bias'].tolist()]


def load(cfg,identity):
    f=cfg.run_root/'rdqn/actor.json'
    doc=json.loads(f.read_text(encoding='utf-8'))
    if (doc['role']!=cfg.role or doc['identity']!=identity or doc['sha256']!=fingerprint(doc)
            or list(cfg.search.palette)!=list(range(ACTIONS))):
        raise ValueError('Incompatible recurrent policy')
    return doc


def script(doc,debug=False):
    def pack(values):
        if isinstance(values,list):return '['+','.join(map(pack,values))+']'
        if not math.isfinite(values):raise ValueError('Nonfinite weight')
        return format(values,'.9f')
    src=Path(__file__).with_name('rdqn.nut').read_text(encoding='utf-8')
    return (src.replace('@W@',str(WIDTH)).replace('@DIMS@',json.dumps(DIMS))
            .replace('@PARAMS@',pack(doc['params'])).replace('@DEBUG@','true' if debug else 'false'))


def install(agent,doc,compiled):
    """Keep the native navigation, action legality, reward and telemetry unchanged."""
    from .policy_builder import MAX_AGENT_BYTES
    src=agent.read_text(encoding='utf-8')
    start=src.index('// AE3_DEPLOYMENT ')
    stop=src.index('local function ar(',start)
    info=dict(format='rdqn-gru-v1',weights=doc['sha256'],updates=doc['updates'])
    src=src[:start]+'// AE3_DEPLOYMENT '+json.dumps(info)+'\n'+src[stop:]
    src=''.join(line for line in src.splitlines(keepends=True)
                if not line.startswith('local function qget('))
    start=src.index('local function choose(s,p,e){')
    stop=src.index('local function legal_mask',start)
    src=src[:start]+compiled+'\n'+src[stop:]
    anchor='pending=false;reward=0.0;'
    if src.count(anchor)!=1:raise ValueError('Missing terminal boundary')
    src=src.replace(anchor,'if(terminal)rd_reset();'+anchor)
    anchor='qa=choose(s,p,e);'
    if src.count(anchor)!=1:raise ValueError('Missing native decision')
    src=src.replace(anchor,anchor+'if(rd_trace)notes.append("RDQN "+s+" "+rd_mask+" "+qa+" "+rd_scores);')
    raw=src.encode('utf-8')
    if len(raw)>=MAX_AGENT_BYTES:raise ValueError('Neural policy exceeded native budget')
    agent.write_bytes(raw)
