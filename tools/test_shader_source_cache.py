#!/usr/bin/env python3
"""Source identity tests using only small self-authored text archives."""
import hashlib
import io
import os
from pathlib import Path
import shutil
import stat
import tarfile
import tempfile
import unittest
from unittest.mock import patch

import build_web_shaders as shaders


class ShaderSourceCacheTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name) / 'cache with space and ordinary text'
        self.root.mkdir()
        self.directory = self.root / 'demo-r'
        self.archive = self.root / 'demo.tar.gz'
        self.write_archive(self.archive)

    def write_archive(self, archive, name='demo-r', root_file=False, with_link=False, long_file=()):
        def add_dir(tar, path):
            info = tarfile.TarInfo(path)
            info.type = tarfile.DIRTYPE;info.mode = 0o755
            tar.addfile(info)
        def add_file(tar, path, value, mode=0o644):
            info = tarfile.TarInfo(path)
            info.mode = mode;info.size = len(value)
            tar.addfile(info,io.BytesIO(value))
        with tarfile.open(archive,'w:gz') as tar:
            if root_file:
                add_file(tar,name,b'not a directory')
                return
            for path in (name,name+'/src',name+'/empty'):
                add_dir(tar,path)
            add_file(tar,name+'/src/a.c',b'ordinary text A\n')
            add_file(tar,name+'/LICENSE',b'ordinary license\n')
            add_file(tar,name+'/helper.sh',b'ordinary executable text\n',0o755)
            if long_file:
                for depth in range(1,len(long_file)):
                    add_dir(tar,'/'.join((name,*long_file[:depth])))
                add_file(tar,'/'.join((name,*long_file)),b'ordinary text A\n')
            if with_link:
                info = tarfile.TarInfo(name+'/alias')
                info.type = tarfile.SYMTYPE;info.linkname = 'src/a.c'
                tar.addfile(info)

    def prepare(self, archive=None):
        return shaders.ensure_source_directory(archive or self.archive,self.directory)

    def snapshot(self):
        entries={}
        for path in [self.directory,*sorted(self.directory.rglob('*'))]:
            info=path.lstat()
            if path.is_symlink():
                value=os.readlink(path)
            elif stat.S_ISREG(info.st_mode):
                value=path.read_bytes()
            else:
                value=None
            entries[path.relative_to(self.directory).as_posix()]=(info.st_mode,info.st_mtime_ns,value)
        return entries

    def assert_no_staging(self):
        self.assertTrue(all(not p.is_dir() or p==self.directory for p in self.root.iterdir()))

    @unittest.skipUnless(os.name=='nt','Windows extended-path fixture')
    def test_windows_long_path_cache(self):
        parts=tuple(f'directory_{i:02d}_'+('x'*38) for i in range(7))+('ordinary.txt',)
        self.write_archive(self.archive,long_file=parts)
        archive_digest=hashlib.sha256(self.archive.read_bytes()).hexdigest()
        self.assertGreater(len(str(self.directory.joinpath(*parts))),260)
        prefix='\\\\?\\'
        absolute=str(self.root.resolve())
        if absolute.startswith(prefix):
            expected_root=Path(absolute)
        elif absolute.startswith('\\\\'):
            expected_root=Path(prefix+'UNC\\'+absolute[2:])
        else:
            expected_root=Path(prefix+absolute)
        self.addCleanup(shutil.rmtree,expected_root)
        self.assertEqual(str(shaders.extraction_root_for(self.root)),str(expected_root))
        leaf=expected_root.joinpath(self.directory.name,*parts)
        relative='/'.join(parts)
        archived_name=self.directory.name+'/'+relative
        observations=[]
        real_filter=shaders.windows_tar_member
        def observe(member,destination):
            is_leaf=member.name==archived_name
            checked=real_filter(member,destination)
            if is_leaf:
                observations.append((Path(destination),None if checked is None else checked.name))
            return checked
        def assert_observation(number):
            self.assertEqual(len(observations),number)
            staging,checked_name=observations[-1]
            self.assertTrue(str(staging).startswith(prefix))
            self.assertEqual(staging.parent,expected_root)
            self.assertEqual(checked_name,archived_name.replace('/','\\'))
            self.assertFalse(staging.exists())
        with patch.object(shaders,'windows_tar_member',new=observe):
            self.assertEqual(self.prepare(),self.directory)
            assert_observation(1)
            self.assertEqual(leaf.read_bytes(),b'ordinary text A\n')
            os.utime(leaf,(1234567890,1234567890))
            before=leaf.stat().st_mtime_ns
            self.assertEqual(self.prepare(),self.directory)
            assert_observation(2)
            self.assertEqual(leaf.read_bytes(),b'ordinary text A\n')
            self.assertEqual(leaf.stat().st_mtime_ns,before)
            leaf.write_bytes(b'ordinary text B\n')
            before=leaf.stat().st_mtime_ns
            with self.assertRaises(ValueError) as rejected:
                self.prepare()
            assert_observation(3)
            self.assertIn(relative,str(rejected.exception))
            self.assertEqual(leaf.read_bytes(),b'ordinary text B\n')
            self.assertEqual(leaf.stat().st_mtime_ns,before)
        self.assertEqual(hashlib.sha256(self.archive.read_bytes()).hexdigest(),archive_digest)
        self.assert_no_staging()

    def test_existing_directory_was_accepted_by_previous_skip_order(self):
        # Reproduce only the previous 'is_dir -> skip extraction' rule.
        self.prepare()
        file=self.directory/'src/a.c'
        file.write_bytes(b'ordinary text B\n')
        if not self.directory.is_dir():
            self.fail('legacy condition would have extracted')
        self.assertEqual(file.read_bytes(),b'ordinary text B\n')
        with self.assertRaisesRegex(ValueError,'src/a.c'):
            self.prepare()

    def test_fresh_and_equal_cache_reuse(self):
        self.assertEqual(self.prepare(),self.directory)
        self.assertEqual((self.directory/'src/a.c').read_bytes(),b'ordinary text A\n')
        self.assertTrue((self.directory/'empty').is_dir())
        self.assertFalse(list((self.directory/'empty').iterdir()))
        before=self.snapshot()
        self.assertEqual(self.prepare(),self.directory)
        self.assertEqual(self.snapshot(),before)
        self.assert_no_staging()

    def test_timestamp_change_is_not_source_drift(self):
        self.prepare()
        path=self.directory/'src/a.c'
        os.utime(path,(1234567890,1234567890))
        before=self.snapshot()
        self.prepare()
        self.assertEqual(self.snapshot(),before)


    @unittest.skipUnless(os.name=='posix','POSIX permission fixture')
    def test_directory_permissions_and_non_execute_file_mode_are_not_identity(self):
        self.prepare()
        (self.directory/'empty').chmod(0o700)
        (self.directory/'LICENSE').chmod(0o600)
        before=self.snapshot()
        self.prepare()
        self.assertEqual(self.snapshot(),before)

    def drift(self, mutate, marker):
        self.prepare()
        mutate(self.directory)
        before=self.snapshot()
        digest=hashlib.sha256(self.archive.read_bytes()).hexdigest()
        with self.assertRaisesRegex(ValueError,marker):
            self.prepare()
        self.assertEqual(self.snapshot(),before)
        self.assertEqual(hashlib.sha256(self.archive.read_bytes()).hexdigest(),digest)
        self.assert_no_staging()

    def test_changed_file(self):
        self.drift(lambda d:(d/'src/a.c').write_bytes(b'ordinary text B\n'),'src/a.c')

    def test_extra_file(self):
        self.drift(lambda d:(d/'extra').write_text('ordinary extra'),'extra')

    def test_missing_file(self):
        self.drift(lambda d:(d/'LICENSE').unlink(),'LICENSE')

    def test_missing_empty_directory(self):
        self.drift(lambda d:(d/'empty').rmdir(),'empty')

    def test_type_change(self):
        def change(d):
            path=d/'empty'
            path.rmdir()
            path.write_text('ordinary file')
        self.drift(change,'empty')

    @unittest.skipUnless(os.name=='posix','POSIX mode identity')
    def test_permission_change(self):
        self.drift(lambda d:(d/'helper.sh').chmod(0o644),'helper.sh')

    @unittest.skipUnless(os.name=='posix','POSIX symbolic-link fixture')
    def test_symbolic_link_text_change_does_not_follow_target(self):
        self.write_archive(self.archive,with_link=True)
        outside=self.root/'outside.txt'
        outside.write_text('unrelated ordinary text')
        self.prepare()
        before_clean=self.snapshot()
        self.prepare()
        self.assertEqual(self.snapshot(),before_clean)
        alias=self.directory/'alias'
        alias.unlink();alias.symlink_to('../outside.txt')
        before=self.snapshot()
        real_open=Path.open
        def guarded_open(path,*args,**kwargs):
            if path==alias or path==outside:
                raise AssertionError('must not follow the cache link')
            return real_open(path,*args,**kwargs)
        with patch.object(Path,'open',guarded_open):
            with self.assertRaisesRegex(ValueError,'alias'):
                self.prepare()
        self.assertEqual(self.snapshot(),before)
        self.assertEqual(outside.read_text(),'unrelated ordinary text')
        outside.unlink()
        self.assert_no_staging()


    @unittest.skipUnless(os.name=='posix','POSIX symbolic-link fixture')
    def test_directory_link_is_not_accepted_even_with_matching_contents(self):
        self.prepare()
        outside=self.root/'other-directory'
        outside.mkdir()
        (outside/'a.c').write_bytes((self.directory/'src/a.c').read_bytes())
        (self.directory/'src/a.c').unlink()
        (self.directory/'src').rmdir()
        (self.directory/'src').symlink_to(outside,target_is_directory=True)
        before=self.snapshot()
        real_open=Path.open
        def guarded_open(path,*args,**kwargs):
            if path==self.directory/'src/a.c' or path==outside/'a.c':
                raise AssertionError('must not follow a linked cache directory')
            return real_open(path,*args,**kwargs)
        with patch.object(Path,'open',guarded_open):
            with self.assertRaisesRegex(ValueError,'src'):
                self.prepare()
        self.assertEqual(self.snapshot(),before)
        self.assertEqual((outside/'a.c').read_bytes(),b'ordinary text A\n')


    @unittest.skipUnless(os.name=='posix','POSIX symbolic-link fixture')
    def test_relative_link_spelling_changes_are_not_normalized(self):
        self.write_archive(self.archive,with_link=True)
        self.prepare()
        alias=self.directory/'alias'
        for replacement in ('./src/a.c','src/a.c/'):
            with self.subTest(replacement=replacement):
                alias.unlink()
                alias.symlink_to(replacement)
                self.assertEqual(os.readlink(alias),replacement)
                before=self.snapshot()
                digest=hashlib.sha256(self.archive.read_bytes()).hexdigest()
                with self.assertRaisesRegex(ValueError,'alias'):
                    self.prepare()
                self.assertEqual(os.readlink(alias),replacement)
                self.assertEqual(self.snapshot(),before)
                self.assertEqual(hashlib.sha256(self.archive.read_bytes()).hexdigest(),digest)

    def test_existing_non_directory_cache_is_not_overwritten(self):
        self.directory.write_text('ordinary sentinel')
        with self.assertRaisesRegex(ValueError,'Invalid shader source directory'):
            self.prepare()
        self.assertEqual(self.directory.read_text(),'ordinary sentinel')

    @unittest.skipUnless(os.name=='posix','POSIX symbolic-link fixture')
    def test_existing_linked_cache_is_not_followed(self):
        outside=self.root/'outside'
        outside.mkdir()
        (outside/'sentinel').write_text('unrelated ordinary text')
        for target in (outside,self.root/'missing'):
            self.directory.symlink_to(target,target_is_directory=True)
            with self.assertRaisesRegex(ValueError,'Invalid shader source directory'):
                self.prepare()
            self.assertEqual(self.directory.readlink(),target)
            self.directory.unlink()
        self.assertEqual((outside/'sentinel').read_text(),'unrelated ordinary text')

    def test_bad_reference_preserves_existing_cache(self):
        self.prepare()
        before=self.snapshot()
        for name,root_file in (('other-r',False),('demo-r',True)):
            with self.subTest(name=name,root_file=root_file):
                bad=self.root/'bad.tar.gz'
                self.write_archive(bad,name,root_file)
                with self.assertRaises(ValueError):
                    self.prepare(bad)
                self.assertEqual(self.snapshot(),before)
                self.assert_no_staging()


if __name__=='__main__':
    unittest.main()
