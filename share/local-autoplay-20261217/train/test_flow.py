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

    def test_earlier_stage_allowance_of_later_stages(self):
        # Stage 2: the last stage may make up 600 frames and 10 damage.
        self.assertTrue(m.on_pace(RECORD, 2, 2600, 120, 600, 10))
        self.assertFalse(m.on_pace(RECORD, 2, 2601, 100, 600, 10))
        self.assertFalse(m.on_pace(RECORD, 2, 1900, 121, 600, 10))
        self.assertTrue(m.on_pace(RECORD, 1, 2200, 70, 1200, 20))
        # A later stage known to lose time: an earlier one must be ahead.
        self.assertFalse(m.on_pace(RECORD, 2, 2000, 110, -100, 0))
        self.assertTrue(m.on_pace(RECORD, 2, 1900, 110, -100, 0))

    def test_totals_and_viable(self):
        self.assertEqual(m.totals(RECORD, 3, []), 110)
        self.assertEqual(m.totals(RECORD, 2, [[2, 1900, 40]]), 90)
        # Last stage: a start must still be before the record's win and within its damage.
        self.assertTrue(m.viable(RECORD, 3, 2500, 180, 0, 0))
        self.assertFalse(m.viable(RECORD, 3, 2500, 181, 0, 0))
        self.assertFalse(m.viable(RECORD, 3, 3000, 100, 0, 0))

    def test_excess_and_allowance(self):
        self.assertEqual(m.excess(RECORD, 3, 2950, 60), (-50, -10))
        # Stage 2 was cleared 100 frames early in this attempt: stage 3 lost 50.
        self.assertEqual(m.excess(RECORD, 3, 2950, 60, prev_win=1900), (50, -10))
        stats = {'3': [500, -20]}
        self.assertEqual(m.after(RECORD, stats, 2, 600, 10), (-500, 20))
        self.assertEqual(m.after(RECORD, stats, 1, 600, 10), (100, 30))
        self.assertEqual(m.after(RECORD, stats, 3, 600, 10), (0, 0))

    def test_promising(self):
        stats = {'3': [500, -20]}
        self.assertFalse(m.promising(RECORD, stats, True, 1, 600, 10))    # last stage loses time
        self.assertTrue(m.promising(RECORD, stats, True, 2, 600, 10))     # stage 2 untried
        self.assertFalse(m.promising(RECORD, {}, False, 3, 600, 10))      # last never cleared
        self.assertFalse(m.promising(RECORD, {'2': [-100, 0], '3': [100, 0]}, True, 2, 600, 10))
        self.assertTrue(m.promising(RECORD, {'2': [-101, 0], '3': [100, 0]}, True, 2, 600, 10))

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
        s['stages'] = {'3': [10, 1, 0, 0]}     # the last stage has been cleared: all depths open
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


    def test_last_stage_never_cleared_stays_at_depth_one(self):
        h, s = self.h, self.state()
        s.update(depth=3, stages={'3': [192, 0, 0, 3], '2': [64, 0, 0, 1]})
        h.restart('r', s)
        h.settle('r', s, False)
        self.assertEqual((s['depth'], s['stale']), (1, 0))
        for _ in range(3 * h.PATIENCE):
            h.settle('r', s, False)
            self.assertEqual(s['depth'], 1)

    def test_observe_keeps_best_and_moves_depth(self):
        h, s = self.h, self.state()
        h.restart('r', s)                      # depth 1: stage 3 from the record's start
        self.assertEqual(h.observe('r', s, dict(finish=3500, damage=50)), (500, -20))
        self.assertEqual(h.observe('r', s, dict(finish=3600, damage=80)), (600, 10))
        self.assertEqual(s['excess'], {'3': [500, -20]})
        # Depth 1 cannot win (500 frames behind at best); stage 2 untried: depth 2.
        h.settle('r', s, False)
        self.assertEqual(s['depth'], 2)
        h.restart('r', s)
        # Stage 2 must now be at least 500 frames ahead of the record.
        self.assertEqual(h.later(s), (-500, 20))
        self.assertFalse(h.paced('r', s, dict(finish=1600, damage=40)))
        self.assertTrue(h.paced('r', s, dict(finish=1499, damage=40)))
        self.assertTrue(h.viable(s, dict(stage=2, hp=80, frame=1400)))
        self.assertFalse(h.viable(s, dict(stage=2, hp=80, frame=1500)))
        # Its clear in this attempt is measured from the record's stage-2 start.
        self.assertEqual(h.observe('r', s, dict(finish=1499, damage=40)), (-501, -20))
        h.advanced(s, 2, dict(win=1499, damage=40))
        s['stage'] = 3
        self.assertEqual(h.observe('r', s, dict(finish=2950, damage=60)), (451, -10))
        self.assertEqual(s['excess'], {'2': [-501, -20], '3': [451, -20]})


