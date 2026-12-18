"""Join stage segments of different records of one role into one replay.

usage (from work/autoplay-models): python3 -I -B diagnose/splice.py

A segment is (record, from chapter i start, to chapter j start or the end). Inputs are copied
with their frames shifted so the segments follow each other; a held key is clipped at the
segment edges and rejoined when it continues across one. Entity bounds (VBND) are shifted
with their frames. Writes diagnose/splice-<role>.rpy and the expected chapter frames
(splice-<role>.json): if a stage starts in the same state whatever came before, each stage
replays exactly as in its source record, with the same length.
"""
import json
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parents[1]
H = HERE / 'share/hard-handoff-20261216/hard-records'
sys.path.insert(0, str(HERE.parents[1] / 'tools'))
import rectrace as rt  # noqa: E402

# role: [(record, first stage, last stage)], stages counted from 1, consecutive and complete.
PLANS = {
    'marisa': [('record-b', 1, 3), ('first', 4, 4), ('record-b', 5, 6)],
    'reimu': [('record-b', 1, 4), ('first', 5, 5), ('record-b', 6, 6)],
}


def build(role, plan):
    src = {n: (rt.read_replay(H / role / f'{n}.rpy'), json.loads((H / role / f'{n}.json').read_text()))
           for n in {p[0] for p in plan}}
    base = src[plan[0][0]][0]
    for rp, _ in src.values():
        assert rp['saves'] == base['saves'] and rp['game'] == base['game'] and rp['info']['pins'] == base['info']['pins']
        assert not rp['pads'] and not rp['raw_keys'] and not rp['dinput'], 'keyboard-only records expected'
    keys, vbnd, expect, dst = [], [], [], 0
    for idx, (name, a, b) in enumerate(plan):
        rp, proof = src[name]
        ch = proof['chapters']
        s0 = 0 if idx == 0 else ch[a - 1]['start']
        s1 = ch[b]['start'] if b < len(ch) else rp['info']['frames']
        if idx == 0:
            dst = 0
        shift = dst - s0
        for f, k, hold in rp['keys']:
            lo, hi = max(f, s0), min(f + hold, s1)
            if lo < hi:
                keys.append([lo + shift, k, hi - lo])
        for row in rp['vbnd'] or []:
            if s0 <= row[0] < s1:
                vbnd.append((row[0] + shift,) + tuple(row[1:]))
        for i in range(a, b + 1):
            c = ch[i - 1]
            expect.append(dict(stage=i, source=name, start=c['start'] + shift, win=c['win'] + shift,
                               length=c['win'] - c['start'], damage=c['damage']))
        dst = s1 + shift
    # Rejoin runs of one key that meet at a segment edge.
    keys.sort(key=lambda r: (r[1], r[0]))
    merged = []
    for f, k, hold in keys:
        if merged and merged[-1][1] == k and merged[-1][0] + merged[-1][2] == f:
            merged[-1][2] += hold
        else:
            merged.append([f, k, hold])
    merged = sorted(tuple(r) for r in merged)
    info = dict(base['info'], frames=dst)
    raw = rt.encode_replay(info, base['game'], base['saves'], merged, [], {}, [], vbnd=vbnd)
    out = HERE / 'diagnose' / f'splice-{role}.rpy'
    out.write_bytes(raw)
    back = rt.read_replay(out)
    assert sorted(back['keys']) == merged and back['info']['frames'] == dst
    doc = dict(role=role, plan=plan, frames=dst, winFrame=expect[-1]['win'],
               damage=sum(e['damage'] for e in expect), chapters=expect)
    (HERE / 'diagnose' / f'splice-{role}.json').write_text(json.dumps(doc, indent=1))
    print(role, 'frames', dst, 'expected win', doc['winFrame'], 'damage', doc['damage'],
          'stage lengths', [e['length'] for e in expect], 'vbnd', len(vbnd))


for role, plan in PLANS.items():
    build(role, plan)
