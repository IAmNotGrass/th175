#!/usr/bin/env python3
"""Exercise dependency object-cache invalidation with synthetic compiler identities."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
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
        self.version_calls = []
        self.compile_calls = []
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
        env = kwargs.get('env')
        call = (tuple(command), None if env is None else dict(env))
        if command[-1] == '--version':
            self.version_calls.append(call)
            if self.version_fails:
                raise subprocess.CalledProcessError(1, command)
            return subprocess.CompletedProcess(command, 0, stdout=self.version)
        self.compile_calls.append(call)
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

    def test_source_filename_and_content_have_separate_boundaries(self):
        header = self.source / 'a.h'
        header.write_bytes(b'.hordinary text')
        self.build(); self.build()
        self.assertEqual(self.compiles, 1)
        old = json.loads(self.stamp().read_text())['fingerprint']

        header.unlink()
        (self.source / 'a.h.h').write_bytes(b'ordinary text')
        self.build(); self.build()
        self.assertEqual(self.compiles, 2)
        self.assertNotEqual(old, json.loads(self.stamp().read_text())['fingerprint'])

    def test_different_source_roots_recompile(self):
        original = self.source
        self.build(); self.build()
        self.assertEqual(self.compiles, 1)
        old = json.loads(self.stamp().read_text())['fingerprint']
        self.source = self.base / 'alternate-src'
        self.source.mkdir()
        (self.source / 'example.c').write_bytes((original / 'example.c').read_bytes())
        self.build(); self.build()
        self.assertEqual(self.compiles, 2)
        self.assertEqual(self.compile_calls[-1][0], self.expected_compile(['ordinary-cc']))
        self.assertNotEqual(old, json.loads(self.stamp().read_text())['fingerprint'])

    def test_relative_source_spelling_recompiles(self):
        previous_cwd = Path.cwd()
        os.chdir(self.base)
        try:
            self.build(); self.build()
            self.assertEqual(self.compiles, 1)
            self.source = self.source.relative_to(self.base)
            self.build(); self.build()
            self.assertEqual(self.compiles, 2)
            self.assertEqual(self.compile_calls[-1][0], self.expected_compile(['ordinary-cc']))
        finally:
            os.chdir(previous_cwd)

    def test_relative_source_under_different_cwd_recompiles(self):
        original = (self.source / 'example.c').read_bytes()
        a, b = self.base / 'cwd-a', self.base / 'cwd-b'
        for directory in (a, b):
            (directory / 'src').mkdir(parents=True)
            (directory / 'src/example.c').write_bytes(original)
        self.source = Path('src')
        previous_cwd = Path.cwd()
        try:
            os.chdir(a)
            self.build(); self.build()
            self.assertEqual(self.compiles, 1)
            old = json.loads(self.stamp().read_text())['fingerprint']
            os.chdir(b)
            self.build(); self.build()
            self.assertEqual(self.compiles, 2)
            self.assertEqual(self.compile_calls[-1][0], self.expected_compile(['ordinary-cc']))
            self.assertNotEqual(old, json.loads(self.stamp().read_text())['fingerprint'])
        finally:
            os.chdir(previous_cwd)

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

    def test_malformed_generated_stamp_rebuilds(self):
        self.build()
        for content in (b'{', b'null', b'[]', b'"text"', b'\xff'):
            with self.subTest(content=content):
                self.stamp().write_bytes(content)
                count = self.compiles
                self.build(); self.build()
                self.assertEqual(self.compiles, count + 1)
                record = json.loads(self.stamp().read_text())
                self.assertEqual(record['schema'], prepare_freetype.CACHE_SCHEMA)
                self.assertEqual(self.compile_calls[-1],
                                 (self.expected_compile(['ordinary-cc']), self.env))

    def test_malformed_stamp_then_compile_failure_can_retry(self):
        self.build()
        self.stamp().write_bytes(b'{')
        self.fail = True
        with self.assertRaises(subprocess.CalledProcessError):
            self.build()
        self.assertFalse(self.stamp().exists())
        self.fail = False
        count = self.compiles
        self.build(); self.build()
        self.assertEqual(self.compiles, count + 1)
        self.assertEqual(json.loads(self.stamp().read_text())['schema'],
                         prepare_freetype.CACHE_SCHEMA)

    def test_stamp_read_io_error_is_not_a_cache_miss(self):
        object_file = self.build()[0]
        old_object, old_stamp = object_file.read_bytes(), self.stamp().read_bytes()
        real_read = Path.read_text
        def denied(path, *args, **kwargs):
            if path == self.stamp():
                raise PermissionError('ordinary fixture read denied')
            return real_read(path, *args, **kwargs)
        with patch.object(Path, 'read_text', denied):
            with self.assertRaisesRegex(PermissionError, 'ordinary fixture read denied'):
                self.build()
        self.assertEqual(self.compiles, 1)
        self.assertEqual(object_file.read_bytes(), old_object)
        self.assertEqual(self.stamp().read_bytes(), old_stamp)

    @unittest.skipUnless(os.name == 'posix', 'requires a POSIX symbolic link fixture')
    def test_stamp_symlink_is_not_read_or_replaced(self):
        compiler = self.native_gcc()
        object_file = self.build(compiler=compiler)[0]
        old_object = object_file.read_bytes()
        other = self.base / 'ordinary-note'
        other.write_bytes(b'not generated cache metadata')
        original_read = Path.read_text
        def guarded_read(path, *args, **kwargs):
            if path == self.stamp() or path == other:
                raise AssertionError('must not read outside generated stamp')
            return original_read(path, *args, **kwargs)
        for env in (self.env, {**self.env, 'CPATH': 'ordinary-fixture'}):
            with self.subTest(cacheable='CPATH' not in env):
                self.stamp().unlink(missing_ok=True)
                self.stamp().symlink_to(other)
                original_link = os.readlink(self.stamp())
                before = self.compiles
                with patch.object(Path, 'read_text', guarded_read):
                    with self.assertRaisesRegex(ValueError, 'symbolic link.*preserved'):
                        self.build(env=env, compiler=compiler)
                self.assertEqual(self.compiles, before)
                self.assertEqual(os.readlink(self.stamp()), original_link)
                self.assertEqual(other.read_bytes(), b'not generated cache metadata')
                self.assertEqual(object_file.read_bytes(), old_object)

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



    def explicit_sdk(self):
        sdk = self.base / 'sdk'
        script = sdk / 'upstream/emscripten/emcc.py'
        script.parent.mkdir(parents=True)
        script.write_bytes(b'ordinary synthetic driver')
        config = sdk / '.emscripten'
        config.write_text('# ordinary fixture A\n')
        interpreter = self.a.parent / 'python3.12'
        interpreter.write_bytes(b'ordinary synthetic Python')
        interpreter.chmod(0o700)
        return [interpreter.name, str(script), '-O2'], config

    def stamp(self):
        return self.out / 'freetype.json'

    def expected_compile(self, compiler):
        return tuple([*compiler, '-DFT2_BUILD_LIBRARY', '-I', str(self.source/'include'),
                      '-c', str(self.source/'example.c'), '-o', str(self.out/'example.o')])

    def test_sdk_compile_flags_change_rebuilds(self):
        compiler, config = self.explicit_sdk()
        a = {**self.env, 'EM_CONFIG': str(config), 'EMCC_CFLAGS': '-DORDINARY_FIXTURE=1'}
        b = {**a, 'EMCC_CFLAGS': '-DORDINARY_FIXTURE=2'}
        self.build(a, compiler); self.build(a, compiler)
        first = json.loads(self.stamp().read_text())['fingerprint']
        self.assertEqual(self.compiles, 1)
        self.build(b, compiler); self.build(b, compiler)
        self.assertEqual(self.compiles, 2)
        final = self.stamp().read_text()
        self.assertNotEqual(first, json.loads(final)['fingerprint'])
        self.assertNotIn('-DORDINARY_FIXTURE', final)
        self.assertEqual(self.compile_calls, [(self.expected_compile(compiler), a),
                                               (self.expected_compile(compiler), b)])
        self.assertEqual(self.version_calls, [(tuple([*compiler,'--version']), env)
                                                for env in (a,a,b,b)])

    def test_sdk_config_contents_change_rebuilds(self):
        compiler, config = self.explicit_sdk()
        env = {**self.env, 'EM_CONFIG': str(config)}
        self.build(env, compiler); self.build(env, compiler)
        old = json.loads(self.stamp().read_text())['fingerprint']
        config.write_text('# ordinary fixture B\n')
        self.build(env, compiler); self.build(env, compiler)
        self.assertEqual(self.compiles, 2)
        final = self.stamp().read_text()
        self.assertNotEqual(old, json.loads(final)['fingerprint'])
        self.assertNotIn('ordinary fixture B', final)
        self.assertEqual(self.compile_calls, [(self.expected_compile(compiler),env)]*2)
        self.assertEqual(self.version_calls, [(tuple([*compiler,'--version']),env)]*4)

    def test_sdk_empty_vs_absent_flags_and_unrelated_env(self):
        compiler, config = self.explicit_sdk()
        a = {**self.env, 'EM_CONFIG': str(config)}
        self.build(a, compiler)
        self.build({**a, 'UNRELATED_FIXTURE':'ignored'}, compiler)
        self.assertEqual(self.compiles, 1)
        b = {**a, 'EMCC_CFLAGS':''}
        self.build(b, compiler); self.build(b, compiler)
        self.assertEqual(self.compiles, 2)

    def test_sdk_unsafe_config_never_reuses_or_saves_stamp(self):
        compiler, config = self.explicit_sdk()
        safe = {**self.env, 'EM_CONFIG': str(config)}
        external = self.base/'external.conf'
        external.write_text('# ordinary unrelated fixture\n')
        original_read = Path.read_bytes
        config_reads = []
        def guarded_read(path):
            if path == config:
                config_reads.append(path)
            if path == external or (path == config and config.is_symlink()):
                raise AssertionError('external config must not be read')
            return original_read(path)
        with patch.object(Path, 'read_bytes', guarded_read):
            for value in (None, '', 'relative.conf', 'INLINE\nSETTING', str(external),
                          str(config) + os.sep, str(config) + os.sep + '.'):
                with self.subTest(value=value):
                    self.build(safe, compiler)
                    self.assertTrue(self.stamp().is_file())
                    before = self.compiles
                    reads = len(config_reads)
                    env = {**self.env}
                    if value is not None:
                        env['EM_CONFIG'] = value
                    self.build(env, compiler); self.build(env, compiler)
                    self.assertEqual(self.compiles, before+2)
                    self.assertEqual(len(config_reads), reads)
                    self.assertFalse(self.stamp().exists())
            self.build(safe, compiler)
            self.assertTrue(self.stamp().is_file())
            config.unlink();config.symlink_to(external)
            before = self.compiles
            self.build(safe, compiler);self.build(safe, compiler)
            self.assertEqual(self.compiles, before+2)
            self.assertFalse(self.stamp().exists())
            config.unlink()
            before = self.compiles
            self.build(safe, compiler);self.build(safe, compiler)
            self.assertEqual(self.compiles, before+2)
            self.assertFalse(self.stamp().exists())

    def test_sdk_explicit_config_overrides_are_not_cached(self):
        compiler, config = self.explicit_sdk()
        safe = {**self.env, 'EM_CONFIG': str(config)}
        external = self.base/'external.conf'
        external.write_text('# ordinary unrelated fixture\n')
        original_read = Path.read_bytes
        def guarded_read(path):
            if path == external:
                raise AssertionError('external config must not be read')
            return original_read(path)
        with patch.object(Path, 'read_bytes', guarded_read):
            for env, command in ((safe,[*compiler,'--em-config',str(external)]),
                                 (safe,[*compiler,'--em-config='+str(external)]),
                                 ({**safe,'EMCC_CFLAGS':'--em-config other.conf'},compiler)):
                self.build(safe, compiler)
                self.assertTrue(self.stamp().is_file())
                count = self.compiles
                self.build(env, command); self.build(env, command)
                self.assertEqual(self.compiles, count+2)
                self.assertFalse(self.stamp().exists())

    def test_sdk_inherited_flags_are_not_merged_with_explicit_environment(self):
        compiler, config = self.explicit_sdk()
        inherited = {**self.env,'EM_CONFIG':str(config),'EMCC_CFLAGS':'-DORDINARY_FIXTURE=1'}
        with patch.dict(os.environ,inherited,clear=True):
            prepare_freetype.objects(self.source,self.out,compiler,env=None,jobs=1)
            self.build({**self.env, 'EM_CONFIG':str(config)},compiler)
        self.assertEqual(self.compiles, 2)
        self.assertIsNone(self.compile_calls[0][1])
        self.assertNotIn('EMCC_CFLAGS',self.compile_calls[1][1])



    def native_gcc(self, canonical_name='x86_64-linux-gnu-gcc-14'):
        gcc=self.a.parent/'gcc'
        real=self.a.parent/canonical_name
        real.write_bytes(b'ordinary synthetic compiler')
        real.chmod(0o700)
        gcc.symlink_to(real)
        return ['gcc']

    @unittest.skipUnless(sys.platform.startswith('linux'),'Linux GCC environment')
    def test_gcc_nonempty_external_search_paths_do_not_cache(self):
        compiler=self.native_gcc()
        for name in ('CPATH','C_INCLUDE_PATH'):
            with self.subTest(name=name):
                self.build(self.env,compiler)
                self.assertTrue(self.stamp().is_file())
                count=self.compiles
                external={**self.env,name:str(self.base/'untracked include')}
                self.build(external,compiler);self.build(external,compiler)
                self.assertEqual(self.compiles,count+2)
                self.assertFalse(self.stamp().exists())
                self.assertEqual(self.compile_calls[-2:],
                                 [(self.expected_compile(compiler),external)]*2)
                self.build({**self.env,name:''},compiler)
                self.assertTrue(self.stamp().is_file())
                self.build(self.env,compiler)
                self.assertEqual(self.compiles,count+3)
                self.build({**self.env,name:os.pathsep},compiler)
                self.assertEqual(self.compiles,count+4)
                self.assertFalse(self.stamp().exists())

    @unittest.skipUnless(sys.platform.startswith('linux'),'Linux GCC environment')
    def test_gcc_external_include_inheritance_and_explicit_environment(self):
        compiler=self.native_gcc()
        inherited={**self.env,'CPATH':'ordinary external include'}
        with patch.dict(os.environ,inherited,clear=True):
            prepare_freetype.objects(self.source,self.out,compiler,env=None,jobs=1)
            prepare_freetype.objects(self.source,self.out,compiler,env=None,jobs=1)
            self.assertEqual(self.compiles,2)
            self.assertFalse(self.stamp().exists())
            self.build(self.env,compiler);self.build(self.env,compiler)
            self.assertEqual(self.compiles,3)
            self.assertTrue(self.stamp().is_file())
        self.assertEqual(self.compile_calls,[(self.expected_compile(compiler),None)]*2+
                         [(self.expected_compile(compiler),self.env)])

    @unittest.skipUnless(sys.platform.startswith('linux'),'Linux GCC environment')
    def test_gcc_unrelated_variables_keep_normal_cache(self):
        compiler=self.native_gcc()
        self.build(self.env,compiler)
        self.build({**self.env,'CPLUS_INCLUDE_PATH':'ordinary not C',
                    'UNRELATED_FIXTURE':'ordinary unrelated'},compiler)
        self.assertEqual(self.compiles,1)
        self.assertTrue(self.stamp().is_file())

    @unittest.skipUnless(sys.platform.startswith('linux'),'Linux GCC environment')
    def test_unrecognized_compiler_wrapper_does_not_claim_gcc_identity(self):
        compiler=self.native_gcc('ordinary-wrapper')
        env={**self.env,'CPATH':'ordinary external include'}
        self.build(env,compiler);self.build(env,compiler)
        self.assertEqual(self.compiles,1)
        self.assertTrue(self.stamp().is_file())

if __name__ == '__main__':
    unittest.main()
