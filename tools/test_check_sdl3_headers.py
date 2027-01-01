#!/usr/bin/env python3
"""Offline SDL3 version-contract regression with synthetic header text."""
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from check_sdl3_headers import check_header, check_include_root
from prepare_sdl3 import SDL_VERSION, SDL_VERSION_TEXT, PACKAGES


class HeaderVersionTest(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.header = Path(temporary.name) / 'SDL_version.h'

    def write_version(self, version):
        self.header.write_text('\n'.join(
            f'#define SDL_{name}_VERSION   {value}' for name, value in
            zip(('MAJOR', 'MINOR', 'MICRO'), version)) + '\n')
        return self.header

    def test_matching_header_and_runtime_pin(self):
        header = self.write_version(SDL_VERSION)
        before = header.read_bytes()
        self.assertEqual(check_header(header), SDL_VERSION)
        self.assertTrue(PACKAGES[0][0].startswith(f'lib32-sdl3-{SDL_VERSION_TEXT}-'))
        self.assertEqual(header.read_bytes(), before)

    def test_other_platform_version_rejected(self):
        with self.assertRaisesRegex(ValueError, '3.4.2; expected 3.4.16'):
            check_header(self.write_version((3, 4, 2)))

    def test_newer_patch_version_rejected(self):
        with self.assertRaisesRegex(ValueError, '3.4.22; expected 3.4.16'):
            check_header(self.write_version((3, 4, 22)))

    def test_incomplete_header_rejected(self):
        header = self.write_version((3, 4))
        with self.assertRaisesRegex(ValueError, 'Incomplete'):
            check_header(header)

    def test_duplicate_header_version_rejected(self):
        header = self.write_version(SDL_VERSION)
        with header.open('a') as output:
            output.write('#define SDL_MICRO_VERSION 16\n')
        with self.assertRaisesRegex(ValueError, 'Ambiguous'):
            check_header(header)

    def test_malformed_version_rejected(self):
        header = self.write_version((3, 4, 'invalid'))
        with self.assertRaisesRegex(ValueError, 'Ambiguous'):
            check_header(header)



    def make_include_root(self, version=SDL_VERSION):
        include_root = self.header.parent / 'include with space'
        sdl = include_root / 'SDL3'
        sdl.mkdir(parents=True)
        (sdl / 'SDL.h').write_text('/* synthetic fixture */\n')
        self.header = sdl / 'SDL_version.h'
        self.write_version(version)
        return include_root

    def run_cli(self, *arguments):
        script = Path(__file__).resolve().with_name('check_sdl3_headers.py')
        return subprocess.run(
            [sys.executable, '-I', '-B', str(script), *map(str, arguments)],
            cwd=self.header.parent, capture_output=True, text=True, timeout=10)

    def test_include_root_matching(self):
        include_root = self.make_include_root()
        self.assertEqual(check_include_root(include_root), SDL_VERSION)

    def test_include_root_requires_both_headers(self):
        include_root = self.make_include_root()
        umbrella = include_root / 'SDL3/SDL.h'
        umbrella.unlink()
        with self.assertRaisesRegex(ValueError, r'lacks SDL3/SDL\.h'):
            check_include_root(include_root)
        umbrella.write_text('/* synthetic fixture */\n')
        self.header.unlink()
        with self.assertRaisesRegex(ValueError, 'lacks SDL3/SDL_version.h'):
            check_include_root(include_root)

    def test_include_root_wrong_shape(self):
        include_root = self.make_include_root()
        with self.assertRaisesRegex(ValueError, r'lacks SDL3/SDL\.h'):
            check_include_root(include_root / 'SDL3')
        with self.assertRaisesRegex(ValueError, 'not a directory'):
            check_include_root(self.header)

    def test_include_root_wrong_version(self):
        version = (*SDL_VERSION[:2], SDL_VERSION[2] + 1)
        include_root = self.make_include_root(version)
        with self.assertRaises(ValueError) as found:
            check_include_root(include_root)
        self.assertIn(f'expected {SDL_VERSION_TEXT}', str(found.exception))

    def test_isolated_cli_keeps_positional_and_accepts_root(self):
        include_root = self.make_include_root()
        positional = self.run_cli(self.header)
        self.assertEqual(positional.returncode, 0, positional.stderr)
        self.assertEqual(positional.stdout.strip(), f'SDL development header version verified: {SDL_VERSION_TEXT}')
        root = self.run_cli('--include-root', include_root)
        self.assertEqual(root.returncode, 0, root.stderr)
        self.assertIn(SDL_VERSION_TEXT, root.stdout)
        self.assertIn(str(include_root.resolve()), root.stdout)

    def test_cli_requires_exactly_one_nonblank_input(self):
        include_root = self.make_include_root()
        for args in ((), (self.header, '--include-root', include_root),
                     ('--include-root', ''), (' ',)):
            with self.subTest(args=args):
                result = self.run_cli(*args)
                self.assertEqual(result.returncode, 2, result.stderr)

    def test_cli_missing_header_exit_one(self):
        include_root = self.make_include_root()
        self.header.unlink()
        result = self.run_cli('--include-root', include_root)
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertIn('lacks SDL3/SDL_version.h', result.stderr)

if __name__ == '__main__':
    unittest.main()
