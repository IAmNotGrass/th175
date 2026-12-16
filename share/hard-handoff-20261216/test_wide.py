"""Fast CPU checks for the cloud model and sequence replay store."""
import unittest
import sys
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest.mock import patch

sys.path.insert(0,str(Path(__file__).resolve().parent/'v3'))
try:
    import torch
    import numpy as np
except ImportError:
    raise unittest.SkipTest('Needs the training environment')
# The deployed engine package contains these same two modules.
import wide_net as net
import wide_memory as memory

class Upgrade(unittest.TestCase):
    def test_gru_preserves_logits_and_batched_hidden_state(self):
        torch.set_num_threads(2)
        torch.manual_seed(500)
        small=net.old.Network()
        large=net.widen(small.state_dict())
        x=torch.randn(4,80,net.BASE+net.EXTRA)
        y,h=large(x)
        self.assertEqual(sum(p.numel() for p in large.parameters()),219014)
        torch.testing.assert_close(small(x[:,:,:net.BASE]),y,rtol=1e-5,atol=2e-6)
        _,a=large(x[:,:16])
        tail,b=large(x[:,16:],a)
        torch.testing.assert_close(tail,y[:,16:])
        torch.testing.assert_close(h,b)

    def test_three_step_off_policy(self):
        # Zero-valued greedy action 0, terminal cost at t=2.
        values=torch.tensor([[[0.,-1.,0.,0.,0.,0.]]*4])
        masks=torch.full((1,4),3)
        rewards=torch.tensor([[0.,0.,-10.,900.]])
        discounts=torch.tensor([[.5,.5,0.,0.]])
        actions=torch.tensor([[1,0,0,0]])
        valid=torch.tensor([[1,1,1,0]])
        def result():
            return memory.trace_targets(values,values,masks,rewards,discounts,actions,valid)
        torch.testing.assert_close(result()[0,:3],torch.tensor([-.9,-3.,-10.]))
        actions[0,1]=1
        self.assertEqual(result()[0,0].item(),0.)
        masks[0,0]=2
        self.assertAlmostEqual(result()[0,0].item(),-1.1,places=5)
        valid[0,1]=0
        self.assertAlmostEqual(result()[0,0].item(),-.5)

    def test_encoding(self):
        size=int(np.prod(net.DIMS[1:]))
        s=torch.tensor([[size,2*size+321,9*size-1]])
        torch.testing.assert_close(torch.from_numpy(net.encode(s.numpy())),net.old.encode(s))

    def test_boundaries(self):
        rows=[dict(s=i,next=i+1,frame=i+1,terminal=i in (95,99),duration=1,
            nextMask=5,mask=5,r=2,a=0,x=np.zeros(96),nx=np.ones(96))for i in range(100)]
        windows=list(memory.windows(rows))
        self.assertEqual([(len(x),burn)for x,burn in windows],[(64,0),(48,16),(4,0)])
        self.assertEqual(windows[1][0]['d'][-1],0)
        self.assertEqual(sum(len(x)-burn for x,burn in windows),100)
        rows[97]['frame']+=3
        self.assertEqual(len(list(memory.segments(rows))),4)

    def test_decoded_clips_bound_and_identity(self):
        import sqlite3
        import zlib
        from contextlib import closing
        with closing(sqlite3.connect(':memory:')) as con:
            con.execute('CREATE TABLE clips(id INTEGER, sig TEXT, data BLOB, burn INTEGER)')
            for i in range(3):
                raw=np.zeros(1,dtype=memory.DT)
                raw['s']=i
                con.execute('INSERT INTO clips VALUES(?,?,?,?)',
                            (i,str(i),zlib.compress(raw.tobytes()),0))
            cache=memory.Clips(2*memory.DT.itemsize)
            get=lambda i,role='a':cache.get(con,role,i,str(i))[0]
            a=get(0)
            self.assertFalse(a.flags.writeable)
            self.assertIs(a,get(0))
            self.assertIsNot(a,get(0,'b'))
            get(1)
            self.assertIsNot(a,get(0))
            self.assertEqual(cache.used,2*memory.DT.itemsize)

    def test_replay_limits_and_role_isolation(self):
        with TemporaryDirectory() as d:
            path=Path(d)/'exp.sqlite'
            con=memory.open_db(path,'r','test')
            for i in range(10):
                con.execute('INSERT INTO clips(sig,n,elite,quality) VALUES(?,?,?,?)',
                            (str(i),2,i%2,i))
            with patch.multiple(memory,LIMIT=10,ELITE=4):
                memory.trim(con)
            self.assertEqual(con.execute('SELECT sum(n),sum(n*elite) FROM clips').fetchone(),(10,4))
            self.assertEqual(con.execute('SELECT min(quality) FROM clips WHERE elite=1').fetchone()[0],7)
            con.commit()
            con.close()
            with self.assertRaises(ValueError):memory.open_db(path,'other','test')
