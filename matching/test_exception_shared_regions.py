"""Synthetic ordinary i386 COFF with separate roots for EH code and frame data."""
from copy import deepcopy
from struct import pack, pack_into
import unittest

from exception_sections import check_exceptions, register_shared_handlers


def fixture(*, code_mutation=b"", frame_target=None, owner_refs=True):
    image = bytearray(56)
    rows = {}
    entries = []
    sections = []
    symbol_records = []
    for i, owner in enumerate(("buffer", "shader", "resource")):
        handler = "__ehhandler$" + owner
        frame = "__ehfuncinfo$" + owner
        unwind = "__unwindtable$" + owner
        start = "__unwindfunclet$" + owner
        body_rva = 4 * i
        code_rva = 16 if i == 0 else 24
        frame_rva = 40
        if i < 2:
            rows[handler] = dict(name=handler, rva=code_rva + 4, size=0)
        rows[owner] = dict(name=owner, rva=body_rva, size=4)
        row = dict(owner=owner, start=start, code=code_rva, code_size=8,
                   data=frame_rva, data_size=8)
        if i == 1:
            row["shared_data_with"] = "buffer"
        if i == 2:
            row["shared_with"] = "shader"
        entries.append(row)
        pack_into("<I", image, body_rva, code_rva + 4)
        if i < 2:
            image[code_rva] = i + 1
            pack_into("<I", image, code_rva + 4, frame_rva)
        pack_into("<I", image, frame_rva, frame_rva + 4)

        typ_code = 0x60501020
        typ_data = 0x40501040
        code = bytes((1 if i == 0 else 2,)) + bytes(7)
        if i == 2 and code_mutation:
            code = code_mutation + code[len(code_mutation):]
        owner_relocs = [(0, handler)] if i < 2 or owner_refs else []
        frame_ref = frame if i == 2 and frame_target == "frame" else unwind
        sections.extend([
            (b".text", bytes(4), typ_code, owner_relocs),
            (b".text", code, typ_code, [(4, frame)]),
            (b".rdata", bytes(8), typ_data, [(0, frame_ref)]),
        ])
        sec = i * 3
        symbol_records.extend([
            (owner, sec + 1, 0, 0x20, 2),
            (start, sec + 2, 0, 0x20, 3),
            (handler, sec + 2, 4, 0x20, 3),
            (frame, sec + 3, 0, 0, 3),
            (unwind, sec + 3, 4, 0, 3),
        ])

    headers_size = 20 + 40 * len(sections)
    names = {row[0]: index for index, row in enumerate(symbol_records)}
    headers, payload, symbols, strings = bytearray(), bytearray(), bytearray(), bytearray()
    for name, raw, flags, refs in sections:
        pos = headers_size + len(payload)
        payload.extend(raw)
        rel = headers_size + len(payload) if refs else 0
        for offset, target in refs:
            payload.extend(pack("<IIH", offset, names[target], 6))
        headers.extend(pack("<8sIIIIIIHHI", name, 0, 0, len(raw), pos, rel,
                            0, len(refs), 0, flags))
    for name, section, offset, typ, storage in symbol_records:
        encoded = name.encode("ascii")
        if len(encoded) > 8:
            encoded = pack("<II", 0, 4 + len(strings))
            strings.extend(name.encode("ascii") + b"\0")
        symbols.extend(pack("<8sIhHBB", encoded, offset, section, typ, storage, 0))
    header = pack("<HHIIIHH", 0x14c, len(sections), 0, headers_size + len(payload),
                  len(symbol_records), 0, 0)
    obj = b"".join((header, headers, payload, symbols, pack("<I", 4 + len(strings)), strings))
    return image, rows, obj, entries


def compare(case):
    image, rows, obj, entries = case
    return check_exceptions(image, 0, rows, obj, entries, {})


