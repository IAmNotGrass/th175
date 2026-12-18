"""Branch search through 剛欲な挑戦 with the characters' current models: clear first.

HP carries over and nothing heals in the challenge (gouyoku_interlude offers life_maxup
only while session life_max <= 16, which never holds), so a clear has about nine hits to
spend over nineteen fights. The search therefore avoids hits rather than picking the best
whole fight:

One host replays the route so far and forks a batch of workers at its end (AE_FORK_AT, as
the story trainer does). Every worker is the character's model (greedy or with epsilon
exploration). A worker stops at its first HP loss, or at the next interlude (the fight
won without a hit), or at the ending. Then, in order of preference:
  next    a worker reached the interlude/ending without a hit: the route goes on from there;
  rewind  the latest first hit is far enough ahead: the route goes on from 120 frames
          before it, with the template's mid-fight checkpoint (AE_CHECKPOINT) at that frame
          (300 and 600 frames when every branch from there is hit at once);
  accept  no way past the hit was found in `batches` batches: take the hit (latest first).
A level with no option at all (every hit fatal) sends the search back one level.

    python3 search.py reimu --difficulty easy --width 8
"""
import os
for _k in ('OMP_NUM_THREADS', 'OPENBLAS_NUM_THREADS', 'MKL_NUM_THREADS'):
    os.environ.setdefault(_k, '1')   # one thread each: many searches share the machine

import argparse  # noqa: E402
import json  # noqa: E402
import queue  # noqa: E402
import random  # noqa: E402
import shutil  # noqa: E402
import signal  # noqa: E402
import subprocess  # noqa: E402
import sys  # noqa: E402
import threading  # noqa: E402
import time  # noqa: E402
from pathlib import Path  # noqa: E402

import challenge as ch  # noqa: E402
from route import rt, compose, goals, digest  # noqa: E402  (challenge.py set sys.path)
from late_practice import checkpoint  # noqa: E402

EPS = (.02, .04, .06, .09, .12, .16, .2, .25, .3)
REWINDS = (120, 300, 600)  # frames kept clear before a hit: first try, then when stuck
MIN_GAIN = 60      # a rewind must move the route on by at least this much
SEGMENT = 15000    # a worker that neither wins nor gets hit by then is stopped (4x after the final win)
# host/build.py --out host/fast-ext --only wide: fast/wide plus EXTEND, so the host that sampled a
# level replays on to the next level's cut instead of a new host replaying the route from frame 1.
EXT = str(ch.HERE.parent / 'host' / 'fast-ext' / 'wide')


def show(*args):
    print(time.strftime('%T'), *args, flush=True)


def initial(role, path):
    goal = goals[role]
    saves = [dict(name=n, data=(ch.saves(role) / n).read_bytes()) for n in ('save.dat', 'system.dat')]
    path.write_bytes(rt.encode_replay(dict(goal['info'], frames=1), goal['game'], saves, [], [], {}, [], vbnd=[]))


