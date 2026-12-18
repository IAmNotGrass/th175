"""On the rental, cwd = train: the trainer's CUDA Graph actor (wide_graph.Actor) against a plain
CPU forward pass, for every role's V2 and V3 weights, on the same random packets."""
import json, sys
from pathlib import Path
sys.path[:0] = [str(Path.cwd()), str(Path.cwd() / 'v3')]
import torch
import wide_net, duel_net, wide_graph

torch.manual_seed(0)
W, STEPS = 8, 40
worst = 0.
agree = total = 0
for role in sorted(json.loads(Path('goals.json').read_text())):
    folder = Path('hard-records/candidates') / role
    for fname, factory in (('v2.pt', wide_net.Network), ('train.pt', duel_net.Dueling)):
        doc = torch.load(folder / fname, map_location='cpu', weights_only=True)
        net = factory(); net.load_state_dict(doc['online']); net.eval().requires_grad_(False)
        assert wide_net.sha(net) == doc['sha256']
        gpu = wide_graph.Actor(W, factory)
        gpu.begin(net)
        hidden = torch.zeros((2, W, net.gru.hidden_size))
        n = wide_net.BASE + wide_net.EXTRA
        for step in range(STEPS):
            x = torch.rand((W, n)).numpy()
            keep = (torch.rand(W) > .1).float().numpy() if step else torch.zeros(W).numpy()
            loc = sorted(torch.randperm(W)[:torch.randint(1, W + 1, ()).item()].tolist())
            out = gpu.infer(x, keep, loc).copy()
            with torch.no_grad():
                live = torch.zeros(W, dtype=torch.bool); live[loc] = True
                scores, nxt = net(torch.from_numpy(x).unsqueeze(1), hidden * torch.from_numpy(keep).view(1, -1, 1))
                hidden = torch.where(live.view(1, -1, 1), nxt, hidden)
                ref = scores[:, 0].numpy()[loc]
            worst = max(worst, float(abs(out - ref).max()))
            agree += int((out.argmax(1) == ref.argmax(1)).sum()); total += len(loc)
        print(role, fname, 'max|diff| so far', round(worst, 5), flush=True)
print('cuda-check worst', worst, 'argmax agree', agree, '/', total)
