"""Offline tests of debug COFF flag binding and mapped jump destinations."""
from pathlib import Path
from struct import pack, pack_into
from tempfile import TemporaryDirectory
import unittest
import tomllib
from unittest.mock import patch

from jmcprobe import bind_flag, debug_directory, destination, merge_unit, unit_targets
from functions import registry


def debug_object():
    name = b"__01234567_model@cpp\0"
    header = pack("<HHIIIHH", 0x14c, 1, 0, 61, 1, 0, 0)
    section = pack("<8sIIIIIIHHI", b".msvcjmc", 0, 0, 1, 60, 0, 0, 0, 0, 0xc0100040)
    symbol = pack("<IIIhHBB", 0, 4, 0, 1, 0, 3, 0)
    return bytearray(header + section + b"\x01" + symbol + pack("<I", len(name) + 4) + name)


class DebugProbeTests(unittest.TestCase):
    def test_flag_must_be_the_local_initialized_single_byte(self):
        rows = {"jmc_flag": dict(kind="external", rva=1)}
        obj = debug_object()
        layout, name = bind_flag(obj, rows, b"\0\1", (1, 2))
        self.assertEqual(name, "__01234567_model@cpp")
        self.assertEqual(layout[name]["rva"], 1)
        self.assertIn("jmc_flag", rows)
        for offset in (20, 36, 60, 77, 85):
            with self.subTest(offset=offset), self.assertRaises(ValueError):
                bad = obj.copy()
                bad[offset] ^= 0x20
                bind_flag(bad, rows, b"\0\1", (1, 2))

    def test_mapped_flag_must_be_set_in_the_expected_section(self):
        rows = {"jmc_flag": dict(kind="external", rva=1)}
        for data, bounds in [(b"\1\0", (1, 2)), (b"\0\1", (0, 1))]:
            with self.assertRaises(ValueError):
                bind_flag(debug_object(), rows, data, bounds)

    def test_thunk_requires_a_complete_near_jump_and_in_image_target(self):
        image = bytearray(16)
        pack_into("<Bi", image, 4, 0xe9, -7)
        self.assertEqual(destination(image, 4), 2)
        for rva in (-1, 0, 12):
            with self.assertRaises(ValueError):
                destination(image, rva)
        pack_into("<i", image, 5, 7)
        with self.assertRaises(ValueError):
            destination(image, 4)

    def test_debug_compilation_is_exclusive_and_starts_clean(self):
        with TemporaryDirectory() as root:
            work = Path(root)
            with debug_directory(work) as first:
                path = first / "model.cpp"
                path.write_bytes(b"source")
                with self.assertRaises(FileExistsError), debug_directory(work):
                    self.fail("occupied directory was reused")
                self.assertEqual(path.read_bytes(), b"source")
            with debug_directory(work) as second:
                self.assertEqual(first, second)
                self.assertFalse(path.exists())
            self.assertFalse(list(work.iterdir()))

    def test_unit_overlap_fails_even_for_different_names_or_failed_matches(self):
        original = {"results": [dict(rva="0x40", size=10, kind="plugin")]}
        for start in (0x3f, 0x40, 0x49):
            other = {"results": [dict(rva=hex(start), size=5, kind="plugin")], "passed": False}
            with self.assertRaisesRegex(ValueError, "overlapping"):
                merge_unit(original, other, "second")
        self.assertEqual(len(original["results"]), 1)

    def test_cookie_and_debugger_calls_have_distinct_roles(self):
        flag = "__01234567_model@cpp"
        rows = {"jmc_flag": dict(kind="external", rva=1), "code": dict(kind="plugin")}
        refs = [(2, "___security_cookie", 6), (10, flag, 6),
                (15, "@__CheckForDebuggerJustMyCode@4", 20),
                (30, "@__security_check_cookie@4", 20), (38, "__RTC_CheckEsp", 20)]

        def stub(obj, *, jmc_flags):
            jmc_flags.append(flag)
            return {"code": (b"", refs, True)}, {}

        with patch("jmcprobe.read_object", stub):
            bind_flag(None, rows, b"\0\1", (1, 2))
            for i in range(len(refs)):
                prior = refs[i]
                refs[i] = (prior[0], "other", prior[2])
                with self.assertRaises(ValueError):
                    bind_flag(None, rows, b"\0\1", (1, 2))
                refs[i] = prior

    def test_all_debug_registry_contributions_are_disjoint(self):
        directory = Path(__file__).resolve().parent / "fileparser_sq"
        cfg = tomllib.loads((directory / "module.toml").read_text())
        targets = {int(k, 0): v for k, v in cfg["debug_thunks"].items()}
        used, spans = set(), []
        for name in ["symbols", *cfg["debug_units"]]:
            rows = registry((directory / (name + ".csv")).read_text().splitlines(), 0x120000)
            self.assertEqual(rows["jmc_flag"]["kind"], "external")
            if name != "symbols":
                self.assertTrue((directory / (name + ".cpp")).is_file())
                calls = unit_targets(rows, targets, used)
                self.assertIn("__RTC_CheckEsp", calls)
            spans.extend((r["rva"], r["rva"] + r["size"]) for r in rows.values() if r["size"])
        for group in ("exception", "bad_alloc", "deleting"):
            rows = registry((directory / (group + ".csv")).read_text().splitlines(), 0x120000)
            self.assertIn("__RTC_CheckEsp", unit_targets(rows, targets, used))
            spans.extend((r["rva"], r["rva"] + r["size"]) for r in rows.values() if r["size"])
        spans.sort()
        for left, right in zip(spans, spans[1:]):
            self.assertLessEqual(left[1], right[0])
        self.assertEqual(set(targets), used)

    def test_runtime_header_flag_must_precede_the_model_and_be_initialized(self):
        first, second = b"__12345678_vcruntime_exception@h\0", b"__01234567_model@cpp\0"
        header = pack("<HHIIIHH", 0x14c, 1, 0, 62, 2, 0, 0)
        section = pack("<8sIIIIIIHHI", b".msvcjmc", 0, 0, 2, 60, 0, 0, 0, 0, 0xc0100040)
        symbols = pack("<IIIhHBB", 0, 4, 0, 1, 0, 3, 0) + pack("<IIIhHBB", 0, 4 + len(first), 1, 1, 0, 3, 0)
        obj = bytearray(header + section + b"\1\1" + symbols + pack("<I", 4 + len(first + second)) + first + second)
        rows = {"jmc_flag": dict(kind="external", rva=1)}
        _, flag = bind_flag(obj, rows, b"\0\1", (1, 2), exception_header=True)
        self.assertEqual(flag, second[:-1].decode())
        with self.assertRaises(ValueError):
            bind_flag(obj, rows, b"\0\1", (1, 2))
        for offset in (60, 61, 88, 118):
            bad = obj.copy()
            bad[offset] ^= 1
            with self.assertRaises(ValueError):
                bind_flag(bad, rows, b"\0\1", (1, 2), exception_header=True)


