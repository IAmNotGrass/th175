#!/usr/bin/env python3
"""Publish self-authored text fixtures, never actual shader tools."""
import json
from pathlib import Path
import shutil
import tempfile
import unittest
from unittest.mock import patch

import build_web_shaders as shaders


class ToolPublicationTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.base = Path(temp.name)
        self.target = self.base / 'new-tools'
        self.target.mkdir()
        self.output = self.base / 'output'
        (self.output / 'licenses').mkdir(parents=True)
        self.names = [f'{stem}.{ext}' for stem in ('shader-compiler','shader-compiler-node')
                      for ext in ('mjs','wasm')]
        self.dependencies = ('glslang','spirv-tools','spirv-headers','spirv-cross')
        self.dirs = [self.base / name for name in self.dependencies]
        self.sources = []
        for name in self.names:
            source = self.target / name
            source.write_text('new ordinary text ' + name)
            (self.output / name).write_text('old ordinary text ' + name)
            self.sources.append((source, Path(name)))
        for index, (name, directory) in enumerate(zip(self.dependencies, self.dirs)):
            directory.mkdir()
            license_file = directory / ('LICENSE.txt' if index == 0 else 'LICENSE')
            license_file.write_text('new ordinary license ' + name)
            relative = Path('licenses') / (name+'.txt')
            (self.output / relative).write_text('old ordinary license ' + name)
            self.sources.append((license_file, relative))
        self.marker = self.output / 'shader-tools.json'
        self.marker.write_text('{"old": true}\n')
        (self.output / 'unrelated.txt').write_text('leave unrelated output alone')
        (self.output / 'licenses' / 'other.txt').write_text('leave other notice alone')
        self.metadata = {'wasmBytes': (self.target / 'shader-compiler.wasm').stat().st_size,
                         'ordinary': True}

    def snapshot(self):
        return {p.relative_to(self.output).as_posix():p.read_bytes()
                for p in self.output.rglob('*') if p.is_file() and not p.is_symlink()}

    def publish(self):
        shaders.publish_tools(self.target, self.output, self.dirs, self.metadata)

    def test_old_sequence_leaves_stale_completion_after_missing_license(self):
        # Reproduce the previous overlay ordering with only self-authored text.
        original = self.snapshot()
        missing = self.sources[-1][0]
        missing.unlink()
        with self.assertRaises(FileNotFoundError):
            for source, relative in self.sources:
                shutil.copyfile(source, self.output / relative)
        self.assertEqual(self.marker.read_bytes(), original['shader-tools.json'])
        self.assertNotEqual(self.snapshot()['shader-compiler.mjs'], original['shader-compiler.mjs'])

    def test_any_missing_or_empty_required_file_preserves_old_output(self):
        original = self.snapshot()
        for source, _ in self.sources:
            value = source.read_bytes()
            for mode in ('missing', 'empty'):
                with self.subTest(source=source.name, mode=mode):
                    if mode == 'missing':
                        source.unlink()
                    else:
                        source.write_bytes(b'')
                    with self.assertRaisesRegex(ValueError, 'missing/empty'):
                        self.publish()
                    self.assertEqual(self.snapshot(), original)
                    source.write_bytes(value)

    def test_staging_failure_preserves_old_output(self):
        original = self.snapshot()
        real_copy = shutil.copyfile
        count = 0
        def broken_copy(*args, **kwargs):
            nonlocal count
            count += 1
            if count == 3:
                raise OSError('fixture staging failure')
            return real_copy(*args, **kwargs)
        with patch.object(shaders.shutil, 'copyfile', side_effect=broken_copy):
            with self.assertRaisesRegex(OSError, 'fixture staging failure'):
                self.publish()
        self.assertEqual(self.snapshot(), original)

    def test_publish_interruption_removes_old_marker(self):
        real_replace = Path.replace
        calls = []
        def broken_replace(path, destination):
            calls.append(Path(destination))
            if len(calls) == 3:
                raise OSError('fixture publish failure')
            return real_replace(path, destination)
        with patch.object(Path, 'replace', broken_replace):
            with self.assertRaisesRegex(OSError, 'fixture publish failure'):
                self.publish()
        self.assertFalse(self.marker.exists())
        self.assertEqual((self.output/'unrelated.txt').read_text(), 'leave unrelated output alone')
        self.assertEqual(len(calls), 3)

    def test_success_publishes_completion_last(self):
        real_replace = Path.replace
        calls = []
        def record_replace(path, destination):
            calls.append(Path(destination))
            return real_replace(path, destination)
        with patch.object(Path, 'replace', record_replace):
            self.publish()
        self.assertEqual(calls[-1], self.marker)
        self.assertEqual(len(calls), 9)
        self.assertEqual(json.loads(self.marker.read_text()), self.metadata)
        for source, relative in self.sources:
            self.assertEqual((self.output/relative).read_bytes(), source.read_bytes())
        self.assertEqual((self.output/'unrelated.txt').read_text(), 'leave unrelated output alone')
        self.assertEqual((self.output/'licenses/other.txt').read_text(), 'leave other notice alone')

    def test_output_symlink_is_rejected_without_external_writes(self):
        outside = self.base / 'outside'
        outside.mkdir()
        (outside / 'sentinel').write_text('unchanged')
        licenses = self.output / 'licenses'
        shutil.rmtree(licenses)
        licenses.symlink_to(outside, target_is_directory=True)
        with self.assertRaisesRegex(ValueError, 'Invalid shader tool output directory'):
            self.publish()
        self.assertEqual(list(outside.iterdir()), [outside/'sentinel'])
        self.assertEqual((outside/'sentinel').read_text(), 'unchanged')
        self.assertEqual(json.loads(self.marker.read_text()), {'old':True})

    def test_metadata_size_mismatch_keeps_old_completion(self):
        original = self.snapshot()
        self.metadata['wasmBytes'] += 1
        with self.assertRaisesRegex(ValueError, 'size changed'):
            self.publish()
        self.assertEqual(self.snapshot(), original)



    def test_partial_dependency_set_keeps_old_completion(self):
        original = self.snapshot()
        with self.assertRaisesRegex(ValueError, 'requires four dependency directories'):
            shaders.publish_tools(self.target, self.output, self.dirs[:-1], self.metadata)
        self.assertEqual(self.snapshot(), original)

    def test_source_symlink_is_not_accepted_as_a_license(self):
        original = self.snapshot()
        outside = self.base / 'outside-license'
        outside.write_text('unrelated ordinary text')
        source = self.sources[-1][0]
        source.unlink()
        source.symlink_to(outside)
        real_copy = shutil.copyfile
        def guarded_copy(src,dst,*args,**kwargs):
            if Path(src) == source:
                raise AssertionError('unexpected symlink license copy')
            return real_copy(src,dst,*args,**kwargs)
        with patch.object(shaders.shutil, 'copyfile', side_effect=guarded_copy):
            with self.assertRaisesRegex(ValueError, 'missing/empty'):
                self.publish()
        self.assertEqual(self.snapshot(), original)
        self.assertEqual(outside.read_text(), 'unrelated ordinary text')


    def test_empty_staged_copy_never_replaces_complete_output(self):
        original = self.snapshot()
        real_copy = shutil.copyfile
        for source, _ in (self.sources[2], self.sources[-1]):
            with self.subTest(source=source.name):
                def copy_now_empty(src,dst,*args,**kwargs):
                    if Path(src) == source:
                        Path(dst).write_bytes(b'')
                        return dst
                    return real_copy(src,dst,*args,**kwargs)
                with patch.object(shaders.shutil, 'copyfile', side_effect=copy_now_empty):
                    with self.assertRaisesRegex(ValueError, 'Staged shader tool output or license missing/empty'):
                        self.publish()
                self.assertEqual(self.snapshot(), original)


if __name__ == '__main__':
    unittest.main()
