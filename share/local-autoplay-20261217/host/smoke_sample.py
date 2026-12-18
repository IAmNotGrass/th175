"""One sampling batch through the handoff's own wide_host.Host, on the CPU.

usage (cwd = the training root, e.g. work/autoplay-models/train):
  AE_SLOTS=8 <venv>/bin/python -B -E -s ../host/smoke_sample.py ROLE [--width 8] [--turns 1]

The role's paused state (hard-records/progress.json) gives the prefix, cut and checkpoint.
The host plays the prefix to the cut, forks the batch, and each worker plays on with the
paused V2/V3 pair, as the cloud trainer would (duel mode). CUDA is replaced by a CPU actor
with the same per-slot routing and recurrent-state handling as wide_graph.Actor and
duel_net.Pair. wide_host's own checks run: checkpoint values at the cut, identical logs of
the two greedy controls, decision/transition alignment.

--learn DIR: also feed each batch to the handoff's learner (wide_memory.learn, duel mode) on
the CPU, with a copy of the role's candidate folder in DIR (a fresh experience.sqlite, as the
lost cloud databases leave it); the training root's own checkpoints are not touched.
"""
import argparse
import json
import sys
import time
from pathlib import Path

import numpy as np
import torch

sys.path[:0] = [str(Path.cwd()), str(Path.cwd() / 'v3')]

torch.cuda.current_stream = lambda: type('S', (), {'synchronize': lambda self: None})()
import wide_net  # noqa: E402
import duel_net  # noqa: E402
from wide_host import Host  # noqa: E402
from route import goals  # noqa: E402


class CPUActor:
    """wide_graph.Actor on the CPU: one recurrent state per slot, reset by keep, kept unless live."""
    def __init__(self, width, factory=wide_net.Network):
        self.net = factory().eval().requires_grad_(False)
        self.hidden = torch.zeros((2, width, self.net.gru.hidden_size))

    @torch.no_grad()
    def begin(self, net):
        self.net.load_state_dict(net.state_dict())
        self.hidden.zero_()

    @torch.no_grad()
    def infer(self, x, keep, loc):
        live = torch.zeros(self.hidden.shape[1], dtype=torch.bool)
        live[torch.as_tensor(loc)] = True
        keep = torch.as_tensor(keep).view(1, -1, 1)
        scores, nxt = self.net(torch.from_numpy(x).unsqueeze(1), self.hidden * keep)
        self.hidden.copy_(torch.where(live.view(1, -1, 1), nxt, self.hidden))
        return scores[:, 0].numpy()[loc]


class CPUPair(duel_net.Pair):
    def __init__(self, width):
        self.old = CPUActor(width)
        self.new = CPUActor(width, duel_net.Dueling)
        self.width = width


def load(role):
    folder = Path('hard-records/candidates') / role
    old = torch.load(folder / 'v2.pt', map_location='cpu', weights_only=True)
    info = torch.load(folder / 'train.pt', map_location='cpu', weights_only=True)
    teacher = wide_net.Network()
    teacher.load_state_dict(old['online'])
    model = duel_net.Dueling()
    model.load_state_dict(info['online'])
    assert wide_net.sha(model) == info['sha256'] and wide_net.sha(teacher) == old['sha256']
    primary = json.loads((folder / 'league.json').read_text())['wide']
    return dict(model=model, teacher=teacher, oldHash=info['oldHash'], primary=primary,
                updates=info['updates'], sha256=info['sha256'], records=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('role')
    ap.add_argument('--width', type=int, default=8)
    ap.add_argument('--turns', type=int, default=1)
    ap.add_argument('--out', type=Path)
    ap.add_argument('--learn', type=Path)
    args = ap.parse_args()
    torch.set_num_threads(2)
    state = json.loads(Path('hard-records/progress.json').read_text())[args.role]
    db = Path('hard-records').resolve()
    doc = load(args.role)
    if args.learn:
        import shutil
        torch.Tensor.cuda = lambda self, *a, **k: self
        torch.nn.Module.cuda = lambda self, *a, **k: self
        import wide_memory
        folder = args.learn / args.role
        if folder.exists():
            shutil.rmtree(folder)
        folder.mkdir(parents=True)
        for name in ('train.pt', 'v2.pt', 'league.json'):
            shutil.copyfile(Path('hard-records/candidates') / args.role / name, folder / name)
        identity = goals[args.role]['identity']
    t0 = time.monotonic()
    h = Host(args.role, state, db, args.width, slot='smoke', actor=CPUPair(args.width))
    report = dict(role=args.role, stage=state['stage'], cut=state['cut'], cp=state.get('cp'),
                  input=state['input'], width=args.width, primary=doc['primary'], turns=[])
    try:
        for turn in range(state['turn'] + 1, state['turn'] + 1 + args.turns):
            episodes, seconds = h.run(args.role, doc, turn)
            if not report['turns']:
                report['ready_seconds'] = round(time.monotonic() - t0 - seconds, 1)
            rows = []
            for ep, run in episodes:
                rows.append(dict(slot=run['slot'], eps=run['eps'], reference=run['reference'], clear=run['clear'],
                                 score=run['score'], damage=run['damage'], hp=run['hp'], end=run['end'],
                                 transitions=len(ep['transitions']), fall=run['fall']))
            report['turns'].append(dict(turn=turn, seconds=seconds, unique=len(episodes), episodes=rows,
                                        inference=list(h.server.stats)))
            print(f'turn {turn}: {seconds:.1f} s, {len(episodes)} unique episodes, inference {h.server.stats}', flush=True)
            for r in rows:
                print('  ', r, flush=True)
            if args.learn:
                t1 = time.monotonic()
                info = wide_memory.learn(folder, args.role, state['stage'], identity, episodes, duel=True)
                report['turns'][-1]['learn'] = dict(info, seconds=round(time.monotonic() - t1, 1))
                print('   learn', report['turns'][-1]['learn'], flush=True)
    finally:
        h.close()
    report['seconds'] = round(time.monotonic() - t0, 1)
    if args.out:
        args.out.write_text(json.dumps(report, indent=1))
    return report


if __name__ == '__main__':
    sys.exit(0 if main() else 1)
