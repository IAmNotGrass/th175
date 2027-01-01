#!/usr/bin/env python3
"""Offline cache identity checks using self-authored ordinary text only."""
import os
from pathlib import Path
import tempfile
import unittest

from prepare_sdl3 import prepare_runtime_tree


def fake_extract(archive, root):
    # The inputs are local text fixtures, not package archives.
    folder = root / 'files'
    folder.mkdir(exist_ok=True)
    if archive.name == 'first.txt':
        (folder / 'a.txt').write_text(archive.read_text())
        (folder / 'b.txt').write_text('first')
        (folder / 'current').symlink_to('a.txt')
    else:
        (folder / 'b.txt').write_text(archive.read_text())


def snapshot(root):
    result = {}
    for path in [root, *sorted(root.rglob('*'))]:
        info = path.lstat()
        value = os.readlink(path) if path.is_symlink() else (
            path.read_bytes() if path.is_file() else None)
        result[path.relative_to(root).as_posix()] = (
            info.st_ino, info.st_mode, info.st_mtime_ns, value)
    return result


class CacheTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.parent = Path(self.temp.name)
        self.root = self.parent / 'cache'
        self.archives = [self.parent / 'first.txt', self.parent / 'second.txt']
        self.archives[0].write_text('alpha')
        self.archives[1].write_text('omega')

    def prepare(self, extract=fake_extract):
        return prepare_runtime_tree(self.root, self.archives, extract=extract)

    def assert_no_staging(self):
        self.assertEqual(list(self.parent.glob('sdl3-reference-*')), [])

    def test_old_overlay_preserves_extra_file(self):
        # The previous main loop overlaid each archive into an existing root.
        self.root.mkdir(exist_ok=True)
        for archive in self.archives:
            fake_extract(archive, self.root)
        (self.root / 'leftover.txt').write_text('obsolete')
        # Overlay the custom inputs again; the fake callback handles replacing a link.
        def overlay(archive, root):
            if archive.name == 'first.txt' and (root / 'files/current').is_symlink():
                (root / 'files/current').unlink()
            fake_extract(archive, root)
        for archive in self.archives:
            overlay(archive, self.root)
        self.assertTrue((self.root / 'leftover.txt').is_file())
        before = snapshot(self.root)
        with self.assertRaisesRegex(ValueError, 'leftover.txt'):
            self.prepare()
        self.assertEqual(snapshot(self.root), before)
        self.assert_no_staging()

    def test_fresh_and_repeat(self):
        self.assertEqual(self.prepare(), self.root)
        self.assertEqual((self.root / 'files/a.txt').read_text(), 'alpha')
        self.assertEqual((self.root / 'files/b.txt').read_text(), 'omega')
        self.assertEqual((self.root / 'files/current').readlink(), Path('a.txt'))
        before = snapshot(self.root)
        self.assertEqual(self.prepare(), self.root)
        self.assertEqual(snapshot(self.root), before)
        self.assert_no_staging()

    def check_drift(self, mutate, expected):
        self.prepare()
        mutate(self.root / 'files')
        before = snapshot(self.root)
        with self.assertRaisesRegex(ValueError, expected):
            self.prepare()
        self.assertEqual(snapshot(self.root), before)
        self.assert_no_staging()

    def test_missing_file(self):
        self.check_drift(lambda p: (p / 'b.txt').unlink(), 'files/b.txt')

    def test_changed_content(self):
        self.check_drift(lambda p: (p / 'b.txt').write_text('changed'), 'files/b.txt')

    def test_changed_mode(self):
        def change(folder):
            path = folder / 'a.txt'
            path.chmod((path.stat().st_mode & 0o777) ^ 0o100)
        self.check_drift(change, 'files/a.txt')

    def test_changed_link(self):
        outside = self.parent / 'outside.txt'
        outside.write_text('untouched')
        def change(folder):
            link = folder / 'current'
            link.unlink()
            link.symlink_to('../../outside.txt')
        self.check_drift(change, 'files/current')
        self.assertEqual(outside.read_text(), 'untouched')

    @unittest.skipUnless(os.name == 'posix', 'requires POSIX literal symlink targets')
    def test_literal_directory_link_target(self):
        def extract(archive, root):
            fake_extract(archive, root)
            if archive.name == 'first.txt':
                (root / 'files/a').mkdir()
                os.symlink('a', root / 'files/alias', target_is_directory=True)
        self.prepare(extract)
        before = snapshot(self.root)
        self.assertEqual(self.prepare(extract), self.root)
        self.assertEqual(snapshot(self.root), before)
        alias = self.root / 'files/alias'
        self.assertEqual(os.readlink(alias), 'a')
        for replacement in ('./a', 'a/'):
            with self.subTest(replacement=replacement):
                alias.unlink()
                os.symlink(replacement, alias, target_is_directory=True)
                self.assertEqual(os.readlink(alias), replacement)
                before = snapshot(self.root)
                archives = [a.read_bytes() for a in self.archives]
                with self.assertRaisesRegex(ValueError, 'files/alias'):
                    self.prepare(extract)
                self.assertEqual(snapshot(self.root), before)
                self.assertEqual([a.read_bytes() for a in self.archives], archives)
                self.assert_no_staging()

    def test_root_symlinks_and_non_directory(self):
        for target in (self.parent, self.parent / 'uncreated'):
            self.root.symlink_to(target)
            with self.assertRaisesRegex(ValueError, 'Invalid SDL runtime'):
                self.prepare()
            self.assertEqual(self.root.readlink(), target)
            self.root.unlink()
        self.root.write_text('not a directory')
        with self.assertRaisesRegex(ValueError, 'Invalid SDL runtime'):
            self.prepare()
        self.assertEqual(self.root.read_text(), 'not a directory')
        self.assert_no_staging()

    def test_interrupt_before_new_root(self):
        def broken(archive, destination):
            fake_extract(archive, destination)
            raise RuntimeError('fixture interruption')
        with self.assertRaisesRegex(RuntimeError, 'fixture interruption'):
            self.prepare(broken)
        self.assertFalse(self.root.exists())
        self.assert_no_staging()

    def test_interrupt_preserves_existing_root(self):
        self.prepare()
        before = snapshot(self.root)
        def broken(archive, destination):
            fake_extract(archive, destination)
            raise RuntimeError('fixture interruption')
        with self.assertRaisesRegex(RuntimeError, 'fixture interruption'):
            self.prepare(broken)
        self.assertEqual(snapshot(self.root), before)
        self.assert_no_staging()


if __name__ == '__main__':
    unittest.main()
