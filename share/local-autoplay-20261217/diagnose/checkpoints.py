"""Checkpoint diagnostics without the game.

usage (from work/autoplay-models): .venv/bin/python -B -E -s diagnose/checkpoints.py

Per role:
- drift: how far the V3 online weights moved between the 12:41 snapshot (hard-cloud v3.pt)
  and the 21:05 pause (train.pt), relative to their size, per layer and per update;
- optimizer: AdamW step, lr, weight decay; typical step size lr*|m|/(sqrt(v)+eps) relative
  to the weights;
- target: online vs target network distance (target syncs every SYNC updates);
- league: V2/V3 paired outcomes in league.json;
- policy: on the same synthetic recurrent inputs, how often the greedy action agrees between
  V3@12:41, V3@pause and V2, and the gap between the best and second-best Q (in reward units,
  Q * SCALE). Inputs are synthetic (no experience database here): one-hot state bins drawn
  uniformly, continuous features drawn in their clipped range. Treat absolute numbers as rough.
"""
import json
import sys
from pathlib import Path

import torch

HERE = Path(__file__).resolve().parents[1]
CLOUD = HERE / 'share/hard-cloud-20261216'
HAND = HERE / 'share/hard-handoff-20261216'
sys.path[:0] = [str(CLOUD), str(HAND), str(HAND / 'v3')]
import model  # noqa: E402
from engine.rdqn import SCALE, SYNC  # noqa: E402
from engine.rdqn_policy import DIMS  # noqa: E402

torch.manual_seed(1751)
torch.set_num_threads(8)
manifest = json.loads((CLOUD / 'manifest.json').read_text())['roles']


