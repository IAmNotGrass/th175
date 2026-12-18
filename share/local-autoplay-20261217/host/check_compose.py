"""Does a sampled episode replay as it was sampled?

usage (cwd = the training root): python3 -I -B ../host/check_compose.py ROLE [--workers 0-7]

Takes the worker logs of the last smoke batch (hard-records/<role>/live-smoke/playback/worker<i>/log),
turns each worker's PAD lines back into a replay with the handoff's route.compose (the way
records and pending audits are made), plays that replay in observe mode (route.events) and
compares the player and enemy health seen there with the worker's own AE2_METRIC lines at
the same frames.
"""
import argparse
import json
import sys
from pathlib import Path

sys.path[:0] = [str(Path.cwd()), str(Path.cwd() / 'v3')]
import route  # noqa: E402

ap = argparse.ArgumentParser()
ap.add_argument('role')
ap.add_argument('--workers', default='0-7')
ap.add_argument('--extra', type=int, default=30,
                help='replay this many frames past the episode end (the replay stops before its last frame runs)')
args = ap.parse_args()
a, b = map(int, args.workers.split('-'))
state = json.loads(Path('hard-records/progress.json').read_text())[args.role]
db = Path('hard-records').resolve()
cut = state['cut']
results = {}
for i in range(a, b + 1):
    log = (db / args.role / f'live-smoke/playback/worker{i}/log').read_text(errors='replace').splitlines()
    pad = '\n'.join(l for l in log if l.startswith('PAD '))
    metrics = [l.split() for l in log if l.startswith('stage7 sample AE2_METRIC ')]
    ends = [int(l.split()[-1]) for l in log if l.startswith('stage7 sample ROUTE_STOP ')]
    end = ends[-1] if ends else int(metrics[-1][-1])
    dest = db / args.role / f'live-smoke/compose-{i}.rpy'
    route.compose(db / args.role / state['input'], cut, pad, end + args.extra, dest)
    rows, _ = route.events(args.role, dest)
    # CHECK rows: ev ct diff hp eh mx scene "frame" n; only changes are logged.
    seen = {int(r[8]): (float(r[3]), float(r[4])) for r in rows}
    sampled = {int(m[23]): (float(m[7]), float(m[5])) for m in metrics}
    frames = sorted(f for f in seen if cut <= f <= end)
    last, bad = None, []
    for f in range(cut, end + 1):
        if f in seen:
            last = seen[f]
        if f in sampled and last is not None and sampled[f] != last:
            bad.append((f, sampled[f], last))
    results[i] = dict(end=end, pad_lines=pad.count('\n') + bool(pad), checked=sum(1 for f in sampled if f <= end),
                      changes_seen=len(frames), mismatches=len(bad), first_mismatch=bad[0] if bad else None,
                      final_seen=last, final_sampled=sampled[max(f for f in sampled if f <= end)])
    print(i, results[i], flush=True)
out = Path('..') / 'smoke' / f'compose-{args.role}.json'
out.write_text(json.dumps(results, indent=1))
sys.exit(1 if any(r['mismatches'] for r in results.values()) else 0)
