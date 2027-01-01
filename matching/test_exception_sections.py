"""Synthetic i386 exception sections and private COFF labels."""
from struct import pack
import unittest
from unittest.mock import patch

from coff import read_object
from exception_sections import check_exceptions


class ExceptionSectionTests(unittest.TestCase):
    def test_interior_handler_is_a_label_not_another_function(self):
        names = [b"__unwindfunclet$f$0\0", b"__ehhandler$f\0"]
        header = pack("<HHIIIHH", 0x14c, 1, 0, 68, 2, 0, 0)
        section = pack("<8sIIIIIIHHI", b".text$x", 0, 0, 8, 60, 0, 0, 0, 0, 0x60501020)
        start = pack("<IIIhHBB", 0, 4, 0, 1, 0x20, 3, 0)
        inside = pack("<IIIhHBB", 0, 4 + len(names[0]), 4, 1, 0x20, 3, 0)
        table = pack("<I", 4 + sum(map(len, names))) + b"".join(names)
        data = header + section + bytes(8) + start + inside + table
        self.assertEqual(read_object(data)[0], {})
        labels = {}
        bodies, _ = read_object(data, eh_labels=labels)
        self.assertEqual(labels["__ehhandler$f"], (1, 4))
        self.assertEqual(bodies, {"__unwindfunclet$f$0": (bytes(8), [], True)})

    def setUp(self):
        self.entry = dict(owner="f", start="__unwindfunclet$f$0", code=8, code_size=8,
                          data=24, data_size=8)
        self.rows = {"f": dict(name="f", rva=0, size=4),
                     "__ehhandler$f": dict(name="handler", rva=12, size=0)}
        self.labels = {"__unwindfunclet$f$0": (2, 0), "__ehhandler$f": (2, 4),
                       "__ehfuncinfo$f": (3, 0), "__unwindtable$f": (3, 4)}
        self.sections = {"f": (bytes(4), [(0, "__ehhandler$f", 6)], True),
                         "__unwindfunclet$f$0": (bytes(8), [(4, "__ehfuncinfo$f", 6)], True),
                         "__ehfuncinfo$f": (bytes(8), [(0, "__unwindtable$f", 6)], False)}
        self.image = bytearray(32)
        self.image[12] = 24
        self.image[24] = 28

    def verify(self):
        def load(obj, *, eh_labels):
            eh_labels.update(self.labels)
            return self.sections, {}

        with patch("exception_sections.read_object", side_effect=load):
            return check_exceptions(self.image, 0, self.rows, b"", [self.entry], {})

    def verify_shared(self, *, mutate=None, **overrides):
        entry = dict(self.entry, owner="g", start="__unwindfunclet$g$0", shared_with="f")
        if "shared_data_with" in overrides:
            entry.pop("shared_with")
            self.rows["__ehhandler$g"] = dict(name="other handler", rva=20, size=0)
            self.image[20] = 24
        entry.update(overrides)
        self.rows["g"] = dict(name="g", rva=4, size=4)
        for name, (section, offset) in list(self.labels.items()):
            self.labels[name.replace("$f", "$g")] = (section + 2, offset)
        for name, (raw, refs, code) in list(self.sections.items()):
            self.sections["g" if name == "f" else name.replace("$f", "$g")] = (
                raw, [(p, t.replace("$f", "$g"), k) for p, t, k in refs], code)
        if mutate:
            mutate(self.sections)

        def load(obj, *, eh_labels):
            eh_labels.update(self.labels)
            return self.sections, {}

        with patch("exception_sections.read_object", side_effect=load):
            return check_exceptions(self.image, 0, self.rows, b"", [self.entry, entry], {})

    def test_shared_handlers_check_each_owner_and_count_one_range(self):
        report = self.verify_shared()
        self.assertTrue(report["passed"])
        self.assertEqual((report["code_bytes"], report["data_bytes"]), (8, 8))
        self.assertEqual([r.get("shared_with") for r in report["results"]], [None, None, "f", "f"])

    def test_shared_handlers_reject_different_raw_code(self):
        def corrupt(sections):
            key = "__unwindfunclet$g$0"
            _, refs, code = sections[key]
            sections[key] = (b"x" + bytes(7), refs, code)

        with self.assertRaisesRegex(ValueError, "different shared"):
            self.verify_shared(mutate=corrupt)

    def test_shared_handlers_reject_different_frame_relocations(self):
        def corrupt(sections):
            sections["__ehfuncinfo$g"] = (bytes(8), [(0, "__ehfuncinfo$g", 6)], False)

        with self.assertRaisesRegex(ValueError, "different shared"):
            self.verify_shared(mutate=corrupt)

    def test_shared_handlers_reject_shifted_ranges(self):
        with self.assertRaisesRegex(ValueError, "invalid shared"):
            self.verify_shared(code=9)

    def test_shared_handlers_still_require_owner_reference(self):
        def corrupt(sections):
            sections["g"] = (bytes(4), [], True)

        with self.assertRaisesRegex(ValueError, "handler reference"):
            self.verify_shared(mutate=corrupt)

    def test_independent_handlers_that_share_only_frame_data(self):
        report = self.verify_shared(code=16, shared_data_with="f")
        self.assertTrue(report["passed"])
        self.assertEqual((report["code_bytes"], report["data_bytes"]), (16, 8))
        self.assertEqual([r.get("shared_with") for r in report["results"]], [None, None, None, "f"])

    def test_shared_frame_cannot_change_data_location(self):
        with self.assertRaisesRegex(ValueError, "invalid shared frame"):
            self.verify_shared(code=16, shared_data_with="f", data=23)

    def test_code_and_frame_data_are_independent_whole_sections(self):
        report = self.verify()
        self.assertTrue(report["passed"])
        self.assertEqual((report["code_bytes"], report["data_bytes"]), (8, 8))
        self.image[0] = 1  # Parent code is scored separately.
        self.assertTrue(self.verify()["passed"])
        self.image[8] = 1
        self.assertEqual(self.verify()["code_bytes"], 0)
        self.image[31] = 1
        self.assertFalse(self.verify()["passed"])
        self.assertEqual(self.verify()["data_bytes"], 0)

    def test_incorrect_label_and_overlapping_or_short_ranges_fail(self):
        self.labels["__ehhandler$f"] = (2, 3)
        with self.assertRaisesRegex(ValueError, "offset"):
            self.verify()
        self.labels["__ehhandler$f"] = (2, 4)
        self.entry["data_size"] = 7
        with self.assertRaisesRegex(ValueError, "whole"):
            self.verify()
        self.entry.update(data_size=8, data=12)
        with self.assertRaisesRegex(ValueError, "overlapping"):
            self.verify()

    def test_required_relocations_must_exist(self):
        self.sections["f"] = (bytes(4), [], True)
        with self.assertRaisesRegex(ValueError, "handler reference"):
            self.verify()
