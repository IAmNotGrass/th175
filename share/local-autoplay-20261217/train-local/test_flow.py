"""Record flow of 2026-12-17: depth-first attempts, pace gate, viable checkpoints, league rule."""
import json
import os
import sys
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory

sys.path[:0] = [str(Path(__file__).resolve().parent), str(Path(__file__).resolve().parent / 'v3')]
import record_metrics as m  # noqa: E402

# Three chapters: wins at 1000/2000/3000, damage 50/60/70 (total 180).
RECORD = dict(winFrame=3000, damage=180, file='record-a.rpy', sha256='x',
              chapters=[dict(start=10, win=1000, damage=50), dict(start=1100, win=2000, damage=60),
                        dict(start=2100, win=3000, damage=70)])


class Pace(unittest.TestCase):
    def test_last_stage_must_improve(self):
        self.assertTrue(m.on_pace(RECORD, 3, 2990, 180, 600, 10))
        self.assertTrue(m.on_pace(RECORD, 3, 3000, 170, 600, 10))
        self.assertFalse(m.on_pace(RECORD, 3, 3000, 180, 600, 10))
        self.assertFalse(m.on_pace(RECORD, 3, 2900, 190, 600, 10))

    def test_earlier_stage_slack_per_stage_left(self):
        # Stage 2 has one stage left: 600 frames and 10 damage of slack.
        self.assertTrue(m.on_pace(RECORD, 2, 2600, 120, 600, 10))
        self.assertFalse(m.on_pace(RECORD, 2, 2601, 100, 600, 10))
        self.assertFalse(m.on_pace(RECORD, 2, 1900, 121, 600, 10))
        # Stage 1 has two left.
        self.assertTrue(m.on_pace(RECORD, 1, 2200, 70, 600, 10))

    def test_totals_and_viable(self):
        self.assertEqual(m.totals(RECORD, 3, []), 110)
        self.assertEqual(m.totals(RECORD, 2, [[2, 1900, 40]]), 90)
        # Last stage: a start must still be before the record's win and within its damage.
        self.assertTrue(m.viable(RECORD, 3, 2500, 180, 600, 10))
        self.assertFalse(m.viable(RECORD, 3, 2500, 181, 600, 10))
        self.assertFalse(m.viable(RECORD, 3, 3000, 100, 600, 10))

    def test_start_from(self):
        self.assertEqual([m.start_from(RECORD, d) for d in (0, 1, 2, 3, 9)], [3, 3, 2, 1, 1])


class Scheduler(unittest.TestCase):
    def setUp(self):
        os.environ.pop('AE_DEPTH_PATIENCE', None)
        import hard_records
        self.h = hard_records

    def state(self):
        return dict(record=json.loads(json.dumps(RECORD)), attempt=0, improvements=0, target=3)

    def test_depth_climbs_wraps_and_resets(self):
        h, s = self.h, self.state()
        h.restart('r', s)
        self.assertEqual((s['stage'], s['cut'], s['attemptFrom'], s['depth']), (3, 2100, 3, 1))
        stages = []
        for _ in range(3 * h.PATIENCE):
            h.settle('r', s, False)
            h.restart('r', s)
            stages.append(s['stage'])
        self.assertEqual(stages[h.PATIENCE - 1], 2)
        self.assertEqual(stages[2 * h.PATIENCE - 1], 1)
        self.assertEqual(stages[3 * h.PATIENCE - 1], 3)   # wraps to the last stage
        h.settle('r', s, False)
        h.restart('r', s)
        h.settle('r', s, True)
        h.restart('r', s)
        self.assertEqual((s['depth'], s['stale'], s['stage']), (1, 0, 3))
        self.assertEqual(s['depths']['1'][1], 1)

    def test_paced_uses_attempt_stages_and_checkpoint_damage(self):
        h, s = self.h, self.state()
        s.update(depth=2)
        h.restart('r', s)
        self.assertEqual(s['stage'], 2)
        run = dict(finish=1900, damage=40)
        self.assertTrue(h.paced('r', s, run))           # 50 + 40 <= 110 + 10
        s['cp'] = dict(stage=2, hp=60, frame=1500)      # 40 taken before the checkpoint
        self.assertEqual(h.stage_damage(s, run), 80)
        self.assertFalse(h.paced('r', s, run))          # 50 + 80 > 120
        s['cp'] = None
        h.advanced(s, 2, dict(win=1900, damage=40))
        s['stage'] = 3
        self.assertTrue(h.paced('r', s, dict(finish=2950, damage=90)))    # 180, faster
        self.assertFalse(h.paced('r', s, dict(finish=2950, damage=91)))
        self.assertTrue(h.viable(s, dict(stage=3, hp=20, frame=2500)))    # 90 + 80 <= 180
        self.assertFalse(h.viable(s, dict(stage=3, hp=5, frame=2500)))
        self.assertFalse(h.viable(s, dict(stage=2, hp=90, frame=2500)))


class Routes(unittest.TestCase):
    def test_non_viable_bank_is_dropped(self):
        import duel_routes as routes
        state = dict(lane='finish', stageBase='base.rpy', baseCut=11,
                     bank={'finish': dict(input='late-0.rpy', cut=55, cp=dict(hp=5)),
                           'reserve': dict(input='reserve-0.rpy', cut=33, cp=dict(hp=60))})
        moved = routes.rotate(Path('.'), state, [], dict(low=.85, deepMass=.01), None, lambda _: 'test',
                              viable=lambda cp: cp['hp'] > 10)
        self.assertTrue(moved)
        self.assertEqual((state['lane'], state['cut'], sorted(state['bank'])), ('base', 11, ['reserve']))


class League(unittest.TestCase):
    def test_single_clear_no_longer_decides(self):
        import league
        with TemporaryDirectory() as tmp:
            folder = Path(tmp)
            def pairs(score, clear, n=32):
                (folder / 'league.json').write_text(json.dumps(dict(wide=False, pairs=[[score, 0]] * n)))
                state = json.loads((folder / 'league.json').read_text())
                state['pairs'][0] = [score, clear]
                (folder / 'league.json').write_text(json.dumps(state))
                return league.update('r', folder, [])
            self.assertTrue(pairs(1, -1))      # margin 32, one clear fewer: V3 still leads
            self.assertFalse(pairs(0, 1))      # one clear more alone: no switch
            (folder / 'league.json').write_text(json.dumps(dict(wide=True, pairs=[[0, -1]] * 2 + [[0, 0]] * 30)))
            self.assertFalse(league.update('r', folder, []))


if __name__ == '__main__':
    unittest.main()
