"""On the rental, cwd = train: replay a role's current record in observe mode (the trainer's
audit, route.verify) and compare with the record's own proof JSON."""
import json, sys, time
from pathlib import Path
sys.path[:0] = [str(Path.cwd()), str(Path.cwd() / 'v3')]
import route

role = sys.argv[1]
state = json.loads(Path('hard-records/progress.json').read_text())[role]
p = Path('hard-records') / role / state['record']['file']
stage = len(json.loads(Path('goals.json').read_text())[role]['stages'])
t = time.time()
got = route.verify(role, stage, p)
want = json.loads(p.with_suffix('.json').read_text())
same = sorted(k for k in set(got) & set(want) if got[k] == want[k])
diff = sorted(k for k in set(got) & set(want) if got[k] != want[k])
print('verify', role, p.name, 'seconds', round(time.time() - t, 1), 'same', same, 'diff', diff,
      'only-proof', sorted(set(want) - set(got)), 'only-run', sorted(set(got) - set(want)), flush=True)
sys.exit(1 if diff else 0)
