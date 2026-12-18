"""Load every network on CPU and cross-check the two code paths.

usage (from work/autoplay-models): .venv/bin/python -B -E -s check_models.py

1. hard-cloud: model.load(role, v2|v3) for all 14 inference weights; a 3 x 80-step random
   batch gives finite Q values of shape [3, 80, 6] and a [2, 3, width] hidden state; running
   the same 80 steps one at a time, carrying the hidden state, gives the same Q values.
2. hard-handoff: the online network of every v2.pt / train.pt loaded into model.Policy gives
   the same Q values as the trainer's own class (wide_net.Network / duel_net.Dueling).
3. Where the handoff v2.pt is the cloud v2.pt (same policy hash), both files give the same Q values.
"""
import json
import sys
from pathlib import Path

import torch

HERE = Path(__file__).resolve().parent
CLOUD = HERE / 'share/hard-cloud-20261216'
HAND = HERE / 'share/hard-handoff-20261216'
sys.path[:0] = [str(CLOUD), str(HAND), str(HAND / 'v3')]
import model  # noqa: E402  (hard-cloud)
import wide_net  # noqa: E402
import duel_net  # noqa: E402

torch.manual_seed(175)
torch.set_num_threads(4)
x = torch.randn(3, 80, 156)
manifest = json.loads((CLOUD / 'manifest.json').read_text())['roles']
rows, worst = [], 0.0


def q(net, inp, h=None):
    with torch.inference_mode():
        return net(inp, h)


for role, info in manifest.items():
    for variant in ('v2', 'v3'):
        width = {'v2': 128, 'v3': 288}[variant]
        net = model.load(role, variant)
        y, h = q(net, x)
        assert y.shape == (3, 80, 6) and h.shape == (2, 3, width), (role, variant)
        assert torch.isfinite(y).all() and torch.isfinite(h).all(), (role, variant)
        steps, hid = [], None
        for t in range(x.shape[1]):
            s, hid = q(net, x[:, t:t + 1], hid)
            steps.append(s)
        stepwise = (torch.cat(steps, 1) - y).abs().max().item()
        params = sum(p.numel() for p in net.parameters())
        assert params == info['models'][variant]['parameters']
        worst = max(worst, stepwise)
        rows.append(dict(set='cloud', role=role, variant=variant, params=params, stepwise=stepwise,
                         q_mean=round(y.mean().item(), 4)))

    folder = HAND / 'hard-records/candidates' / role
    for file, variant, cls in (('v2.pt', 'v2', wide_net.Network), ('train.pt', 'v3', duel_net.Dueling)):
        doc = torch.load(folder / file, map_location='cpu', weights_only=True)
        ours = model.Policy(variant)
        ours.load_state_dict(doc['online'], strict=True)
        theirs = cls()
        theirs.load_state_dict(doc['online'], strict=True)
        a, ha = q(ours.eval(), x)
        b, hb = q(theirs.eval(), x)
        same = max((a - b).abs().max().item(), (ha - hb).abs().max().item())
        assert wide_net.sha(theirs) == doc['sha256']
        row = dict(set='handoff', role=role, variant=variant, file=file, updates=doc['updates'],
                   model_py_vs_trainer=same)
        if variant == 'v2' and doc['sha256'] == info['models']['v2']['policyHash']:
            c, _ = q(model.load(role, 'v2'), x)
            row['same_as_cloud_v2'] = (a - c).abs().max().item()
        worst = max(worst, same, row.get('same_as_cloud_v2', 0.0))
        rows.append(row)

for r in rows:
    print(json.dumps(r))
(HERE / 'check-models.json').write_text(json.dumps(rows, indent=1))
print('networks', len(rows), 'largest difference', worst)
