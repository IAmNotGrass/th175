"""Play a challenge route on the original (Proton, tools/run_recorder.py) and read the result it saved.

    python3 -I verify_original.py search/reimu-easy/reimu-easy-challenge.rpy reimu easy

Uses the same playback options as ../verify-original/run_originals.sh. Afterwards it prints the
recorder's playback summary and savedata.gouyoku_result[<difficulty>][<role>] from the save.dat the
replay wrote (work/oracle/game/replays/playback/), and keeps a copy of that save next to the route.
"""
import json
import shutil
import subprocess
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[2]
sys.path.insert(0, str(REPO / 'tools'))
import save_codec as sc  # noqa: E402


def result(save, role, difficulty):
    kind, items = sc.decode(save.read_bytes())
    slot = dict(dict(items)[b'0'][1])
    table = dict(dict(slot[b'gouyoku_result'][1]).get(difficulty.encode(), (sc.TABLE, []))[1])
    mine = table.get(role.encode())
    if mine is None:
        return None
    return {k.decode(): v[1] for k, v in mine[1]} if mine[0] in (sc.TABLE, sc.ARRAY) else mine[1]


def main():
    rpy, role, difficulty = Path(sys.argv[1]).resolve(), sys.argv[2], sys.argv[3]
    label = f'challenge-{role}-{difficulty}'
    start = time.time()
    code = subprocess.call(['python3', '-I', 'tools/run_recorder.py', label, '--play', str(rpy), '--no-record',
                            '--liquid-frame-sync', '--vspace-log', '--speed', '8', '--timeout', '14400'], cwd=REPO)
    log = REPO / 'work/oracle/runs' / label / 'recorder.log'
    finish = [l for l in log.read_text(errors='replace').splitlines() if 'finish: playback' in l] if log.is_file() else []
    save = REPO / 'work/oracle/game/replays/playback/save.dat'
    out = dict(rpy=str(rpy), exit=code, finish=finish)
    if save.is_file() and save.stat().st_mtime >= start:
        keep = rpy.with_name(rpy.stem + '-original-save.dat')
        shutil.copyfile(save, keep)
        out.update(save=str(keep), gouyoku_result=result(keep, role, difficulty))
    else:
        out['save'] = None
    print(json.dumps(out, ensure_ascii=False, indent=1))
    rpy.with_name(rpy.stem + '-original.json').write_text(json.dumps(out, ensure_ascii=False, indent=1))


if __name__ == '__main__':
    main()
