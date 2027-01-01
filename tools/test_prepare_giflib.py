#!/usr/bin/env python3
"""Offline regression for GIFLIB source caching, using only a synthetic tar."""
import hashlib
import io
from pathlib import Path
import tarfile
import tempfile
import unittest
from unittest.mock import patch

import prepare_giflib


class GiflibSourceCacheTest(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.vendor = Path(temporary.name)
        self.root = f'giflib-{prepare_giflib.VERSION}'
        self.archive = self.vendor / f'{self.root}.tar.gz'
        with tarfile.open(self.archive, 'w:gz') as archive:
            for name, data in {'gif_lib.h': b'header\n', 'dgif_lib.c': b'upstream\n'}.items():
                info = tarfile.TarInfo(f'{self.root}/{name}')
                info.size = len(data)
                archive.addfile(info, io.BytesIO(data))
        locked_hash = hashlib.sha256(self.archive.read_bytes()).hexdigest()
        for patcher in (patch.object(prepare_giflib, 'SHA256', locked_hash),
                        patch.object(prepare_giflib.urllib.request, 'urlopen',
                                     side_effect=AssertionError('offline test'))):
            patcher.start()
            self.addCleanup(patcher.stop)
        self.source = prepare_giflib.prepare(self.vendor)

    def test_clean_tree_is_reused(self):
        source = self.source / 'dgif_lib.c'
        self.assertEqual(source.read_bytes(), b'upstream\n')
        before = source.stat().st_mtime_ns
        self.assertEqual(prepare_giflib.prepare(self.vendor), self.source)
        self.assertEqual(source.stat().st_mtime_ns, before)

    def test_changed_tree_is_not_overwritten(self):
        source = self.source / 'dgif_lib.c'
        source.write_bytes(b'modified\n')
        with self.assertRaisesRegex(ValueError, 'differs from pinned archive.*dgif_lib.c'):
            prepare_giflib.prepare(self.vendor)
        self.assertEqual(source.read_bytes(), b'modified\n')

    def test_missing_file_is_not_recreated(self):
        source = self.source / 'dgif_lib.c'
        source.unlink()
        with self.assertRaisesRegex(ValueError, 'differs from pinned archive.*dgif_lib.c'):
            prepare_giflib.prepare(self.vendor)
        self.assertFalse(source.exists())

    def test_added_file_is_not_removed(self):
        extra = self.source / 'local-notes.txt'
        extra.write_text('local note')
        with self.assertRaisesRegex(ValueError, 'differs from pinned archive.*local-notes.txt'):
            prepare_giflib.prepare(self.vendor)
        self.assertEqual(extra.read_text(), 'local note')


if __name__ == '__main__':
    unittest.main()
