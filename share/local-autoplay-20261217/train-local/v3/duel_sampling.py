"""Derive phase labels from retained transitions. Never rewrite recorded rewards."""
import math
import zlib
import numpy as np
from engine.rdqn_policy import DIMS

STRIDE = math.prod(DIMS[2:])


def labels(con, dtype):
    con.execute('CREATE TABLE IF NOT EXISTS phaseinfo(id INTEGER PRIMARY KEY,phase INTEGER,hp INTEGER)')
    missing = con.execute('SELECT id,burn,data FROM clips WHERE id NOT IN (SELECT id FROM phaseinfo)')
    values = []
    for key,burn,raw in missing:
        x = np.frombuffer(zlib.decompress(raw),dtype)[burn:]
        phase = int(x['s'][0]) // STRIDE % DIMS[1]
        values.append((key,phase,round(float(x['x'][0,20])*100)))
    with con:
        con.executemany('INSERT INTO phaseinfo VALUES(?,?,?)',values)
        con.execute('DELETE FROM phaseinfo WHERE id NOT IN (SELECT id FROM clips)')
    return np.array(con.execute('SELECT phase,hp FROM phaseinfo ORDER BY id').fetchall()).T


def normalize(x):
    return x / x.sum() if x.sum() else np.ones(len(x))/len(x)


def distribution(phase, hp, current, mass, recent, elite, length):
    levels = np.unique(phase[current])
    peak = int(levels[-1])
    deep = current & (phase==peak)
    low = float(length[deep & (hp<35)].sum()/length[deep].sum())
    reserve = 40 if low >= .65 else 30
    # Early bars need one extra hit of headroom per remaining bar.
    budget = np.minimum(80, reserve+10*(peak-phase).clip(min=0))
    balanced = np.zeros(len(mass))
    for level in levels:
        group = current & (phase==level)
        # A single short clip cannot occupy an entire phase quota.
        support = min(1., math.sqrt(length[group].sum()/1500))
        balanced += normalize(mass*group)*support
    safe = current & (hp>=budget)
    p = (.35*normalize(balanced) + .25*normalize(mass*recent) +
         .15*normalize(mass*(safe if safe.any() else current)) +
         .15*normalize(mass*elite) + .10*normalize(mass))
    # Cap combined recency, priority and phase boosts for thin phases.
    if (~deep).any() and len(levels)>1:
        cap = min(.45, .02 + length[deep].sum()/6000)
        if p[deep].sum()>cap:
            p[deep] *= cap/p[deep].sum()
            p[~deep] *= (1-cap)/p[~deep].sum()
    info = dict(frontier=peak, reserve=reserve, low=round(low,4),
                deepRows=int(length[deep].sum()), deepMass=round(float(p[deep].sum()),5))
    return p/p.sum(), budget*current, info


def charge(x, reward, discount, budgets):
    # Only charge a real decrease while alive. Terminal next-state features
    # repeat the current state and native defeat already has its own cost.
    import torch
    hp = x[:,:,sum(DIMS)+20]*100.
    floor = torch.as_tensor(budgets,device=x.device,dtype=x.dtype)[:,None]
    gap = (floor-hp).relu()
    loss = (gap[:,1:]-gap[:,:-1]).relu()
    return reward - .025*loss*(discount>0)
