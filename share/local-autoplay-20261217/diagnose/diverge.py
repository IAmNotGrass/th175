"""Where do two records of one role part ways, and how do their chapters line up?

usage (from work/autoplay-models): python3 -I -B diagnose/diverge.py
"""
import json
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parents[1]
H = HERE / 'share/hard-handoff-20261216/hard-records'
sys.path.insert(0, str(HERE.parents[1] / 'tools'))
import rectrace  # noqa: E402

PAIRS = {'kanako': ('first', 'record-a'), 'marisa': ('first', 'record-b'),
         'reimu': ('first', 'record-b'), 'yorigami_js': ('first', 'record-a')}
for role, (a, b) in PAIRS.items():
    ra, rb = (rectrace.read_replay(H / role / f'{n}.rpy') for n in (a, b))
    ja, jb = (json.loads((H / role / f'{n}.json').read_text()) for n in (a, b))
    ka, kb = sorted(ra['keys']), sorted(rb['keys'])
    first_diff = next((min(x[0], y[0]) for x, y in zip(ka, kb) if x != y), None)
    same_saves = [s['data'] for s in ra['saves']] == [s['data'] for s in rb['saves']]
    print(f'== {role}: {a} {ra["info"]["frames"]} frames vs {b} {rb["info"]["frames"]}; '
          f'first input difference at frame {first_diff}; same embedded saves {same_saves}; '
          f'vbnd {len(ra["vbnd"] or [])}/{len(rb["vbnd"] or [])}')
    for i, (ca, cb) in enumerate(zip(ja['chapters'], jb['chapters']), 1):
        print(f'   stage {i}: start {ca["start"]:>6} / {cb["start"]:>6} (shift {cb["start"]-ca["start"]:>+6})'
              f'  win {ca["win"]:>6} / {cb["win"]:>6}  damage {ca["damage"]:>3} / {cb["damage"]:>3}'
              f'  length {ca["win"]-ca["start"]:>6} / {cb["win"]-cb["start"]:>6}')
