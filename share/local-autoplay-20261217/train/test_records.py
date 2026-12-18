"""No game process required to exercise the record switch and ranking."""
import json
import hashlib
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent/'v3'))
import record_metrics as m


def row(event,frame,hp,scene=1):
    return [event,'0','hard',str(hp),'10','100',str(scene),'frame',str(frame)]


class Records(unittest.TestCase):
    def test_seven_proofs_and_files_required(self):
        with TemporaryDirectory() as tmp:
            root=Path(tmp)
            states={}
            goals={}
            for r in sorted(m.ROSTER):
                p=root/r/(r+'-hard-linux.rpy')
                p.parent.mkdir()
                p.write_bytes(r.encode())
                sha=hashlib.sha256(p.read_bytes()).hexdigest()
                states[r]=dict(done=True,cleared=1,target=1,sha=sha)
                goals[r]=dict(stages=['stage1'],ending='ok')
                proof=dict(role=r,difficulty='hard',stages=1,falls=0,settled=True,
                           ending='ok',independentRuns=2,frames=100,sha256=sha)
                p.with_suffix('.json').write_text(json.dumps(proof))
            self.assertTrue(m.ready(root,states,goals))
            states[r]['done']=False
            self.assertFalse(m.ready(root,states,goals))
            states[r]['done']=True
            for key,value in [('independentRuns',1),('falls',1),('difficulty','normal'),
                              ('settled',False),('ending','other')]:
                p.with_suffix('.json').write_text(json.dumps(dict(proof,**{key:value})))
                self.assertFalse(m.ready(root,states,goals))
            p.with_suffix('.json').write_text(json.dumps(proof))
            p.write_bytes(b'corrupt')
            self.assertFalse(m.ready(root,states,goals))

    def test_recovery_does_not_cancel_damage(self):
        rows=[row('a',5,100),row('a',7,70),row('a',8,100),row('a',10,80),
              row('a_win',12,20,2),row('b',45,80),row('b',46,60),
              row('b_win',50,60),row('ending',999,0,2)]
        score=m.measure('r',['a','b'],rows)
        self.assertEqual((score['damage'],score['winFrame']),(70,50))
        self.assertEqual(m.start_stage(score,0),2)
        self.assertEqual(m.start_stage(score,1),1)
        with self.assertRaises(ValueError):
            m.measure('r',['a','b'],rows[:7])

    def test_toutetu_transition(self):
        rows=[row('a',1,50),row('a_win',2,50),row('b',3,40),
              row('c',4,30),row('c_win',5,30)]
        self.assertEqual(m.measure('toutetu',['a','b','c'],rows)['damage'],0)
        with self.assertRaises(ValueError):
            m.measure('marisa',['a','b','c'],rows)

    def test_pareto(self):
        old=dict(winFrame=100,damage=30)
        for t,d,ok in [(90,20,True),(90,30,True),(100,20,True),(90,40,False),
                       (110,20,False),(100,30,False)]:
            self.assertEqual(m.improves(dict(winFrame=t,damage=d),old),ok)