class Host:
    """fast/wide replaying `rp` to frame `cut`, then forking workers per batch."""

    def __init__(self, rp, cut, workdir, server_path, budget, binary='fast/wide'):
        self.dir = workdir
        if self.dir.exists():
            shutil.rmtree(self.dir)
        self.dir.mkdir(parents=True)
        self.cut = cut
        env = dict(os.environ, SDL_VIDEO_DRIVER='dummy', SDL_AUDIO_DRIVER='dummy', SDL_RENDER_DRIVER='software',
                   TH175_NODRAW='1', AE_FORK_AT=str(cut), AE_INFER_SOCKET=server_path)
        for k in ('AE_OBSERVE', 'AE_SLOTS'):
            env.pop(k, None)
        self.p = subprocess.Popen(
            [binary, 'mounts', 'lib/script/boot.nut', '--sdl', '--invoke-main', '--startup', '--play',
             str(Path(rp).resolve()), '--user-data', str(self.dir), '--frames', str(cut + budget),
             '--no-liquid-streams'], cwd=ch.TRAIN, env=env, stdin=subprocess.PIPE, stdout=subprocess.DEVNULL,
            stderr=subprocess.PIPE, text=True, errors='replace', start_new_session=True)
        self.q = queue.Queue()

        def watch():
            for line in self.p.stderr:
                if line.startswith(('READY ', 'DONE ', 'THREADS ', 'SAMPLER_')):
                    self.q.put(line.strip())
            self.q.put('EXIT')
        threading.Thread(target=watch, daemon=True).start()
        t0 = time.monotonic()
        try:
            status = self.q.get(timeout=1800)
            if status != f'READY {cut}':
                raise RuntimeError(f'host did not reach frame {cut}: {status}')
        except BaseException:
            # Also on SIGTERM (SystemExit) while the host replays: it must not outlive the search.
            self.kill()
            raise
        self.replay_seconds = time.monotonic() - t0

    def kill(self):
        try:
            os.killpg(self.p.pid, signal.SIGKILL)
        except OSError:
            pass
        self.p.wait()

    def extend(self, keys, cut, timeout=1800):
        """Replay on with `keys` [(frame, vk, hold)] from this cut and fork again at `cut` (fast-ext host)."""
        f = self.dir / 'extend.txt'
        f.write_text(''.join(f'{a} {b} {c}\n' for a, b, c in keys))
        t0 = time.monotonic()
        self.p.stdin.write(f'EXTEND {f} {cut}\n')
        self.p.stdin.flush()
        try:
            status = self.q.get(timeout=timeout)
            if status != f'READY {cut}':
                raise RuntimeError(f'host did not extend to frame {cut}: {status}')
        except BaseException:
            self.kill()
            raise
        self.cut = cut
        self.replay_seconds = time.monotonic() - t0

    def batch(self, agents, timeout=3600):
        play = self.dir / 'playback'
        dirs = []
        for i, src in enumerate(agents):
            d = play / f'worker{i}'
            d.mkdir(parents=True, exist_ok=True)
            for name in ('save.dat', 'system.dat'):
                if (play / name).is_file():
                    shutil.copyfile(play / name, d / name)
            (d / 'log').unlink(missing_ok=True)
            (d / 'agent.nut').write_text(src)
            dirs.append(d)
        self.p.stdin.write(f'{len(agents)}\n')
        self.p.stdin.flush()
        status = self.q.get(timeout=timeout)
        if not status.startswith(f'DONE {len(agents)} '):
            raise RuntimeError(status)
        return [(d / 'log').read_text(errors='replace') if (d / 'log').is_file() else '' for d in dirs]

    def close(self):
        try:
            self.p.stdin.close()
            self.p.wait(5)
        except (subprocess.TimeoutExpired, BrokenPipeError, OSError):
            self.kill()


def verify_local(rp, role, difficulty, end, workdir):
    """Replay a finished route from frame 1 on the host, without agents, and read the challenge
    result from the save it wrote. A fork's run and a replay of its keys disagreed once
    (TRAINING.md, kanako-normal route-75), so a clear only counts if its replay ends with a record."""
    from verify_original import result
    if workdir.exists():
        shutil.rmtree(workdir)
    workdir.mkdir(parents=True)
    env = dict(os.environ, SDL_VIDEO_DRIVER='dummy', SDL_AUDIO_DRIVER='dummy', SDL_RENDER_DRIVER='software',
               TH175_NODRAW='1')
    for k in ('AE_OBSERVE', 'AE_SLOTS', 'AE_FORK_AT', 'AE_INFER_SOCKET'):
        env.pop(k, None)
    p = subprocess.run([EXT, 'mounts', 'lib/script/boot.nut', '--sdl', '--invoke-main', '--startup', '--play',
                        str(Path(rp).resolve()), '--user-data', str(workdir), '--frames', str(end + 600),
                        '--no-liquid-streams'], cwd=ch.TRAIN, env=env, stdin=subprocess.DEVNULL,
                       stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, timeout=3600, start_new_session=True)
    pump = [l for l in p.stdout.decode(errors='replace').splitlines() if l.startswith('FRAME_PUMP')]
    save = workdir / 'playback' / 'save.dat'
    got = result(save, role, difficulty) if save.is_file() else None
    return dict(exit=p.returncode, pump=pump[-1] if pump else None, record=got)


def fields_of(body):
    return dict(x.split('=', 1) for x in body.split() if '=' in x)