def start(frame, phase, hp=10):
    return dict(stage=3, phase=phase, ehp=100, emax=200, hp=hp, water=0, energy=0, continues=0, frame=frame)


class Cache:
    def __init__(self, found):
        self.found, self.asked = found, []

    def get(self, role, record):
        self.asked.append(record['sha256'])
        return self.found.get(record['sha256'])


class RecordLane(unittest.TestCase):
    """Starts on the record's own route through its last stage (record_starts, 08:xx)."""
    def setUp(self):
        os.environ.pop('AE_LANE_PATIENCE', None)
        import hard_records
        self.h = hard_records
        self.starts = [start(2400, 1, 60), start(2600, 2, 30), start(2800, 3, 10)]
        hard_records.starts = Cache({'x': self.starts})

    def tearDown(self):
        self.h.starts = None

    def state(self):
        s = dict(record=json.loads(json.dumps(RECORD)), attempt=0, improvements=0, target=3)
        self.h.restart('r', s)
        return s

    def test_starts_pick_phase_points(self):
        import record_starts
        rows = [dict(frame=f, stage=3, phase=ph, ehp=50, emax=200, hp=40, water=0, energy=0, continues=0,
                     enable=1, scene=1) for f, ph in [(2160, 0), (2400, 0), (2460, 1), (2520, 1), (2580, 1),
                                                       (2640, 2)] + [(2700 + 60 * k, 3) for k in range(25)]]
        rows[1]['enable'] = 0                                  # not actionable
        rows[3]['continues'] = 1
        rows.append(dict(rows[-1], frame=6000))                # after the win
        picked = record_starts.starts(rows, 3, 2100, 4500)
        self.assertEqual([(c['frame'], c['phase']) for c in picked],
                         [(2460, 1), (2640, 2), (2700, 3), (3180, 3), (3660, 3)])
        self.assertEqual(sorted(picked[0]), sorted(record_starts.FIELDS))

    def test_probe_uses_the_campaign_counters(self):
        import record_starts
        src = (Path(__file__).resolve().parent / 'campaign/flandre-6.nut').read_text()
        nut = record_starts.probe(src, 'flandre', 72385)
        for part in ('local function phase_update(', 'local function chapter(', 'if(n<72385)return null;',
                     'local AE_ROLE="flandre";', '"@STAGE7 TRACE "'):
            self.assertIn(part, nut)
        self.assertNotIn('rd_step', nut)

    def test_offer_walks_back_after_clears_and_forward_after_misses(self):
        h, s = self.h, self.state()
        h.offer('r', s)
        self.assertEqual(s['bank']['record'], dict(cp=self.starts[2], cut=2800, input='record-a.rpy', sha='x'))
        self.assertEqual(s['recordDwell'], 16)                 # the last stage never cleared from its start
        def visit(clear):
            s['lane'] = 'record'
            s['cut'] = s['bank']['record']['cut']
            h.offer('r', s)
            h.count(s, [dict(score=[int(clear), 0, 3, .5])], [1] if clear else [], [])
            s['lane'] = 'base'
            h.offer('r', s)
            return s['recordLane']['idx']
        self.assertEqual(visit(True), 1)
        self.assertEqual(s['bank']['record']['cut'], 2600)
        self.assertEqual(visit(True), 0)
        self.assertEqual(visit(True), 0)                       # the first start stays
        self.assertEqual([visit(False) for _ in range(h.LANE_PATIENCE)], [0] * (h.LANE_PATIENCE - 1) + [1])
        self.assertEqual(s['recordLane']['tries'], {'2800': [1, 1, 0], '2600': [1, 1, 0], '2400': [1 + h.LANE_PATIENCE, 1, 0]})
        self.assertNotIn('stages', s)                          # not the stage's own batches

    def test_two_clearing_batches_end_the_visit(self):
        import duel_routes as routes
        h, s = self.h, self.state()
        h.offer('r', s)
        routes.switch(Path('.'), s, 'record', None)
        for clear in (True, False, True):
            h.count(s, [dict(score=[int(clear), 0, 3, .5])], [1] if clear else [], [])
            h.offer('r', s)
            moved = routes.rotate(Path('.'), s, [], dict(frontier=3), None, lambda _: 'x', viable=lambda cp: True)
        self.assertTrue(moved)
        self.assertEqual((s['lane'], s['dwell']), ('base', 0))
        h.offer('r', s)
        self.assertEqual((s['recordLane']['idx'], s['bank']['record']['cut']), (1, 2600))

    def test_lane_needs_the_records_route_and_working_starts(self):
        h, s = self.h, self.state()
        h.starts = Cache({})                                   # still tracing
        h.offer('r', s)
        self.assertNotIn('record', s['bank'])
        h.starts = Cache({'x': self.starts})
        s.update(depth=2)
        h.restart('r', s)
        h.offer('r', s)
        self.assertNotIn('record', s['bank'])                  # stage 2: the record's route is not replayed
        s['stage'] = 3                                         # advanced: a new route to the last stage
        h.offer('r', s)
        self.assertNotIn('record', s['bank'])
        s.update(depth=1)
        h.restart('r', s)
        h.offer('r', s)
        self.assertIn('record', s['bank'])
        for _ in range(2):
            s['lane'] = 'record'
            h.lane_failed('r', s)
        s['lane'] = 'base'
        h.offer('r', s)
        self.assertNotIn('record', s['bank'])

    def test_new_record_keeps_the_route_up_to_the_start(self):
        h, s = self.h, self.state()
        h.offer('r', s)
        s['recordLane']['idx'] = 1                             # at 2600 when the record improved
        s['record']['sha256'] = 'y'
        h.starts = Cache({'y': [start(2300, 1), start(2550, 2), start(2700, 2), start(2750, 3)]})
        h.offer('r', s)
        self.assertEqual((s['recordLane']['idx'], s['bank']['record']['cut'], s['bank']['record']['sha']),
                         (1, 2550, 'y'))

    def test_record_lane_clears_stay_out_of_stage_measures(self):
        h, s = self.h, self.state()
        h.offer('r', s)
        s.update(lane='record', cut=2800, cp=start(2800, 3, 30))          # 70 taken on the record's route
        self.assertEqual(h.observe('r', s, dict(finish=2990, damage=0)), (-10, 0))
        self.assertNotIn('3', s.get('excess', {}))
        self.assertTrue(h.paced('r', s, dict(finish=2990, damage=0)))       # 180 damage, 10 frames faster
        self.assertFalse(h.paced('r', s, dict(finish=2990, damage=10)))
        s.update(lane='base', cut=2100, cp=None)
        h.count(s, [dict(score=[0, 0, 2, .4]), dict(score=[0, 0, 1, .9])], [], [])
        self.assertEqual((s['stages']['3'], h.own_peak(s)), ([1, 0, 0, 0], 2))

    def test_rotation_visits_the_record_lane_without_banking_it(self):
        import duel_routes as routes
        state = dict(lane='base', dwell=5, stageBase='record-a.rpy', baseCut=2100, input='record-a.rpy',
                     cut=2100, cp=None, bank={'record': dict(cp=start(2800, 3), cut=2800, input='record-a.rpy', sha='x')})
        run = dict(cp=start(2900, 3, 40), late=start(2950, 3, 40), pad='')
        self.assertTrue(routes.rotate(Path('.'), state, [(None, dict(run, cp=None, late=None))], dict(frontier=5),
                                      None, None, viable=lambda cp: True, peak=2))
        self.assertEqual((state['lane'], state['cut'], state['cp']['frame']), ('record', 2800, 2800))
        for k in range(7):                                    # record lane: 8 batches, nothing banked
            self.assertFalse(routes.rotate(Path('.'), state, [(None, run)], dict(frontier=5), None, None,
                                           viable=lambda cp: True, peak=2))
        self.assertEqual(sorted(state['bank']), ['record'])
        self.assertTrue(routes.rotate(Path('.'), state, [(None, run)], dict(frontier=5), None, lambda _: 'd',
                                      viable=lambda cp: True, peak=2))
        self.assertEqual((state['lane'], state['cut']), ('base', 2100))
        import wide_pool
        self.assertEqual(wide_pool.lane(dict(state, lane='record', cp=start(2800, 3))), 'record')
        self.assertEqual(wide_pool.lane(state), 'start')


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
