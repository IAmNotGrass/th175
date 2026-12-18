"""Keep the challenge searches (search.py) running on this machine.

    setsid nohup ../.venv/bin/python -B supervise.py >> logs/supervise.out 2>&1 < /dev/null &

Reads jobs.json every minute (edit it while this runs; a job removed from the list is stopped):
  {"max_running": 8, "jobs": [{"role": "kanako", "difficulty": "easy", "width": 8, "batches": 2}, ...]}
Jobs earlier in the list start first. A job whose search/<role>-<difficulty>/clear.json exists is
done and is not started again. A search that exits is started again with --resume (after 30 s, or
10 min after three exits within 10 min). Writes status.json and STATUS.md every minute.
SIGTERM stops the searches (each stops its own host) and then this process. Only one instance
runs at a time (supervise.lock).
"""
import fcntl
import json
import os
import signal
import subprocess
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
PY = str(HERE.parent / '.venv/bin/python')


def show(*args):
    print(time.strftime('%F %T'), *args, flush=True)


def tail_lines(path, n=4000):
    try:
        with open(path, 'rb') as f:
            f.seek(0, 2)
            size = f.tell()
            f.seek(max(0, size - 400_000))
            return f.read().decode(errors='replace').splitlines()[-n:]
    except OSError:
        return []


def job_status(job, proc, info):
    name = f"{job['role']}-{job['difficulty']}"
    root = HERE / 'search' / name
    st = dict(name=name, state='cleared' if (root / 'clear.json').is_file() else
              ('running' if proc and proc.poll() is None else 'waiting'),
              restarts=info.get('restarts', 0))
    levels = sorted((int(f.stem.split('-')[1]), f) for f in root.glob('route-*.json'))
    if levels:
        d = json.loads(levels[-1][1].read_text())
        st.update(level=levels[-1][0], cut=d['cut'], hp=d['hp'], hits=d.get('hits'), enemies=d.get('enemies'),
                  updated=time.strftime('%F %T', time.localtime(levels[-1][1].stat().st_mtime)))
    lines = [l for l in tail_lines(HERE / 'logs' / f'search-{name}.out') if not l.startswith('<frozen')]
    st['last'] = lines[-1][:160] if lines else ''
    return st


def main():
    lock = open(HERE / 'supervise.lock', 'w')
    try:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except OSError:
        sys.exit('supervise.py is already running')
    lock.write(str(os.getpid()))
    lock.flush()
    procs, info = {}, {}
    stopping = []
    signal.signal(signal.SIGTERM, lambda *_: stopping.append(1))
    show('supervisor start pid', os.getpid())
    while not stopping:
        try:
            cfg = json.loads((HERE / 'jobs.json').read_text())
        except (OSError, ValueError) as e:
            show('jobs.json unreadable:', e)
            time.sleep(60)
            continue
        jobs = cfg['jobs']
        wanted = {f"{j['role']}-{j['difficulty']}": j for j in jobs}
        now = time.time()
        # Stop searches that left the list.
        for name in list(procs):
            if name not in wanted and procs[name].poll() is None:
                show('stop', name, '(not in jobs.json)')
                procs[name].terminate()
        for name, p in list(procs.items()):
            if p.poll() is not None:
                i = info.setdefault(name, {})
                i['exits'] = [t for t in i.get('exits', []) if now - t < 600] + [now]
                i['restarts'] = i.get('restarts', 0) + 1
                i['after'] = now + (600 if len(i['exits']) >= 3 else 30)
                show('exited', name, 'code', p.returncode, 'restart after', round(i['after'] - now), 's')
                del procs[name]
        # A search waiting to be restarted keeps its place: the queue must not take it.
        running = sum(1 for p in procs.values() if p.poll() is None) + sum(
            1 for n, i in info.items() if i.get('after', 0) > now and n in wanted and n not in procs
            and not (HERE / 'search' / n / 'clear.json').is_file())
        for j in jobs:
            name = f"{j['role']}-{j['difficulty']}"
            if name in procs or running >= cfg.get('max_running', 8):
                continue
            if (HERE / 'search' / name / 'clear.json').is_file():
                continue
            if info.get(name, {}).get('after', 0) > now:
                continue
            log = open(HERE / 'logs' / f'search-{name}.out', 'a')
            procs[name] = subprocess.Popen(
                [PY, '-B', 'search.py', j['role'], '--difficulty', j['difficulty'], '--width', str(j.get('width', 8)),
                 '--batches', str(j.get('batches', 2)), '--resume'],
                cwd=HERE, stdout=log, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL)
            running += 1
            show('start', name, 'pid', procs[name].pid)
        status = [job_status(j, procs.get(f"{j['role']}-{j['difficulty']}"), info.get(f"{j['role']}-{j['difficulty']}", {}))
                  for j in jobs]
        (HERE / 'status.json').write_text(json.dumps(dict(time=time.strftime('%F %T'), jobs=status), indent=1,
                                                     ensure_ascii=False))
        rows = ['| job | state | level | hp | hits | enemy | route updated | restarts |', '|---|---|---|---|---|---|---|---|']
        for s in status:
            rows.append(f"| {s['name']} | {s['state']} | {s.get('level', '-')} | {s.get('hp', '-')} | {s.get('hits', '-')} | "
                        f"{','.join(s.get('enemies') or []) or '-'} | {s.get('updated', '-')} | {s['restarts']} |")
        (HERE / 'STATUS.md').write_text(f"# Challenge search status ({time.strftime('%F %T')})\n\n" + '\n'.join(rows) + '\n')
        for _ in range(60):
            if stopping:
                break
            time.sleep(1)
    show('supervisor stopping')
    for p in procs.values():
        if p.poll() is None:
            p.terminate()
    for p in procs.values():
        try:
            p.wait(60)
        except subprocess.TimeoutExpired:
            p.kill()
    show('supervisor stopped')


if __name__ == '__main__':
    main()
