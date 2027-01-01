#!/usr/bin/env python3
"""Offline SDL3 version-contract regression with synthetic header text."""
from pathlib import Path
import tempfile
import unittest

from check_sdl3_headers import check_header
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


if __name__ == '__main__':
    unittest.main()
