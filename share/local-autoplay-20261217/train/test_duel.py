"""Offline tests for the V3 Hard campaign."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0,str(Path(__file__).resolve().parent/'v3'))
try:
    import torch
    import numpy as np
except ImportError:
    raise unittest.SkipTest("Requires the learner environment")

import wide_net
import duel_net
import duel_sampling as replay
import duel_routes as routes


class Dueling(unittest.TestCase):
    def test_exact_migration(self):
        torch.set_num_threads(2)
        torch.manual_seed(154)
        old=wide_net.Network()
        model=duel_net.expand(old.state_dict())
        self.assertEqual(sum(p.numel() for p in model.parameters()),1046023)
        x=torch.randn(4,64,156)
        with torch.no_grad():
            q=old(x)[0]
            a,h=model(x[:,:24])
            b,h=model(x[:,24:],h)
        torch.testing.assert_close(torch.cat((a,b),1),q,rtol=1e-5,atol=1e-5)

    def test_scarce_and_health(self):
        phase=np.array([0,0,1,2])
        hp=np.array([80,10,30,10])
        yes=np.ones(4,bool)
        p,floor,info=replay.distribution(phase,hp,yes,np.ones(4),~yes,yes,np.array([200,200,500,11]))
        self.assertAlmostEqual(p.sum(),1)
        self.assertLess(p[-1],.022)
        self.assertGreater(p[0],p[1])
        self.assertEqual(info['reserve'],40)
        self.assertEqual(floor.tolist(),[60,60,50,40])

    def test_charge_once_alive(self):
        x=torch.zeros(1,5,156)
        x[0,:,80]=torch.tensor([.6,.5,.3,.4,.1])
        r=torch.zeros(1,4)
        adjusted=replay.charge(x,r,torch.tensor([[.95,.95,.95,0.]]),[40])
        torch.testing.assert_close(adjusted,torch.tensor([[0.,-.25,0.,0.]]))
        self.assertFalse(r.any())

    def test_distinct_prefixes(self):
        a=dict(phase=1,hp=70,ehp=120,emax=120,frame=660)
        b=dict(a,phase=2,hp=10,frame=780)
        c=dict(b,frame=960,ehp=40)
        self.assertEqual(routes.select([a,b,c]),(a,b))

    def test_rotation(self):
        state=dict(lane='finish',bank={'finish':dict(input='late-0.rpy',cut=55),
                   'reserve':dict(input='reserve-0.rpy',cut=33)},stageBase='base.rpy',baseCut=11)
        def repeat(n):
            for _ in range(n):
                routes.rotate(Path('.'),state,[],dict(low=.85,deepMass=.01),None,lambda _: 'test')
            return state['cut']
        self.assertEqual(repeat(14),11)
        self.assertEqual(repeat(6),33)
        self.assertEqual(repeat(12),55)
