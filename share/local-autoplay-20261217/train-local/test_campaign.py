"""Offline checks for the cloud route validator, no GPU or game needed."""
import sys, unittest
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace

sys.path[:0]=[str(Path(__file__).resolve().parent),str(Path(__file__).resolve().parents[2])]
import rectrace

# Avoid requiring deployed goals.json when testing the pure route functions.
source=Path(__file__).with_name('route.py')
route=SimpleNamespace(__file__=str(source))
exec(compile(source.read_text(encoding='utf8').replace("goals=read(home/'goals.json')","goals={}"),
             str(source),'exec'),vars(route))
class Story(unittest.TestCase):
    def setUp(self):
        t=TemporaryDirectory()
        self.addCleanup(t.cleanup)
        self.start=Path(t.name)/'origin.rpy'
        self.end=Path(t.name)/'test.rpy'
        route.goals['reimu']=dict(stages=['reimu_stage1','reimu_stage2'],game=[],ending='ending/reimu')
        self.start.write_bytes(rectrace.encode_replay(
            dict(recorder=5,pins=255,frames=300,flags=52),[],[],[(3,90,30),(12,91,10)],[],{},[123],vbnd=[]))
        self.events=[['-','0','','-1','-1','0','-1','frame','1'],
                     ['reimu_stage1','0','hard','100','200','200','1','frame','5'],
                     ['reimu_stage1_win','0','hard','40','0','200','2','frame','9']]
    def test_cut_discards_future_input_and_old_checks(self):
        route.compose(self.start,10,'PAD 10 88\nPAD 15 88 90\nPAD 20 90\nPAD 21',19,self.end)
        body=rectrace.read_replay(self.end)
        self.assertEqual(body['keys'],[(3,90,7),(10,88,10),(15,90,5)])
        self.assertEqual(body['sync'],[])
        self.assertEqual(body['info']['frames'],19)
    def test_partial_success_is_not_a_full_clear(self):
        result=route.check('reimu',1,self.start,self.events)
        self.assertFalse(result['windowsVerified'])
        self.assertNotIn('settled',result)
        with self.assertRaises(ValueError):
            route.check('reimu',2,self.start,self.events)
    def test_no_bypass(self):
        for index,value in [(1,'1'),(2,'normal'),(3,'0')]:
            with self.subTest(index=index):
                rows=[r.copy() for r in self.events]
                rows[1][index]=value
                with self.assertRaises(ValueError):route.check('reimu',1,self.start,rows)
    def test_no_ending_no_completion(self):
        extra=[['reimu_stage2','0','hard','40','100','100','1','frame','11'],
               ['reimu_stage2_win','0','hard','30','0','100','2','frame','13']]
        with self.assertRaisesRegex(ValueError,'ending'):route.check('reimu',2,self.start,self.events+extra)

    def test_event_path_and_save_key_are_distinct(self):
        import save_codec as c
        def profile(count, key=b'reimu'):
            values=[(b'ending_count',key,count),(b'character_clear_count',b'reimu',count),
                    (b'score_hard',b'reimu',200),(b'time_hard',b'reimu',124)]
            slot=[(name,(c.TABLE,[(role,(c.INTEGER,value))])) for name,role,value in values]
            return c.encode((c.TABLE,[(b'0',(c.TABLE,slot))]))
        self.start.write_bytes(rectrace.encode_replay(
            dict(recorder=5,pins=255,frames=300,flags=52),[],
            [dict(name='save.dat',data=profile(1))],[],[],{},[],vbnd=[]))
        rows=self.events+[[e,'0','hard','10','0','200','2','frame',str(f)] for e,f in
                        [('reimu_stage2',10),('reimu_stage2_win',12),('ending/reimu',13)]]
        self.assertTrue(route.check('reimu',2,self.start,rows,profile(2))['settled'])
        for invalid in (profile(1),profile(2,b'ending/reimu')):
            with self.assertRaisesRegex(ValueError,'ending_count'):
                route.check('reimu',2,self.start,rows,invalid)
