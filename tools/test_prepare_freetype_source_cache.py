#!/usr/bin/env python3
"""Offline FreeType source-cache tests with self-authored text archives only."""
import hashlib
import io
import os
from pathlib import Path
import tarfile
import tempfile
import unittest
from unittest import mock

import prepare_freetype as ft


class SourceCacheTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.vendor = Path(self.temp.name)
        self.root = ft.root(self.vendor)
        self.archive = self.vendor / f'freetype-{ft.VERSION}.tar.xz'
        self.files = {'include/ft2build.h': b'fixture header\n',
                      'src/example.c': b'fixture source\n',
                      'COPYRIGHT.example': b'fixture notice\n'}
        self.make_archive()
        source_patch = mock.patch.object(ft, 'SOURCES', ['src/example.c'])
        source_patch.start()
        self.addCleanup(source_patch.stop)
        network_patch = mock.patch.object(ft.urllib.request, 'urlopen',
                                           side_effect=AssertionError('network forbidden'))
        network_patch.start()
        self.addCleanup(network_patch.stop)

    def make_archive(self, files=None, *, with_link=False):
        if files is None:
            files = self.files
        with tarfile.open(self.archive, 'w:xz') as archive:
            for name, data in files.items():
                member = tarfile.TarInfo(f'{self.root.name}/{name}')
                member.size = len(data)
                member.mode = 0o644
                archive.addfile(member, io.BytesIO(data))
            if with_link:
                directory = tarfile.TarInfo(f'{self.root.name}/a')
                directory.type = tarfile.DIRTYPE
                directory.mode = 0o755
                archive.addfile(directory)
                alias = tarfile.TarInfo(f'{self.root.name}/alias')
                alias.type = tarfile.SYMTYPE
                alias.linkname = 'a'
                archive.addfile(alias)

    def prepare(self, digest=None):
        if digest is None:
            digest = hashlib.sha256(self.archive.read_bytes()).hexdigest()
        with mock.patch.object(ft, 'SHA256', digest):
            return ft.prepare(self.vendor)

    def snapshot(self):
        result = {}
        for path in [self.root, *sorted(self.root.rglob('*'))]:
            info = path.lstat()
            value = os.readlink(path) if path.is_symlink() else (
                path.read_bytes() if path.is_file() else None)
            result[path.relative_to(self.root).as_posix()] = (
                info.st_ino, info.st_mode, info.st_mtime_ns, value)
        return result

    def assert_no_staging(self):
        self.assertEqual(list(self.vendor.glob('freetype-reference-*')), [])

    def test_fresh_and_repeat(self):
        self.assertEqual(self.prepare(), self.root)
        for name, expected in self.files.items():
            self.assertEqual((self.root / name).read_bytes(), expected)
        before = self.snapshot()
        self.assertEqual(self.prepare(), self.root)
        self.assertEqual(self.snapshot(), before)
        self.assert_no_staging()

    def drift(self, mutate, marker):
        self.prepare()
        mutate(self.root)
        before = self.snapshot()
        with self.assertRaisesRegex(ValueError, marker):
            self.prepare()
        self.assertEqual(self.snapshot(), before)
        self.assert_no_staging()

    def test_changed_content(self):
        self.drift(lambda root: (root / 'src/example.c').write_bytes(b'changed source\n'),
                   'differs from pinned archive.*src/example.c')

    def test_missing_file(self):
        self.drift(lambda root: (root / 'include/ft2build.h').unlink(),
                   'differs from pinned archive.*include/ft2build.h')

    def test_extra_file(self):
        self.drift(lambda root: (root / 'leftover.txt').write_text('obsolete'),
                   'differs from pinned archive.*leftover.txt')

    def test_changed_mode(self):
        def change(root):
            path = root / 'src/example.c'
            path.chmod((path.stat().st_mode & 0o777) ^ 0o100)
        self.drift(change, 'differs from pinned archive.*src/example.c')

    def test_changed_link(self):
        outside = self.vendor / 'outside.txt'
        outside.write_text('untouched')
        def change(root):
            path = root / 'src/example.c'
            path.unlink()
            path.symlink_to('../../outside.txt')
        self.drift(change, 'differs from pinned archive.*src/example.c')
        self.assertEqual(outside.read_text(), 'untouched')

    @unittest.skipUnless(os.name == 'posix', 'requires POSIX literal symlink targets')
    def test_literal_directory_link_target(self):
        self.make_archive(with_link=True)
        self.assertEqual(self.prepare(), self.root)
        alias = self.root / 'alias'
        self.assertEqual(os.readlink(alias), 'a')
        before = self.snapshot()
        self.assertEqual(self.prepare(), self.root)
        self.assertEqual(self.snapshot(), before)
        for replacement in ('./a', 'a/'):
            with self.subTest(replacement=replacement):
                alias.unlink()
                os.symlink(replacement, alias, target_is_directory=True)
                self.assertEqual(os.readlink(alias), replacement)
                before = self.snapshot()
                archive_bytes = self.archive.read_bytes()
                with self.assertRaisesRegex(ValueError, 'differs from pinned archive.*alias'):
                    self.prepare()
                self.assertEqual(self.snapshot(), before)
                self.assertEqual(self.archive.read_bytes(), archive_bytes)
                self.assert_no_staging()

    def test_invalid_root(self):
        self.root.write_text('ordinary text')
        with self.assertRaisesRegex(ValueError, 'existing cache preserved'):
            self.prepare()
        self.assertEqual(self.root.read_text(), 'ordinary text')
        self.root.unlink()
        for target in (self.vendor, self.vendor / 'uncreated'):
            self.root.symlink_to(target)
            with self.assertRaisesRegex(ValueError, 'existing cache preserved'):
                self.prepare()
            self.assertEqual(self.root.readlink(), target)
            self.root.unlink()
        self.assert_no_staging()

    def test_missing_reference_sentinels(self):
        for missing in ('include/ft2build.h', 'src/example.c'):
            with self.subTest(missing=missing):
                self.make_archive({name: data for name, data in self.files.items() if name != missing})
                with self.assertRaisesRegex(ValueError, 'source tree is incomplete'):
                    self.prepare()
                self.assertFalse(self.root.exists())
                self.assert_no_staging()

    def test_wrong_archive_digest_preserves_tree(self):
        self.prepare()
        before = self.snapshot()
        with self.assertRaisesRegex(ValueError, 'archive checksum mismatch'):
            self.prepare('0' * 64)
        self.assertEqual(self.snapshot(), before)
        self.assert_no_staging()

    def test_extraction_interruption(self):
        self.prepare()
        before = self.snapshot()
        def fail_after_text(_source, temporary, **_kwargs):
            path = Path(temporary) / 'partial.txt'
            path.write_text('unfinished fixture')
            raise RuntimeError('fixture interruption')
        with mock.patch.object(tarfile.TarFile, 'extractall', fail_after_text):
            with self.assertRaisesRegex(RuntimeError, 'fixture interruption'):
                self.prepare()
        self.assertEqual(self.snapshot(), before)
        self.assert_no_staging()


if __name__ == '__main__':
    unittest.main()
