#!/usr/bin/env python3
"""Offline regression for GIFLIB source caching, using only a synthetic tar."""
import hashlib
import io
import os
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

    @unittest.skipUnless(os.name == 'posix', 'requires POSIX literal symlink targets')
    def test_literal_directory_link_target(self):
        vendor = self.vendor / 'raw-link-fixture'
        vendor.mkdir()
        archive_path = vendor / f'{self.root}.tar.gz'
        with tarfile.open(archive_path, 'w:gz') as archive:
            data = b'fixture header'
            header = tarfile.TarInfo(f'{self.root}/gif_lib.h')
            header.size = len(data)
            archive.addfile(header, io.BytesIO(data))
            directory = tarfile.TarInfo(f'{self.root}/a')
            directory.type = tarfile.DIRTYPE
            directory.mode = 0o755
            archive.addfile(directory)
            alias = tarfile.TarInfo(f'{self.root}/alias')
            alias.type = tarfile.SYMTYPE
            alias.linkname = 'a'
            archive.addfile(alias)
        archive_bytes = archive_path.read_bytes()
        def snapshot(source):
            result = {}
            for path in [source, *sorted(source.rglob('*'))]:
                info = path.lstat()
                value = os.readlink(path) if path.is_symlink() else (
                    path.read_bytes() if path.is_file() else None)
                result[path.relative_to(source).as_posix()] = (
                    info.st_ino, info.st_mode, info.st_mtime_ns, value)
            return result
        with patch.object(prepare_giflib, 'SHA256', hashlib.sha256(archive_bytes).hexdigest()):
            source = prepare_giflib.prepare(vendor)
            alias = source / 'alias'
            self.assertEqual(os.readlink(alias), 'a')
            before = snapshot(source)
            self.assertEqual(prepare_giflib.prepare(vendor), source)
            self.assertEqual(snapshot(source), before)
            for replacement in ('./a', 'a/'):
                with self.subTest(replacement=replacement):
                    alias.unlink()
                    os.symlink(replacement, alias, target_is_directory=True)
                    self.assertEqual(os.readlink(alias), replacement)
                    before = snapshot(source)
                    with self.assertRaisesRegex(ValueError, 'differs from pinned archive.*alias'):
                        prepare_giflib.prepare(vendor)
                    self.assertEqual(snapshot(source), before)
                    self.assertEqual(archive_path.read_bytes(), archive_bytes)
                    self.assertEqual(list(vendor.glob('giflib-reference-*')), [])

    def test_added_file_is_not_removed(self):
        extra = self.source / 'local-notes.txt'
        extra.write_text('local note')
        with self.assertRaisesRegex(ValueError, 'differs from pinned archive.*local-notes.txt'):
            prepare_giflib.prepare(self.vendor)
        self.assertEqual(extra.read_text(), 'local note')


if __name__ == '__main__':
    unittest.main()
