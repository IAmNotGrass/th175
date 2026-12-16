"""Targeted late-phase practice tests. No game or remote access required."""
import sys
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
import late_practice as late


def metric(n, hp, phase, ehp):
    return ('stage7 sample AE2_METRIC 3 %d %d 420 %d 6 0 1000 0 0 1 ev 0 '
            '0 0 0 0 0 0 frame %d' % (phase, ehp, hp, n)).split()


class Late(unittest.TestCase):
    def test_short_phase_and_healthy(self):
        rows = [metric(360, 40, 1, 12), metric(420, 20, 2, 420), metric(480, 20, 2, 399)]
        normal, end = late.pick(rows, 0, 'toutetu', 3)
        self.assertEqual((normal['frame'], end['frame']), (360, 420))
        self.assertEqual(late.pick(rows, 0, 'marisa', 3), (normal, None))
        self.assertEqual(late.pick(rows, 240, 'toutetu', 3), (None, None))
        rows[-1][15] = '1'
        self.assertEqual(late.pick(rows[-1:], 0, 'toutetu', 3), (None, None))

    def test_cycle(self):
        with TemporaryDirectory() as folder:
            state = dict(input='base.rpy', trials=30, cut=0)
            cp = late.checkpoint(metric(600, 20, 2, 410))
            def compose(parent, start, pad, end, dest):
                self.assertEqual(end, 599)
                dest.write_text('keys')
            def rotate():
                return late.rotate(Path(folder), state, [({}, dict(late=cp, pad=''))],
                                   compose, lambda p: p.read_text())
            self.assertEqual(rotate(), 'switch')
            self.assertEqual(state['cut'], 600)
            for _ in range(19):
                self.assertEqual(rotate(), 'hold')
            self.assertEqual(rotate(), 'reset')
            state.update(trials=51, input='base.rpy')
            self.assertEqual(rotate(), 'normal')
