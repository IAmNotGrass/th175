#!/usr/bin/env python3
"""Offline tests for the independent Squirrel release-archive checksum."""
import hashlib
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import check_squirrel_upstream


class UpstreamArchiveTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.archive = Path(directory.name) / 'example.tar.gz'
        self.original = b'ordinary synthetic archive bytes'
        self.archive.write_bytes(self.original)
        self.expected = hashlib.sha256(self.original).hexdigest()
        patcher = patch.object(check_squirrel_upstream, 'UPSTREAM_SHA256', self.expected)
        patcher.start()
        self.addCleanup(patcher.stop)

    def test_matching_archive_is_not_modified(self):
        before = self.archive.stat().st_mtime_ns
        self.assertEqual(check_squirrel_upstream.verify_archive(self.archive), self.expected)
        self.assertEqual(self.archive.read_bytes(), self.original)
        self.assertEqual(self.archive.stat().st_mtime_ns, before)

    def test_changed_archive_is_rejected_and_preserved(self):
        changed = self.original[:-1] + b'!'
        self.archive.write_bytes(changed)
        with self.assertRaisesRegex(ValueError, 'SHA-256 mismatch'):
            check_squirrel_upstream.verify_archive(self.archive)
        self.assertEqual(self.archive.read_bytes(), changed)

    def test_missing_archive_is_not_created(self):
        self.archive.unlink()
        with self.assertRaises(FileNotFoundError):
            check_squirrel_upstream.verify_archive(self.archive)
        self.assertFalse(self.archive.exists())


if __name__ == '__main__':
    unittest.main()