class ExceptionRuntime(unittest.TestCase):
    def setUp(self):
        self.image = bytearray(64)
        self.image[50] = 1
        self.image[4:9] = pack("<Bi", 0xe9, 15)
        self.header = "__01234567_vcruntime_exception@h"
        self.model = "__ABCDEF98_model@cpp"
        self.sections = {".msvcjmc": dict(rva=50, virtual_size=2),
                         ".text": dict(rva=4, virtual_size=40)}
        self.rows = dict(exception_flag=dict(rva=50, kind="external"),
                         method=dict(rva=24, kind="crt"), thunk=dict(rva=4, kind="external"))
        self.refs = [(1, self.header, 6), (6, "@__CheckForDebuggerJustMyCode@4", 20),
                     (12, "__RTC_CheckEsp", 20)]

    def run_check(self, name="method", destination=24):
        from jmcprobe import verify_runtime

        def read(obj, *, jmc_flags, jmc_size):
            self.assertEqual(jmc_size, 2)
            jmc_flags.extend([self.header, self.model])
            return {name: (bytes(16), self.refs, True)}, {}

        with patch("jmcprobe.inspect", return_value={"sections": [
                dict(section, name=key) for key, section in self.sections.items()]}), \
                patch("jmcprobe.read_object", side_effect=read):
            return verify_runtime(self.image, None, self.rows, {"thunk": destination})

    def test_header_flag_and_thunk(self):
        layout, marker = self.run_check()
        self.assertEqual(layout[self.header]["rva"], 50)
        self.assertEqual(marker["name"], self.header)
        with self.assertRaises(ValueError):
            self.run_check(destination=25)
        self.image[50] = 0
        with self.assertRaises(ValueError):
            self.run_check()

    def test_wrong_debugger_flag_or_missing_stack_check(self):
        self.refs[0] = (1, self.model, 6)
        with self.assertRaises(ValueError):
            self.run_check()
        self.refs[0] = (1, self.header, 6)
        self.refs.pop()
        with self.assertRaises(ValueError):
            self.run_check()

    def test_implicit_member_has_no_debugger_reference(self):
        name = "??1bad_alloc@std@@UAE@XZ"
        self.rows[name] = self.rows.pop("method")
        self.rows.pop("exception_flag")
        with self.assertRaises(ValueError):
            self.run_check(name)
        self.refs = self.refs[-1:]
        self.assertIsNone(self.run_check(name)[1])