def outcome(text, cut):
    """One worker: where it stopped (interlude/ending/hit), its PAD lines and metric rows."""
    lines = text.splitlines()
    notes = [l for l in lines if l.startswith('stage7 sample CH_')]
    s = ch.parse(notes)
    r = dict(pad='\n'.join(l for l in lines if l.startswith('PAD ')), end=None, done=False, hit=None,
             hit_hp=None, stall=False, enemies=[f[2].get('enemy') for f in s['fights'] if f[1] == 'begin'],
             errors=[l.strip()[:200] for l in lines if 'SAMPLER_' in l or 'AE2 ' in l or 'mismatch' in l or 'CH_ERROR' in l],
             rows=[l.split() for l in lines if l.startswith('stage7 sample AE2_METRIC ')])
    for l in notes:
        body = l[len('stage7 sample '):].strip()
        frame = int(body.rsplit(' frame ', 1)[1])
        f = fields_of(body.rsplit(' frame ', 1)[0])
        if l.startswith('stage7 sample CH_HIT ') and r['hit'] is None:
            r.update(hit=frame, hit_hp=float(f['hp']), hit_was=float(f['was']), hit_ehp=f.get('ehp'))
        elif l.startswith('stage7 sample CH_CUT ') and r['hit'] is None:
            r.update(end=frame, hp=float(f.get('hp', '-1')), items=f.get('items'), summary=f)
        elif l.startswith('stage7 sample CH_FINAL ') and r['hit'] is None:
            # The final fight is won; a hand-over point if the worker does not reach the record.
            r.update(final=frame, final_hp=float(f.get('hp', '-1')), final_summary=f)
        elif l.startswith('stage7 sample CH_STALL '):
            r['stall'] = True
    if s['end'] and r['hit'] is None and 'record.' in json.dumps(s['end'][1]):
        frame, f = s['end']
        ends = [x for x in s['fights'] if x[1] == 'end']
        r.update(end=frame, done=True, hp=float(ends[-1][2].get('hp', '-1')) if ends else -1, summary=f)
    elif r.get('final') and r['end'] is None:
        r.update(end=r['final'], hp=r['final_hp'], summary=r['final_summary'])
    return r


def options(runs, top):
    """The ways on from this level, best first."""
    cut, hp = top['cut'], top['hp']
    out = []
    for r in sorted((r for r in runs if r['end'] is not None), key=lambda r: (r['done'], -r['end']), reverse=True):
        out.append(dict(kind='next', end=r['end'], cut=r['end'] + 1, hp=r['hp'], done=r['done'], enemies=r['enemies'],
                        items=r.get('items'), summary=r.get('summary'), pad=r['pad'], cp=None))
    hits = sorted((r for r in runs if r['hit'] is not None), key=lambda r: r['hit'], reverse=True)
    seen = set()
    for i, r in enumerate(hits):
        # The latest hit also gets longer rewinds: a child level where every branch is hit at
        # once comes back here (STUCK) and tries them before taking the hit.
        for back in (REWINDS if i == 0 else REWINDS[:1]):
            # The last playable metric frame clear of the hit (the template restores its phase there).
            rows = [a for a in r['rows'] if a[13] == '1' and int(a[-1]) <= r['hit'] - back
                    and int(a[-1]) >= cut + MIN_GAIN and not int(float(a[15]))]
            if rows and (id(r), int(rows[-1][-1])) not in seen:
                row = rows[-1]
                at = int(row[-1])
                seen.add((id(r), at))
                out.append(dict(kind='rewind', end=at - 1, cut=at, hp=hp, done=False, enemies=r['enemies'],
                                pad=r['pad'], cp=checkpoint(row), hit=r['hit'], back=back))
    for r in sorted((r for r in hits if r['hit_hp'] > 0), key=lambda r: (r['hit_hp'], r['hit']), reverse=True):
        # Go on from the frame that first shows the hit, with the phase the worker had there.
        rows = [a for a in r['rows'] if int(a[-1]) == r['hit']]
        if not rows:
            continue
        out.append(dict(kind='accept', end=r['hit'] - 1, cut=r['hit'], hp=r['hit_hp'], done=False,
                        enemies=r['enemies'], pad=r['pad'], cp=checkpoint(rows[-1]), hit=r['hit']))
    return out


