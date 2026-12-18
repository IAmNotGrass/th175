"""Hard Flandre blood spell scoring and adapter scope."""
from pathlib import Path
import sys
import unittest
sys.path.insert(0,str(Path(__file__).resolve().parent/'v3'))
import blood_policy
import late_practice


class BloodSpell(unittest.TestCase):
    def test_gated(self):
        root=Path(__file__).parent
        hard='local AE_DIFFICULTY="hard";'
        for role,stage,text in [('flandre',6,'local AE_DIFFICULTY="normal";'),
                                ('marisa',6,hard),('flandre',5,hard)]:
            self.assertEqual(late_practice.adapt(text,role,stage,root),text)
        with self.assertRaises(ValueError):
            late_practice.adapt(hard,'flandre',6,root)

    def test_adapter_matches_runtime(self):
        root=Path(__file__).parent
        raw=(root/'campaign/flandre-6.nut').read_text(encoding='utf8')
        src=raw
        policy=late_practice.adapt(src,'flandre',6,root)
        self.assertIn('blood_final(p,e)',policy)
        self.assertIn('local pot=potential(p,e)',policy)
        self.assertIn('keys=blood_keys(n,p,e,expert)',policy)
        self.assertIn('else if(active)keys=option_keys(n,p,e,expert)',policy)

    def test_partial_charge_cannot_beat_success(self):
        def score(water,hp=594,event='flandre_stage6_hard_b'):
            m=f'stage7 sample AE2_METRIC 6 4 {hp} 594 10 0 {water} 1000 0 0 1 {event} 0'
            return blood_policy.blood_score([m.split()],(4,.03))[1]
        self.assertLess(score(0),score(500))
        self.assertLess(score(500),score(1000))
        self.assertLess(score(1000),score(0,495))
        self.assertEqual(score(1000,event='flandre_stage6_hard'),.03)