class SharedExceptionRegions(unittest.TestCase):
    def test_code_sharer_inherits_direct_frame_root_from_code_owner(self):
        case = fixture()
        _, rows, _, entries = case
        registered = register_shared_handlers(rows, entries)
        self.assertEqual(registered["__ehhandler$resource"]["rva"], 28)
        self.assertNotIn("__ehhandler$resource", rows)
        report = compare(case)
        self.assertTrue(report["passed"])
        self.assertEqual((report["code_bytes"], report["data_bytes"]), (16, 8))
        self.assertEqual(
            [row.get("shared_with") for row in report["results"]],
            [None, None, None, "buffer", "shader", "buffer"],
        )

    def test_frame_and_code_identities_are_both_required(self):
        for change in ({"code_mutation": b"z"}, {"frame_target": "frame"}):
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, "different shared"):
                compare(fixture(**change))

    def test_shared_regions_each_still_compare_the_complete_image(self):
        for rva, owners in ((31, {"shader", "resource"}), (47, {"buffer", "shader", "resource"})):
            case = fixture()
            image, _, _, _ = case
            image[rva] = 1
            report = compare(case)
            self.assertFalse(report["passed"])
            self.assertEqual({row["owner"] for row in report["results"] if not row["identical"]}, owners)

    def test_missing_direct_handler_reference_is_rejected(self):
        with self.assertRaisesRegex(ValueError, "missing handler reference"):
            compare(fixture(owner_refs=False))

    def test_code_and_frame_aliases_cannot_target_another_alias(self):
        _, rows, _, entries = fixture()
        rows["extra"] = dict(name="extra", rva=12, size=4)
        for kind, target in (("shared_with", "resource"), ("shared_data_with", "shader")):
            extra = dict(entries[-1], owner="extra")
            extra.pop("shared_with")
            extra[kind] = target
            with self.subTest(kind=kind), self.assertRaisesRegex(ValueError, "invalid shared"):
                register_shared_handlers(rows, [*entries, extra])

    def test_two_sharing_keys_cannot_redirect_a_frame(self):
        _, rows, _, entries = fixture()
        entries[-1]["shared_data_with"] = "buffer"
        with self.assertRaisesRegex(ValueError, "invalid shared exception handler"):
            register_shared_handlers(rows, entries)

    def test_missing_forward_and_duplicate_owners_are_rejected(self):
        _, rows, _, entries = fixture()
        for bad in (entries[1:], [*reversed(entries)], [*entries, deepcopy(entries[0])]):
            with self.subTest(order=[e["owner"] for e in bad]), self.assertRaises(ValueError):
                register_shared_handlers(rows, bad)

    def test_shifted_or_shortened_regions_are_rejected(self):
        for key in ("code", "code_size", "data", "data_size"):
            _, rows, _, entries = fixture()
            entries[-1][key] -= 1
            with self.subTest(field=key), self.assertRaisesRegex(ValueError, "invalid shared"):
                register_shared_handlers(rows, entries)

    def test_unique_code_cannot_overlap_any_earlier_region(self):
        case = fixture()
        _, rows, _, entries = case
        for rva in (20, 36):
            with self.subTest(rva=rva):
                entries[1]["code"] = rva
                entries[2]["code"] = rva
                rows["__ehhandler$shader"]["rva"] = rva + 4
                with self.assertRaisesRegex(ValueError, "overlapping"):
                    compare(case)

    def test_sharing_requires_a_named_owner(self):
        for key in ("shared_with", "shared_data_with"):
            for owner in (None, "", 1, [], {}):
                _, rows, _, entries = fixture()
                entries[0][key] = owner
                with self.subTest(key=key, owner=owner), self.assertRaisesRegex(ValueError, "invalid shared"):
                    register_shared_handlers(rows, entries)

    def test_catch_owners_cannot_be_sources_of_shared_regions(self):
        for index in (0, 1):
            _, rows, _, entries = fixture()
            entries[index]["catch_all"] = True
            with self.subTest(index=index), self.assertRaisesRegex(ValueError, "invalid shared"):
                register_shared_handlers(rows, entries)
