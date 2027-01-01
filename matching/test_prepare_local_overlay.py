"""Synthetic fixtures only; no historical source or binaries."""
import contextlib
import io
import json
from pathlib import Path
import tempfile
import unittest

from prepare_local_overlay import git_blob_sha1, main, prepare_overlay


class OverlayTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.local = self.root / "local"
        self.public = self.root / "public"
        self.dest = self.root / "output"
        self.manifest = self.root / "manifest.json"
        self.local.mkdir()
        self.public.mkdir()

    def put(self, root, name, data):
        path = root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
        return path

    def manifest_for(self, files):
        self.manifest.write_text(json.dumps({
            "base_public_commit": "f" * 40,
            "files": [{"path": name, "blob": git_blob_sha1(data)}
                      for name, data in files],
            "random_registration_header": True,
        }), encoding="utf-8")

    def prepare(self, **opts):
        return prepare_overlay(self.local, self.public, self.manifest,
                               self.dest, **opts)

    def test_git_blob_known(self):
        self.assertEqual(git_blob_sha1(b"hello\n"),
                         "ce013625030ba8dba906f756967f9e9ca394464a")

    def test_match_and_fallback_to_sparse_sources(self):
        a, b, c = "matching/a.cpp", "matching/mod/b.hpp", "matching/c.py"
        self.put(self.local, a, b"a")
        wrong = self.put(self.local, b, b"wrong")
        self.put(self.public, b, b"b")
        self.put(self.public, c, b"c")
        self.put(self.local, "matching/private.toml", b"not copied")
        self.put(self.local, "tools/extra.py", b"not copied")
        self.put(self.public, "matching/not-listed.hpp", b"not copied")
        self.manifest_for([(a, b"a"), (b, b"b"), (c, b"c")])
        self.assertEqual(self.prepare(expected_count=3),
            {"verified": 3, "from_local": 1, "from_public": 2})
        self.assertEqual(wrong.read_bytes(), b"wrong")
        files = {str(p.relative_to(self.dest)) for p in self.dest.rglob("*") if p.is_file()}
        self.assertEqual(files, {a, b, c})
        self.assertEqual((self.dest / b).read_bytes(), b"b")

    def test_mismatched_public_rejected_without_output(self):
        p = "matching/file.c"
        self.put(self.local, p, b"wrong local")
        self.put(self.public, p, b"wrong public")
        self.manifest_for([(p, b"right")])
        with self.assertRaises(ValueError):
            self.prepare()
        self.assertFalse(self.dest.exists())

    def test_missing_both_rejected_without_output(self):
        self.manifest_for([("matching/missing.py", b"x")])
        with self.assertRaises(ValueError):
            self.prepare()
        self.assertFalse(self.dest.exists())

    def test_preexisting_destination_never_modified(self):
        old = self.put(self.dest, "existing", b"preserve")
        self.manifest_for([("matching/a.cpp", b"x")])
        with self.assertRaises(FileExistsError):
            self.prepare()
        self.assertEqual(old.read_bytes(), b"preserve")

    def test_count_optional_and_explicit(self):
        p = "matching/a.cpp"
        self.put(self.local, p, b"x")
        self.manifest_for([(p, b"x")])
        with self.assertRaises(ValueError):
            self.prepare(expected_count=2)
        self.assertFalse(self.dest.exists())
        self.assertEqual(self.prepare()["verified"], 1)

    def test_path_rejections(self):
        for p in ("../outside.cpp", "/matching/a.cpp", "matching/../a.cpp",
                  "matching//a.cpp", "matching/./a.cpp", "tools/a.py",
                  "matching/config.toml", "matching/a.EXE", "matching/.hidden.py",
                  "matching\\other.py"):
            with self.subTest(path=p):
                self.manifest_for([(p, b"x")])
                with self.assertRaises(ValueError):
                    self.prepare()
                self.assertFalse(self.dest.exists())

    def test_duplicate_and_case_collision(self):
        for pair in (("matching/a.cpp", "matching/a.cpp"),
                     ("matching/a.cpp", "matching/A.cpp")):
            self.manifest_for([(pair[0], b"x"), (pair[1], b"x")])
            with self.assertRaises(ValueError):
                self.prepare()
        self.assertFalse(self.dest.exists())

    def test_manifest_file_parent_collision_rejected(self):
        self.manifest_for([("matching/a.cpp", b"x"), ("matching/a.cpp/b.py", b"x")])
        with self.assertRaises(ValueError):
            self.prepare()
        self.assertFalse(self.dest.exists())

    def test_overlapping_source_roots_rejected(self):
        nested = self.local / "snap"
        nested.mkdir()
        self.public = nested
        self.manifest_for([("matching/a.cpp", b"x")])
        with self.assertRaises(ValueError):
            self.prepare()
        self.assertFalse(self.dest.exists())

    def test_bad_hash_or_duplicate_json_key(self):
        for raw in (
            '{"base_public_commit":"bad","files":[],"random_registration_header":true}',
            '{"base_public_commit":"' + 'f' * 40 + '","files":[{"path":"matching/a.cpp","blob":"bad"}],"random_registration_header":true}',
            '{"base_public_commit":"' + 'f' * 40 + '","files":[],"files":[],"random_registration_header":true}',
            '{"files":{},"random_registration_header":true}',
        ):
            self.manifest.write_text(raw, encoding="utf-8")
            with self.subTest(raw=raw), self.assertRaises(ValueError):
                self.prepare()
        self.assertFalse(self.dest.exists())

    def test_local_symlink_is_rejected_even_if_public_is_right(self):
        path = "matching/a.cpp"
        safe = self.put(self.public, path, b"x")
        (self.local / "matching").mkdir()
        (self.local / path).symlink_to(safe)
        self.manifest_for([(path, b"x")])
        with self.assertRaises(ValueError):
            self.prepare()
        self.assertFalse(self.dest.exists())

    def test_public_directory_symlink_is_rejected(self):
        path = "matching/nested/a.cpp"
        data = self.put(self.root, "elsewhere/a.cpp", b"x")
        (self.public / "matching").mkdir()
        (self.public / "matching/nested").symlink_to(data.parent, target_is_directory=True)
        self.manifest_for([(path, b"x")])
        with self.assertRaises(ValueError):
            self.prepare()
        self.assertFalse(self.dest.exists())

    def test_manifest_symlink_rejected(self):
        self.manifest_for([("matching/a.cpp", b"x")])
        real = self.root / "real.json"
        self.manifest.rename(real)
        self.manifest.symlink_to(real)
        with self.assertRaises(ValueError):
            self.prepare()

    def test_destination_inside_source_rejected(self):
        self.dest = self.local / "subtree"
        self.manifest_for([("matching/a.cpp", b"x")])
        with self.assertRaises(ValueError):
            self.prepare()
        self.assertFalse(self.dest.exists())

    def test_cli_entry_point(self):
        path = "matching/a.cpp"
        self.put(self.local, path, b"x")
        self.manifest_for([(path, b"x")])
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            code = main(["--local-root", str(self.local), "--public-root", str(self.public),
                         "--manifest", str(self.manifest), "--destination", str(self.dest),
                         "--expected-count", "1"])
        self.assertEqual(code, 0)
        self.assertEqual(json.loads(out.getvalue())["verified"], 1)


if __name__ == "__main__":
    unittest.main()
