"""Practice starts on the record's own route through its last stage (2026-12-17 08:xx).

flandre, toutetu and yorigami_js never cleared their last stage from its start: their play
dies in the middle phases, so the late phases get no experience. A start on the record's own
route (the record's inputs up to a frame, then the network) lets them practise every phase,
and a clear from such a start that beats the record's own ending is an improvement.

trace() replays the record with an observer that runs the campaign script's own chapter and
phase counters from the stage's first frame, as a branch forked at the stage start would, and
prints the checkpoint fields (wide_host checks them on the first frame after the fork).
starts() picks the points: the first actionable frame of each boss phase, and one and two
thirds into the long phases. hard_records walks them from the last one backwards.
"""
import json
import os
import subprocess
import tempfile
import threading
import traceback
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

FIELDS = ('stage', 'phase', 'ehp', 'emax', 'hp', 'water', 'energy', 'continues', 'frame')
ROW = ('frame', 'stage', 'phase', 'ehp', 'emax', 'hp', 'water', 'energy', 'continues',
       'enable', 'scene')


def probe(src, role, begin):
    """Observer source: the campaign's own chapter()/phase_update(), counted from `begin`."""
    a = src.index('local function chapter(')
    tail = 'return aphase;\n}'
    b = src.index(tail, a) + len(tail)
    counters = src[a:b]
    if 'local function phase_update(' not in counters or 'local astage=' not in counters:
        raise ValueError('unexpected campaign counters')
    return '\n'.join([
        'local function ar(o,k,f=null){if(o==null)return f;try{local v=o[k];return v==null?f:v;}catch(err){return f;}}',
        'local function an(o,k,f=0){local v=ar(o,k,f);return typeof v=="integer"||typeof v=="float"?v:f;}',
        'local AE_ROLE=' + json.dumps(role) + ';',
        counters,
        'function frame(n){',
        '    if(n<%d)return null;' % begin,
        '    local root=::getroottable(),c=ar(ar(root,"scene"),"contents"),session=ar(ar(root,"lib"),"session_data");',
        '    local story=ar(c,"story_event"),obj=ar(ar(c,"battle_stage"),"obj"),p=ar(obj,"player"),e=ar(obj,"enemy");',
        '    local ev=ar(story,"event_id","-"),st=chapter(ev,an(session,"stage_number",-1)),ct=an(session,"continue_count");',
        '    if(ar(story,"player_char")!=AE_ROLE)return null;',
        '    local ph=phase_update(st,ct,p,e);',
        '    if(n%60!=0)return null;',
        '    return ["@STAGE7 TRACE "+n+" "+st+" "+ph+" "+an(e,"life")+" "+an(e,"life_max")+" "+an(p,"life")+',
        '      " "+an(p,"water_pre_charge")+" "+an(p,"dash_limit")+" "+ct+" "+(ar(p,"enable_input")==true?1:0)+',
        '      " "+an(story,"scene_id",-1)];',
        '}',
    ]) + '\n'


def trace(home, role, stage, path, begin, timeout=1800):
    """Rows (dicts of ROW) every 60th frame from `begin` while the role is on screen."""
    src = (home / f'campaign/{role}-{stage}.nut').read_text()
    with tempfile.TemporaryDirectory(dir=Path(path).parent) as tmp:
        nut = Path(tmp) / 'trace.nut'
        nut.write_text(probe(src, role, begin))
        env = dict(os.environ, SDL_VIDEO_DRIVER='dummy', SDL_AUDIO_DRIVER='dummy',
                   SDL_RENDER_DRIVER='software', TH175_NODRAW='1', AE_OBSERVE='1')
        env.pop('AE_FORK_AT', None)
        p = subprocess.run(['fast/sampler', 'mounts', 'lib/script/boot.nut', '--sdl', '--invoke-main',
                            '--startup', '--play', str(Path(path).resolve()), '--user-data', tmp,
                            '--no-liquid-streams', '--autoplay', str(nut)],
                           cwd=home, env=env, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE,
                           timeout=timeout)
    if p.returncode:
        raise RuntimeError(p.stderr[-500:].decode(errors='replace'))
    rows = []
    for line in p.stderr.decode(errors='replace').splitlines():
        if not line.startswith('stage7 sample TRACE '):
            continue
        a = line.split()
        if int(a[3]) != int(a[-1]):
            raise ValueError('trace frame differs from the host frame: ' + line[:120])
        rows.append(dict(zip(ROW, (int(float(x)) for x in a[3:3 + len(ROW)]))))
    return rows


def starts(rows, stage, begin, win):
    """Fork points on the record's route, in frame order (see the module docstring)."""
    ok = [r for r in rows if r['stage'] == stage and r['enable'] == 1 and r['continues'] == 0
          and r['scene'] == 1 and r['emax'] > 1 and r['hp'] > 0 and r['ehp'] > 0
          and begin + 240 < r['frame'] < win - 240]
    picked = {}
    for phase in sorted({r['phase'] for r in ok}):
        group = [r for r in ok if r['phase'] == phase]
        span = group[-1]['frame'] - group[0]['frame']
        marks = (0, 1 / 3, 2 / 3) if span >= 1200 else (0,)
        for m in marks:
            r = min(group, key=lambda r: abs(r['frame'] - (group[0]['frame'] + m * span)))
            picked[r['frame']] = {k: r[k] for k in FIELDS}
    return [picked[k] for k in sorted(picked)]


class Cache:
    """One background trace per record; the trainer never waits for one."""
    def __init__(self, home, root, workers=2):
        self.home, self.root = Path(home), Path(root)
        self.pool = ThreadPoolExecutor(max_workers=workers)
        self.jobs = {}
        self.lock = threading.Lock()

    def file(self, role, record):
        return self.root / role / f"record-starts-{record['sha256'][:16]}.json"

    def get(self, role, record):
        """The starts for this record, or None while they are being traced (or failed)."""
        f = self.file(role, record)
        if f.is_file():
            doc = json.loads(f.read_text())
            if doc.get('sha256') == record['sha256']:
                return doc['starts']
        with self.lock:
            job = self.jobs.get(f)
            if job is None:
                self.jobs[f] = self.pool.submit(self.build, role, record, f)
                print('RECORD_TRACE', role, record['file'], record['sha256'][:12], flush=True)
                return None
        if job.done() and job.exception() is None:
            return job.result()
        return None

    def build(self, role, record, f):
        try:
            stage = len(record['chapters'])
            chapter = record['chapters'][-1]
            path = self.root / role / record['file']
            rows = trace(self.home, role, stage, path, chapter['start'])
            found = starts(rows, stage, chapter['start'], chapter['win'])
            doc = dict(sha256=record['sha256'], file=record['file'], stage=stage,
                       begin=chapter['start'], win=chapter['win'],
                       phases=sorted({r['phase'] for r in rows if r['stage'] == stage}),
                       starts=found)
            tmp = f.with_suffix('.new')
            tmp.write_text(json.dumps(doc, separators=(',', ':')))
            tmp.replace(f)
            print('RECORD_STARTS', role, len(found), [(c['frame'], c['phase']) for c in found], flush=True)
            return found
        except Exception:
            traceback.print_exc()
            print('RECORD_TRACE_FAILED', role, flush=True)
            raise
