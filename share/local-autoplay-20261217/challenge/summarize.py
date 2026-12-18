"""Table of challenge runs: python3 summarize.py [GLOB] (default: every runs/*/summary.json)."""
import json
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent


def row(s):
    fights = [f for f in s['fights'] if f[1] == 'begin']
    ends = [f for f in s['fights'] if f[1] == 'end']
    won = [f for f in ends if int(float(f[2].get('ehp', '1'))) <= 0 and int(float(f[2].get('hp', '0'))) > 0]
    last = fights[-1][2] if fights else {}
    lost = ends[-1][2] if ends and ends[-1] not in won else None
    items = (ends[-1][2].get('items') if ends else '-') or '-'
    end = s.get('end')
    clear = bool(end and 'record.' in json.dumps(end))
    return dict(tag=s['tag'], role=s['role'], diff=s['difficulty'], fights=len(fights), won=len(won),
                lost_to=(last.get('enemy') if lost else '-'), lost_ehp=(lost or {}).get('ehp', '-'),
                hp_before=last.get('hp', '-'), damage=(ends[-1][2].get('damage') if ends else '-'),
                items=items, clear=clear, exit=s['exit'], seconds=s['seconds'], errors=len(s['errors']))


def main():
    pattern = sys.argv[1] if len(sys.argv) > 1 else '*'
    rows = []
    for f in sorted((HERE / 'runs').glob(pattern + '/summary.json')):
        rows.append(row(json.loads(f.read_text())))
    keys = ['tag', 'fights', 'won', 'lost_to', 'lost_ehp', 'hp_before', 'damage', 'items', 'clear', 'exit', 'seconds', 'errors']
    print('| ' + ' | '.join(keys) + ' |')
    print('|' + '---|' * len(keys))
    for r in rows:
        print('| ' + ' | '.join(str(r[k]) for k in keys) + ' |')


if __name__ == '__main__':
    main()
