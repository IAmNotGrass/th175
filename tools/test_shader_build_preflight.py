#!/usr/bin/env python3
"""SDK preflight with synthetic paths; no downloads or builds."""
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import build_web_shaders as shaders


class BuildEnvironmentTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.base = Path(temporary.name)
        self.project = self.base / 'project'
        self.sdk = self.base / 'sdk with spaces'
        self.output = self.base / 'output'
        self.vendor = self.base / 'vendor'
        self.emcmake = self.sdk / 'upstream/emscripten/emcmake.py'
        self.config = self.sdk / '.emscripten'
        self.cmake = self.base / 'tool bin/cmake'
        self.cmake.parent.mkdir()
        self.cmake.write_text('ordinary fake tool')
        self.cmake.chmod(0o700)
        self.environment = {'PATH': str(self.cmake.parent), 'TH175_VENDOR': str(self.vendor)}
        context = patch.dict(os.environ, self.environment, clear=True)
        context.start()
        self.addCleanup(context.stop)

    def make_sdk(self, driver=True, config=True):
        if driver:
            self.emcmake.parent.mkdir(parents=True)
            self.emcmake.write_text('# synthetic driver fixture\n')
        if config:
            self.sdk.mkdir(parents=True, exist_ok=True)
            self.config.write_text('# synthetic config fixture\n')

    def rejects_before_preparation(self, message, sdk=True, cmake=True):
        selected = str(self.cmake) if cmake else None
        with patch.object(shaders.shutil, 'which', return_value=selected), \
             patch.object(shaders.urllib.request, 'urlopen', side_effect=AssertionError('no network')) as download, \
             patch.object(shaders.subprocess, 'run', side_effect=AssertionError('no subprocess')) as run:
            with self.assertRaisesRegex(ValueError, message):
                shaders.build(self.project, self.sdk if sdk else None, self.output)
            download.assert_not_called()
            run.assert_not_called()
        self.assertFalse(self.vendor.exists())
        self.assertFalse(self.output.exists())
        self.assertFalse(self.project.exists())

    def test_missing_sdk(self):
        self.rejects_before_preparation('SDK path is required', sdk=False)

    def test_missing_emcmake(self):
        self.make_sdk(driver=False)
        self.rejects_before_preparation('emcmake.py missing')

    def test_missing_config(self):
        self.make_sdk(config=False)
        self.rejects_before_preparation('configuration missing')

    def test_missing_cmake(self):
        self.make_sdk()
        self.rejects_before_preparation('CMake executable not found', cmake=False)

    def test_selected_tools_and_environment_with_spaces(self):
        self.make_sdk()
        with patch.object(shaders.shutil, 'which', return_value=str(self.cmake)) as which, \
             patch.object(shaders.urllib.request, 'urlopen', side_effect=AssertionError('no network')), \
             patch.object(shaders.subprocess, 'run', side_effect=AssertionError('no subprocess')):
            env, emcmake, cmake = shaders.build_environment(self.sdk)
        which.assert_called_once_with('cmake', path=self.environment['PATH'])
        self.assertEqual(emcmake, str(self.emcmake))
        self.assertEqual(cmake, str(self.cmake.absolute()))
        self.assertEqual(env, {**self.environment, 'EMSDK':str(self.sdk), 'EM_CONFIG':str(self.config)})
        self.assertFalse(self.vendor.exists())
        self.assertFalse(self.output.exists())
        self.assertFalse(self.project.exists())


    def test_selected_sdk_directories_are_stable_and_distinct(self):
        first = shaders.tool_build_directory(self.project, self.sdk)
        other = self.base / 'other' / self.sdk.name
        second = shaders.tool_build_directory(self.project, other)
        self.assertEqual(first, shaders.tool_build_directory(self.project, self.sdk))
        self.assertEqual(first.parent, self.project / 'work/web-shader-build')
        self.assertEqual(second.parent, first.parent)
        self.assertNotEqual(first, second)
        self.assertRegex(first.name, r'^[0-9a-f]{64}$')
        self.assertFalse(self.project.exists())
        self.assertFalse(self.sdk.exists())
        self.assertFalse(other.exists())

    def test_relative_sdk_directory_includes_selection_context(self):
        a, b = self.base / 'cwd-a', self.base / 'cwd-b'
        a.mkdir(); b.mkdir()
        previous = Path.cwd()
        try:
            os.chdir(a)
            relative = Path('sdk with spaces')
            first = shaders.tool_build_directory(self.project, relative)
            absolute = shaders.tool_build_directory(self.project, a / relative)
            self.assertNotEqual(first, absolute)
            os.chdir(b)
            second = shaders.tool_build_directory(self.project, relative)
            self.assertNotEqual(first, second)
            self.assertEqual(first.parent, second.parent)
        finally:
            os.chdir(previous)
        self.assertFalse(self.project.exists())


if __name__ == '__main__':
    unittest.main()
