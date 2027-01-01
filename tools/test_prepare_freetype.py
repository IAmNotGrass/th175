#!/usr/bin/env python3
"""Exercise dependency object-cache invalidation with synthetic compiler identities."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch

import prepare_freetype


class CompilerCacheTest(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.base = Path(temporary.name)
        self.source = self.base / 'src'
        self.source.mkdir()
        (self.source / 'example.c').write_text('/* synthetic input */\n')
        self.out = self.base / 'out'
        self.a = self.driver('a', b'generic compiler file A')
        self.b = self.driver('b', b'generic compiler file B')
        self.env = {'PATH': str(self.a.parent)}
        self.version = b'generic version 1'
        self.compiles = 0
        self.fail = False
        self.version_fails = False
        for patcher in (patch.object(prepare_freetype, 'SOURCES', ['example.c']),
                        patch.object(prepare_freetype.subprocess, 'run', side_effect=self.run_driver)):
            patcher.start()
            self.addCleanup(patcher.stop)

    def driver(self, name, content):
        directory = self.base / name
        directory.mkdir()
        executable = directory / 'ordinary-cc'
        executable.write_bytes(content)
        executable.chmod(0o700)
        return executable

    def run_driver(self, command, **kwargs):
        if command[-1] == '--version':
            if self.version_fails:
                raise subprocess.CalledProcessError(1, command)
            return subprocess.CompletedProcess(command, 0, stdout=self.version)
        self.compiles += 1
        Path(command[-1]).write_text(f'ordinary test object {self.compiles}')
        if self.fail:
            raise subprocess.CalledProcessError(1, command)
        return subprocess.CompletedProcess(command, 0)

    def build(self, env=None, compiler=None):
        return prepare_freetype.objects(self.source, self.out, compiler or ['ordinary-cc'],
                                        env=self.env if env is None else env, jobs=1)

    def test_same_driver_reuses_objects(self):
        self.assertEqual(self.build(), self.build())
        self.assertEqual(self.compiles, 1)

    def test_same_path_changed_driver_file_recompiles(self):
        self.build()
        self.a.write_bytes(b'generic compiler file C')
        self.build()
        self.assertEqual(self.compiles, 2)

    def test_path_change_recompiles(self):
        self.build()
        self.build({'PATH': str(self.b.parent)})
        self.assertEqual(self.compiles, 2)

    def test_different_symlink_invocation_recompiles(self):
        aliases = self.base / 'aliases'
        aliases.mkdir()
        (aliases / self.a.name).symlink_to(self.a)
        self.build()
        self.build({'PATH': str(aliases)})
        self.assertEqual(self.compiles, 2)

    def test_symlink_parent_component_selects_actual_driver(self):
        real = self.base / 'real'
        real.mkdir()
        (real / 'subdirectory').mkdir()
        expected = real / self.a.name
        expected.write_bytes(b'actual selected driver')
        expected.chmod(0o700)
        decoy = self.base / self.a.name
        decoy.write_bytes(b'different ordinary compiler')
        decoy.chmod(0o700)
        link = self.base / 'linked-directory'
        link.symlink_to(real / 'subdirectory', target_is_directory=True)
        path = str(link / '..')
        identity = prepare_freetype.compiler_fingerprint(['ordinary-cc'], {'PATH': path})
        self.assertEqual(identity['selected_path'], str(link / '..' / self.a.name))
        self.assertEqual(identity['driver_path'], str(expected))
        self.assertEqual(identity['driver_sha256'], hashlib.sha256(expected.read_bytes()).hexdigest())

    def test_failed_version_query_does_not_reuse_objects(self):
        self.build()
        self.version_fails = True
        with self.assertRaises(subprocess.CalledProcessError):
            self.build()
        self.assertEqual(self.compiles, 1)

    def test_changed_explicit_driver_script_recompiles(self):
        script = self.base / 'generic-driver.py'
        script.write_bytes(b'generic script version A')
        interpreter = self.a.parent / 'python3.12'
        interpreter.write_bytes(b'generic Python executable')
        interpreter.chmod(0o700)
        compiler = [interpreter.name, str(script), '-O2']
        self.build(compiler=compiler)
        self.build(compiler=compiler)
        self.assertEqual(self.compiles, 1)
        script.write_bytes(b'generic script version B')
        self.build(compiler=compiler)
        self.assertEqual(self.compiles, 2)

    def test_non_python_driver_does_not_identify_arbitrary_script_argument(self):
        script = self.base / 'ordinary-option.py'
        script.write_bytes(b'ordinary data')
        self.build(compiler=['ordinary-cc', str(script)])
        script.unlink()
        self.build(compiler=['ordinary-cc', str(script)])
        self.assertEqual(self.compiles, 1)

    def test_changed_reported_version_recompiles(self):
        self.build()
        self.version = b'generic version 2'
        self.build()
        self.assertEqual(self.compiles, 2)

    def test_previous_schema_is_invalidated(self):
        self.build()
        stamp = self.out / 'freetype.json'
        data = json.loads(stamp.read_text())
        data.pop('schema', None)
        stamp.write_text(json.dumps(data))
        self.build()
        self.assertEqual(self.compiles, 2)

    def test_explicit_env_without_path_uses_default(self):
        with patch('shutil.which', return_value=str(self.a)) as which:
            self.build({})
        which.assert_called_once_with('ordinary-cc', path=os.defpath)

    def test_failed_rebuild_does_not_leave_a_valid_stamp(self):
        self.build()
        (self.source / 'example.c').write_text('/* normal edit */\n')
        self.fail = True
        with self.assertRaises(subprocess.CalledProcessError):
            self.build()
        self.assertFalse((self.out / 'freetype.json').exists())


if __name__ == '__main__':
    unittest.main()
