"""Pool rotation and cache validation, without a running sampler."""
import hashlib
from pathlib import Path
import queue
import sys
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
from wide_pool import Pool


class Fake:
    def __init__(self, role, state, db, width, **kw):
        self.stage = state['stage']
        self.cut = state['cut']
        self.ready = True
        self.closed = False
        self.server = SimpleNamespace(error=None, log=[1])
        self.p = SimpleNamespace(poll=lambda: None)
        self.q = queue.Queue()
        self.records = [1]

    def close(self):
        self.closed = True


class Rotation(unittest.TestCase):
    def setUp(self):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name)
        self.pool = Pool(self.folder, 8, factory=Fake)
        self.addCleanup(self.pool.close)
        (self.folder / 'r').mkdir()
        for name in ('base.rpy', 'mid-a.rpy', 'late-0.rpy'):
            (self.folder / 'r' / name).write_bytes(b'prefix')
        self.s = dict(stage=3, input='base.rpy', stageBase='base.rpy', cut=111,
                      sha=hashlib.sha256(b'prefix').hexdigest(), cp=None)

    def test_return_to_start(self):
        p, s = self.pool, self.s
        h = p.take('r', s)
        mid = dict(s, cp={'hp': 40}, input='mid-a.rpy', cut=555)
        p.park('r', h, mid)
        self.assertFalse(h.records or h.server.log)
        m = p.take('r', mid)
        p.park('r', m, s)
        self.assertTrue(m.closed)
        self.assertIs(p.take('r', s), h)
        self.assertEqual((p.misses, p.hits, p.skipped), (2, 1, 111))
        p.park('r', h, dict(s, pending='check'))
        self.assertTrue(h.closed)

    def test_invalidated(self):
        p, s = self.pool, self.s
        s = dict(s, input='late-0.rpy', cp={'hp': 20})
        for change in (dict(cut=77), dict(cp={'hp': 10}), dict(stage=4)):
            h = p.take('r', s)
            p.park('r', h, s)
            s = dict(s, **change)
            new = p.take('r', s)
            self.assertTrue(h.closed)
            p.park('r', new, s)
        new.q.put('EXIT')
        h = p.take('r', s)
        self.assertTrue(new.closed)
        p.park('r', h, s)
        (self.folder / 'r' / s['input']).write_bytes(b'changed')
        with self.assertRaises(ValueError):
            p.take('r', s)
        p.discard('r')
        self.assertTrue(h.closed)