def search(role, difficulty, width, batches, root, budget=5_000_000, resume=False):
    import torch
    torch.set_num_threads(1)
    torch.set_num_interop_threads(1)
    import smoke_sample  # noqa: F401
    from smoke_sample import CPUPair
    from wide_net import Server

    root.mkdir(parents=True, exist_ok=True)
    log = open(root / 'search.jsonl', 'a')
    doc = ch.load(role)
    actor = CPUPair(width)
    sock = f'/tmp/chsearch-{os.getpid()}-{role}.sock'
    server = Server(sock, width, actor)
    actor.configure(doc['teacher'], doc['primary'])
    base = root / 'route-0.rpy'
    stack = []
    if resume and base.is_file():
        # Every saved level comes back; one that is backtracked into samples its branches afresh.
        stack = [dict(rp=base, cut=1, hp=100.0, cp=None, options=None, tried=0, hits=0)]
        for level in range(1, 1000):
            f = root / f'route-{level}.json'
            if not f.is_file():
                break
            info = json.loads(f.read_text())
            rp = root / f'route-{level}.rpy'
            if not rp.is_file() or digest(rp) != info['sha256']:
                # Stopped between writing the route and its json: go on from the level before.
                show(role, 'RESUME level', level, 'does not match its json; stopping before it')
                break
            stack[-1]['tried'] = 1
            stack.append(dict(rp=rp, cut=info['cut'], hp=info['hp'], cp=info.get('cp'), options=None, tried=0,
                              hits=info.get('hits', 0)))
        show(role, 'RESUME level', len(stack) - 1, 'cut', stack[-1]['cut'], 'hp', stack[-1]['hp'])
    if not stack:
        initial(role, base)
        stack = [dict(rp=base, cut=1, hp=100.0, cp=None, options=None, tried=0, hits=0)]
    turn = 0
    host, at = None, -1     # the host stays at the cut of level `at` between levels
    try:
        while True:
            top = stack[-1]
            if top['options'] is None:
                level = len(stack) - 1
                how = None
                if host and at == level - 1 and top.get('ext') is not None:
                    try:
                        host.extend(top['ext'], top['cut'])
                        how = 'extend'
                    except (RuntimeError, queue.Empty, OSError) as e:
                        show(role, 'HOST_FAIL extend level', level, str(e)[:160])
                if how is None:
                    if host:
                        host.close()
                        host = None
                    try:
                        host = Host(top['rp'], top['cut'], root / 'live', sock, budget, binary=EXT)
                        how = 'replay'
                    except (RuntimeError, queue.Empty, OSError) as e:
                        # The route does not reach its cut (seen once after a backtrack): drop the level.
                        show(role, 'HOST_FAIL replay level', level, str(e)[:160])
                        host, at = None, -1
                        top['options'], top['tried'] = [], 0
                        continue
                at = level
                show(role, 'level', level, 'cut', top['cut'], 'hp', top['hp'], how, round(host.replay_seconds, 1), 's')
                runs = []
                found = []
                try:
                    for b in range(batches):
                        turn += 1
                        agents = []
                        for i in range(width):
                            greedy = b == 0 and i == 0
                            # Fresh seeds every time: a level sampled again after a restart or a
                            # backtrack must not repeat the branches it found before.
                            seed = 1234 if greedy else random.randrange(1, 2147483647)
                            eps = 0.0 if greedy else EPS[(turn + i) % len(EPS)]
                            agents.append(ch.build(role, difficulty, eps, seed, until=1, index=i, nohit=True,
                                                   limit=SEGMENT, cp=top['cp']))
                        server.begin(doc['model'])
                        t0 = time.monotonic()
                        batch = [outcome(t, top['cut']) for t in host.batch(agents)]
                        runs += batch
                        found = options(runs, top)
                        kinds = [o['kind'] for o in found]
                        row = dict(time=time.strftime('%F %T'), role=role, difficulty=difficulty, level=len(stack) - 1,
                                   cut=top['cut'], hp=top['hp'], batch=b, seconds=round(time.monotonic() - t0, 1),
                                   width=width, next=kinds.count('next'), rewind=kinds.count('rewind'),
                                   accept=kinds.count('accept'), stall=sum(r['stall'] for r in batch),
                                   hits=sorted((r['hit'] - top['cut'] for r in batch if r['hit']), reverse=True)[:8],
                                   best=found and {k: found[0].get(k) for k in ('kind', 'cut', 'hp', 'enemies', 'items')},
                                   errors=[e for r in batch for e in r['errors']][:3])
                        print(json.dumps(row, ensure_ascii=False), file=log, flush=True)
                        show(role, 'level', row['level'], 'batch', b, 'next', row['next'], 'rewind', row['rewind'],
                             'accept', row['accept'], 'hits+', row['hits'][:4], 'in', row['seconds'], 's')
                        if row['errors']:
                            show(role, 'ERRORS', row['errors'])
                        # A batch costs seconds and a level's replay a minute or more: look wider
                        # before settling for a rewind, so a fight takes fewer levels.
                        if found and found[0]['kind'] == 'next':
                            break
                except (RuntimeError, queue.Empty, OSError) as e:
                    show(role, 'HOST_FAIL batch level', level, str(e)[:160])
                    host.close()
                    host, at = None, -1
                top['options'] = found
                top['tried'] = 0
                parent = stack[-2] if len(stack) > 1 else None
                if (found and found[0]['kind'] == 'accept' and parent and parent['options'] is not None
                        and parent['tried'] < 3
                        and any(o['kind'] == 'rewind' for o in parent['options'][parent['tried']:])):
                    # Every branch is hit soon after this cut: first try the parent's next branch
                    # (an earlier rewind), then take the hit.
                    stack.pop()
                    show(role, 'STUCK at level', len(stack), '- trying the parent\'s next branch')
                    continue
            if top['tried'] >= min(len(top['options']), 4):
                stack.pop()
                if not stack:
                    show(role, 'GIVE_UP')
                    return None
                show(role, 'BACKTRACK to level', len(stack) - 1)
                continue
            pick = top['options'][top['tried']]
            top['tried'] += 1
            level = len(stack)
            dest = root / f'route-{level}.rpy'
            tmp = dest.with_suffix('.tmp')
            compose(top['rp'], top['cut'], pick['pad'], pick['end'], tmp)
            tmp.replace(dest)
            hits = top['hits'] + (pick['kind'] == 'accept')
            info = dict(level=level, kind=pick['kind'], cut=pick['cut'], hp=pick['hp'], done=pick['done'],
                        cp=pick['cp'], hits=hits, enemies=pick['enemies'], items=pick.get('items'),
                        summary=pick.get('summary'), sha256=digest(dest))
            (root / f'route-{level}.json').write_text(json.dumps(info, indent=1, ensure_ascii=False))
            show(role, pick['kind'].upper(), 'level', level, 'cut', pick['cut'], 'hp', pick['hp'], 'hits', hits,
                 'enemies', pick['enemies'], 'items', pick.get('items'))
            if pick['done']:
                show(role, 'DONE level', level, '- replaying it from frame 1 to check the record')
                check = verify_local(dest, role, difficulty, pick['end'], root / 'check')
                info['local_check'] = check
                (root / f'route-{level}.json').write_text(json.dumps(info, indent=1, ensure_ascii=False))
                show(role, 'LOCAL_CHECK', json.dumps(check, ensure_ascii=False)[:300])
                if not check['record']:
                    show(role, 'CLEAR_UNVERIFIED - trying the next option')
                    continue
                final = root / f'{role}-{difficulty}-challenge.rpy'
                shutil.copyfile(dest, final)
                (root / 'clear.json').write_text(json.dumps(info, indent=1, ensure_ascii=False))
                show(role, 'CLEAR', final)
                return final
            for stale in root.glob('route-*.*'):
                if stale.suffix in ('.rpy', '.json') and int(stale.stem.split('-')[1]) > level:
                    stale.unlink()
            # The new level's own keys, for a host still at this level's cut (Host.extend).
            ext = [k for k in rt.read_replay(dest)['keys'] if k[0] >= top['cut']]
            stack.append(dict(rp=dest, cut=pick['cut'], hp=pick['hp'], cp=pick['cp'], options=None, tried=0,
                              hits=hits, ext=ext))
    finally:
        if host:
            host.close()
        server.close()
        log.close()


def main():
    # pkill/kill: run the finally blocks, so the host (its own session) is stopped too.
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(1))
    ap = argparse.ArgumentParser()
    ap.add_argument('role')
    ap.add_argument('--difficulty', default='easy', choices=sorted(ch.DIFFICULTY))
    ap.add_argument('--width', type=int, default=8)
    ap.add_argument('--batches', type=int, default=3)
    ap.add_argument('--tag')
    ap.add_argument('--resume', action='store_true')
    a = ap.parse_args()
    root = ch.HERE / 'search' / (a.tag or f'{a.role}-{a.difficulty}')
    search(a.role, a.difficulty, a.width, a.batches, root, resume=a.resume)


if __name__ == '__main__':
    main()
