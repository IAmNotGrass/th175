"""Offline tests. All images are synthetic, no installed game required."""
from hashlib import sha256
import json
from pathlib import Path
from struct import pack_into
import subprocess
import sys
import tempfile
import unittest

import project


def fixture():
    data = bytearray(1024)
    data[:2] = b"MZ"
    pack_into("<I", data, 60, 128)
    pack_into("<4sHH12xH", data, 128, b"PE\0\0", 0x14c, 1, 224)
    pack_into("<H", data, 152, 0x10b)
    pack_into("<I", data, 212, 512)
    pack_into("<8sIIII12xI", data, 376, b".text", 4, 4096, 512, 512, 0x60000020)
    data[512:516] = b"abcd"
    return bytes(data)


class Checks(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.script = self.root / "matching" / "project.py"
        self.script.parent.mkdir()
        self.script.write_bytes(Path(project.__file__).read_bytes())
        self.a = self.root / "left.exe"
        self.b = self.root / "right.exe"
        self.a.write_bytes(fixture())
        self.b.write_bytes(fixture())

    def call(self, expected, *args):
        result = subprocess.run([sys.executable, "-I", self.script, *args],
                                text=True, capture_output=True)
        self.assertEqual(result.returncode, expected, result)
        if expected == 2:
            self.assertNotIn("Traceback", result.stderr)
            self.assertIn("invalid input", result.stderr)
            return result.stderr
        else:
            return json.loads(result.stdout)

    def test_equal_unverified_inputs(self):
        report = self.call(0, "compare", self.a, self.b)
        self.assertTrue(report["identical"])
        self.assertEqual(report["kind"], "unverified-pair")

    def test_pinned_reference_rejects_unrelated_build(self):
        pin = sha256(fixture()).hexdigest()
        self.script.with_name("project.toml").write_text(
            f"[reference]\npath={json.dumps(str(self.a))}\nsize={len(fixture())}\n"
            f"sha256={json.dumps(pin)}\nsteam_build='synthetic'\n")
        verified = self.call(0, "verify")
        self.assertEqual((verified["kind"], verified["sha256"]), ("reference", pin))
        unchanged = self.call(0, "check-exe", self.b)
        self.assertEqual((unchanged["kind"], unchanged["identical"]), ("whole-file", True))
        self.a.write_bytes(fixture()[:-1] + b"x")
        rejected = self.call(2, "check-exe", self.b, "--original", self.a)
        self.assertIn("reference differs from pinned build synthetic", rejected)

    def test_reference_operations_fail_without_configuration(self):
        self.assertFalse(self.script.with_name("project.toml").exists())
        error = self.call(2, "check-exe", self.b, "--original", self.a)
        self.assertIn("project.toml", error)

    def test_raw_section_padding_counts(self):
        self.b.write_bytes(fixture()[:-1] + b"x")
        diff = self.call(1, "compare", self.a, self.b)
        self.assertEqual(diff["first_offset"], 1023)
        self.assertEqual(diff["sections"][0]["first_relative_offset"], 511)

    def test_header_timestamp_counts(self):
        b = bytearray(fixture())
        b[136] ^= 1
        result = project.compare(fixture(), b)
        self.assertEqual(result["reference_region"], "headers")
        self.assertEqual(result["sections"][0]["status"], "same-raw")
        self.assertFalse(result["identical"])

    def test_trailing_bytes_and_length_count(self):
        diff = project.compare(fixture() + b"A", fixture() + b"B")
        self.assertEqual(diff["reference_region"], "trailing")
        self.assertEqual(diff["first_offset"], 1024)
        shorter = project.compare(fixture() + b"A", fixture())
        self.assertEqual(shorter["candidate_region"], "EOF")
        self.assertFalse(shorter["identical"])

    def test_bad_headers_and_truncated_sections(self):
        for n in (0, 63, 128, 152, 375, 415, 1023):
            with self.subTest(length=n), self.assertRaises(ValueError):
                project.inspect(fixture()[:n])
        self.b.write_bytes(b"")
        self.call(2, "compare", self.a, self.b)

    def test_overlap_rejected(self):
        b = bytearray(fixture())
        pack_into("<H", b, 134, 2)
        b[416:456] = b[376:416]
        with self.assertRaisesRegex(ValueError, "overlapping"):
            project.inspect(b)

    def test_inventory_is_not_a_match(self):
        names = ["sample.avs"]
        self.assertEqual(project.inventory(self.root, names)["missing"], names)
        (self.root / "12340000_sample.avs").write_bytes(fixture())
        result = project.inventory(self.root, names)
        self.assertTrue(result["complete"])
        self.assertEqual(result["kind"], "mapped-diagnostics")
        (self.root / "80000000_sample.avs").write_bytes(fixture())
        with self.assertRaisesRegex(ValueError, "ambiguous"):
            project.inventory(self.root, names)

    def test_inventory_does_not_silently_accept_extra_inputs(self):
        for name in ["one", "two"]:
            (self.root / f"00000000_{name}.avs").write_bytes(fixture())
        result = project.inventory(self.root, ["one.avs"])
        self.assertEqual(result["extra"], ["two.avs"])
        self.assertFalse(result["complete"])


if __name__ == "__main__":
    unittest.main()