def inputs(batch=256, steps=48):
    x = torch.zeros(batch, steps, 156)
    off = 0
    for d in DIMS:
        idx = torch.randint(0, d, (batch, steps))
        x[..., off:off + d].scatter_(-1, idx.unsqueeze(-1), 1.)
        off += d
    extra = torch.empty(batch, steps, 96)
    extra[..., :40].uniform_(-1, 1)
    extra[..., 20:22].uniform_(0, 1)                                 # own / enemy health fractions
    extra[..., 40:52] = (torch.rand(batch, steps, 12) < .15).float()  # enemy motion flags
    extra[..., 52:60] = torch.rand(batch, steps, 8) * (torch.rand(batch, steps, 8) < .3)
    n = torch.randint(0, 7, (batch, steps, 1))                       # 0..6 nearby hazards
    hz = torch.empty(batch, steps, 36).uniform_(-1, 1)
    keep = (torch.arange(36).view(1, 1, 36) // 6) < n
    extra[..., 60:96] = hz * keep
    x[..., 60:] = extra
    return x


def policy(variant, state):
    net = model.Policy(variant)
    net.load_state_dict(state, strict=True)
    return net.eval()


def rel(a, b):
    return ((a - b).norm() / b.norm().clamp_min(1e-12)).item()


X = inputs()
legal = torch.ones(6, dtype=torch.bool)
out = {}
for role in manifest:
    folder = HAND / 'hard-records/candidates' / role
    train = torch.load(folder / 'train.pt', map_location='cpu', weights_only=True)
    v2doc = torch.load(folder / 'v2.pt', map_location='cpu', weights_only=True)
    cloud3 = torch.load(CLOUD / 'models' / role / 'v3.pt', map_location='cpu', weights_only=True)
    online, target = train['online'], train['target']
    u0 = manifest[role]['models']['v3']['updates']
    u1 = train['updates']

    drift = {k: rel(online[k], cloud3[k]) for k in online}
    total_drift = rel(torch.cat([online[k].flatten() for k in online]),
                      torch.cat([cloud3[k].flatten() for k in online]))
    tgt = rel(torch.cat([online[k].flatten() for k in online]),
              torch.cat([target[k].flatten() for k in online]))

    opt = train['optimizer']
    group = opt['param_groups'][0]
    names = list(online)
    steps, ratios = set(), []
    for i, name in zip(group['params'], names):
        st = opt['state'][i]
        steps.add(int(st['step']))
        upd = group['lr'] * st['exp_avg'].abs() / (st['exp_avg_sq'].sqrt() + group['eps'])
        ratios.append((upd.norm() / online[name].norm().clamp_min(1e-12)).item())

    nets = {'v3_cloud': policy('v3', cloud3), 'v3_pause': policy('v3', online),
            'v3_target': policy('v3', target), 'v2': policy('v2', v2doc['online'])}
    q = {}
    with torch.inference_mode():
        for k, n in nets.items():
            q[k] = n(X)[0]
    greedy = {k: v.argmax(-1) for k, v in q.items()}
    top2 = q['v3_pause'].topk(2, -1).values
    gap = (top2[..., 0] - top2[..., 1]) * SCALE
    spread = (q['v3_pause'].max(-1).values - q['v3_pause'].min(-1).values) * SCALE
    v3 = model.Policy('v3')
    v3.load_state_dict(online)
    with torch.inference_mode():
        h = v3.project(X).relu()
        dead = (h.amax((0, 1)) == 0).float().mean().item()
        seq, _ = v3.gru(h)
        sat = (seq.abs() > .99).float().mean().item()
    league = json.loads((folder / 'league.json').read_text())
    pairs = league['pairs']

    out[role] = dict(
        updates=[u0, u1], updates_since_snapshot=u1 - u0,
        drift_total=round(total_drift, 4), drift_per_10k_updates=round(total_drift / max(1, u1 - u0) * 1e4, 4),
        drift_layers={k: round(v, 4) for k, v in drift.items()},
        adam=dict(step=sorted(steps), lr=group['lr'], weight_decay=group['weight_decay'],
                  step_to_weight_median=float(torch.tensor(ratios).median())),
        online_vs_target=round(tgt, 5),
        agree=dict(pause_vs_cloud=(greedy['v3_pause'] == greedy['v3_cloud']).float().mean().item(),
                   pause_vs_target=(greedy['v3_pause'] == greedy['v3_target']).float().mean().item(),
                   pause_vs_v2=(greedy['v3_pause'] == greedy['v2']).float().mean().item(),
                   cloud_vs_v2=(greedy['v3_cloud'] == greedy['v2']).float().mean().item()),
        action_share={k: torch.bincount(v.flatten(), minlength=6).div(v.numel()).tolist() for k, v in greedy.items()},
        gap_reward_units=dict(p10=gap.quantile(.1).item(), median=gap.median().item(), p90=gap.quantile(.9).item(),
                              below_1=(gap < 1).float().mean().item()),
        spread_reward_units_median=spread.median().item(),
        q_mean_reward_units=(q['v3_pause'].mean() * SCALE).item(),
        dead_projection_units=dead, gru_saturated=sat,
        league=dict(primary_v3=league['wide'], pairs=len(pairs), score_margin=sum(a for a, b in pairs),
                    clear_margin=sum(b for a, b in pairs), ties=sum(1 for a, b in pairs if a == 0)),
    )

(HERE / 'diagnose/checkpoints.json').write_text(json.dumps(out, indent=1))
for role, r in out.items():
    print(f"{role:12s} upd {r['updates'][0]:>6}->{r['updates'][1]:>6} drift {r['drift_total']:.3f} "
          f"(/10k {r['drift_per_10k_updates']:.3f}) tgt {r['online_vs_target']:.4f} "
          f"adam lr {r['adam']['lr']:.0e} step/w {r['adam']['step_to_weight_median']:.1e} | "
          f"agree p~c {r['agree']['pause_vs_cloud']:.2f} p~t {r['agree']['pause_vs_target']:.2f} "
          f"p~v2 {r['agree']['pause_vs_v2']:.2f} | gap med {r['gap_reward_units']['median']:.2f} "
          f"<1 {r['gap_reward_units']['below_1']:.2f} spread {r['spread_reward_units_median']:.1f} "
          f"Q {r['q_mean_reward_units']:.0f} | dead {r['dead_projection_units']:.2f} sat {r['gru_saturated']:.2f} | "
          f"league v3={r['league']['primary_v3']} m={r['league']['score_margin']} c={r['league']['clear_margin']} "
          f"ties={r['league']['ties']}/{r['league']['pairs']}")
