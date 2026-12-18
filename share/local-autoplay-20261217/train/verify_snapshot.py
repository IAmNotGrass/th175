"""Offline checks for the paused snapshot. No game, GPU or network required."""
import argparse
import hashlib
import json
from pathlib import Path
import sys
import zipfile

import torch

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT / 'v3'))
import duel_net
import record_metrics
import rectrace
import wide_net


def read(path):
    return json.loads(path.read_bytes())


def digest(data):
    return hashlib.sha256(data).hexdigest()


def check(condition, label):
    if not condition:
        raise ValueError(label)


def verify_checkpoint(path, role, identity, net, schema):
    doc = torch.load(path, weights_only=True, map_location='cpu')
    check((doc['role'], doc['identity'], doc['schema']) == (role, identity, schema), path)
    for key in ('target', 'online'):
        net.load_state_dict(doc[key], strict=True)
        with torch.inference_mode():
            y, hidden = net(torch.zeros(1, 3, 156))
            more, _ = net(torch.zeros(1, 1, 156), hidden)
        check(y.shape == (1, 3, 6) and torch.isfinite(y).all() and torch.isfinite(more).all(), path)
    check(wide_net.sha(net) == doc['sha256'], path)
    opt = torch.optim.AdamW(net.parameters())
    opt.load_state_dict(doc['optimizer'])
    check(len(opt.state) > 0, path)
    return doc


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--memory', type=Path, help='Also verify a private database ZIP without extracting it')
    parser.add_argument('--hosts', action='store_true', help='Check exact original sampler, wide and mounts files')
    args = parser.parse_args()
    torch.set_num_threads(1)
    meta = read(ROOT / 'snapshot.json')
    db = ROOT / 'hard-records'
    first = ROOT / 'duel-story'
    states = read(db / 'progress.json')
    goals = read(ROOT / 'goals.json')
    check(set(states) == set(goals) == set(meta['roles']), 'incomplete roster')
    check(record_metrics.ready(first, read(first / 'progress.json'), goals), 'first-clear gate')
    check((db / 'pause').exists(), 'not a paused snapshot')
    for role, state in states.items():
        folder = db / role
        model = db / 'candidates' / role
        goal = goals[role]
        item = meta['roles'][role]
        old = verify_checkpoint(model / 'v2.pt', role, goal['identity'], wide_net.Network(), wide_net.SCHEMA)
        new = verify_checkpoint(model / 'train.pt', role, goal['identity'], duel_net.Dueling(), duel_net.VERSION)
        check(new['oldHash'] == old['sha256'], role + ' reference')
        check(new['updates'] == state['updates'] == item['updates'], role + ' optimizer step')
        check(read(model / 'league.json')['wide'] == (state['primary'] == 'duel'), role + ' sampling')
        check(not state.get('pending') and (folder / state['stageBase']).is_file(), role + ' stage')
        for node in [state, *state.get('bank', {}).values()]:
            check(digest((folder / node['input']).read_bytes()) == node['sha'], role + ' prefix')
        record = state['record']
        replay = folder / record['file']
        check(replay == ROOT / item['replay'], role + ' path')
        check(read(replay.with_suffix('.json')) == {k:v for k,v in record.items() if k != 'file'}, role + ' proof')
        check(digest(replay.read_bytes()) == record['sha256'], role + ' replay')
        check(rectrace.read_replay(replay)['info']['frames'] == record['frames'], role + ' length')
        check(record['settled'] and record['falls'] == 0 and record['independentRuns'] == 2
              and record['ending'] == goal['ending'] and record['difficulty'] == 'hard'
              and record['stages'] == len(goal['stages']), role + ' outcome')
        for stage in range(1, record['stages'] + 1):
            src = (ROOT / 'campaign' / f'{role}-{stage}.nut').read_text(encoding='utf-8')
            check('rd_step(s);' in src, role + ' recurrent template')
        print(role, state['primary'], new['updates'], replay.name, record['winFrame'], record['damage'])
    if args.memory:
        with zipfile.ZipFile(args.memory) as z:
            for role, item in meta['roles'].items():
                name = f'hard-records/candidates/{role}/experience.sqlite'
                check(digest(z.read(name)) == item['experienceSha256'], name)
        print('Seven experience databases verified')
    if args.hosts:
        for name, expected in meta['hosts'].items():
            check(digest((ROOT / name).read_bytes()) == expected, name)
    print('Snapshot OK. Stored evidence checked. No new gameplay performed.')


if __name__ == '__main__':
    main()
