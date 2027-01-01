"""Synthetic ordinary COFF tests for private EH relocation identity."""
from struct import pack, pack_into
import unittest

from exception_sections import check_exceptions


def make_object(sections, symbols):
    """Index relocations by opaque IDs so identical names stay distinct."""
    headers, payload, records, strings = [], bytearray(), [], bytearray()
    start = 20 + 40 * len(sections)
    indices = {record[0]: index for index, record in enumerate(symbols)}
    for name, raw, refs, flags in sections:
        pos = start + len(payload)
        payload.extend(raw)
        rel = start + len(payload) if refs else 0
        for offset, target, kind in refs:
            payload.extend(pack("<IIH", offset, indices[target], kind))
        headers.append(pack("<8sIIIIIIHHI", name, 0, 0, len(raw), pos,
                            rel, 0, len(refs), 0, flags))
    for _, name, section, value, kind, storage in symbols:
        encoded = name.encode("ascii")
        if len(encoded) > 8:
            encoded = pack("<II", 0, 4 + len(strings))
            strings.extend(name.encode("ascii") + b"\0")
        records.append(pack("<8sIhHBB", encoded, value, section, kind, storage, 0))
    header = pack("<HHIIIHH", 0x14c, len(sections), 0, start + len(payload),
                  len(records), 0, 0)
    return b"".join((header, *headers, payload, *records, pack("<I", 4 + len(strings)), strings))


def compare(*, target="defined", addend=0, unwind_offset=4, kind=6, namesakes=False):
    handler = "__ehhandler$f"
    frame = "__ehfuncinfo$f"
    symbols = [
        ("owner", "f", 1, 0, 0x20, 2),
        ("handler", handler, 2, 0, 0x20, 3),
        ("frame", frame, 3, 0, 0, 3),
        ("unwind", "__unwindtable$f", 3, unwind_offset, 0, 3),
    ]
    if namesakes or target != "defined":
        symbols.extend([
            ("undefined-handler", handler, 0, 0, 0, 2),
            ("undefined-frame", frame, 0, 0, 0, 2),
        ])
    owner_ref = "undefined-handler" if target == "handler" else "handler"
    frame_ref = "undefined-frame" if target == "frame" else "frame"
    flags = 0x60501020
    obj = make_object([
        (b".text$f", bytes(4), [(0, owner_ref, 6)], flags),
        (b".text$eh", bytes(4), [(0, frame_ref, 6)], flags),
        (b".rdata", pack("<iI", addend, 0), [(0, "unwind", kind)], 0x40501040),
    ], symbols)
    rows = {"f": dict(name="f", rva=0, size=4),
            handler: dict(name=handler, rva=8, size=0)}
    image = bytearray(40)
    pack_into("<I", image, 8, 16)
    relocated = 16 + unwind_offset + addend
    if kind == 20:
        relocated -= 20
    pack_into("<I", image, 16, relocated & 0xffffffff)
    entries = [dict(owner="f", start=handler, code=8, code_size=4, data=16, data_size=8)]
    return check_exceptions(image, 0, rows, obj, entries, {})


class ExceptionReferenceIdentity(unittest.TestCase):
    def test_real_index_keeps_working_even_with_unused_namesakes(self):
        self.assertTrue(compare()["passed"])
        self.assertTrue(compare(namesakes=True)["passed"])

    def test_same_spelling_does_not_substitute_for_defined_index(self):
        for target in ("handler", "frame"):
            with self.subTest(target=target), self.assertRaisesRegex(ValueError, "defined EH symbol"):
                compare(target=target)

    def test_valid_signed_addends_within_target_section(self):
        for kind in (6, 20):
            for addend in (-4, 3):
                with self.subTest(kind=kind, addend=addend):
                    self.assertTrue(compare(kind=kind, addend=addend)["passed"])

    def test_out_of_section_landing_cannot_match_by_patching_reference(self):
        for kind in (6, 20):
            for addend in (-5, 4):
                with self.subTest(kind=kind, addend=addend), self.assertRaisesRegex(ValueError, "target section"):
                    compare(kind=kind, addend=addend)

    def test_addend_cannot_move_an_invalid_label_back_into_section(self):
        with self.assertRaisesRegex(ValueError, "target section"):
            compare(unwind_offset=8, addend=-1)
