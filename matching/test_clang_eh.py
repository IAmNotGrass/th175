"""Python-only structural checks. Zero-filled COFF payloads are not compiler evidence."""
from struct import pack, pack_into
import unittest

from clang_eh import attach, check_layout, check_unit
from functions import check
from test_coff import virtual_object
from test_exception_reference_identity import make_object


HANDLER = "___ehhandler$test"
RUNTIME = "___CxxFrameHandler3"
ENTRY = dict(owner="_test", start=HANDLER, code=0x220, code_size=10, data=0x380, data_size=44)
BASE = 0x10000000
ROWS = {name: dict(name=name, kind="plugin" if size else "external", size=size, rva=rva)
        for name, size, rva in [("_test", 16, 0x200), (HANDLER, 0, 0x220), (RUNTIME, 0, 0x230)]}


def fixture(*, association=1, selection=5, sx=6, unwind=36, cleanup=12, frame_ref=7, kind=6,
            dual=False, last=22, action=14, stop=15, parent=0xffffffff, action_kind=6, body=None, call_ref=28):
    # One body, one separate handler, one associative .xdata and one .sxdata.
    headers, payload, symbols, strings = [], bytearray(), [], bytearray()
    if body is None:
        body = bytes(32 if dual else 16)
    body_refs = [(4, 6, 6)]
    actions = [(8, 9, kind), (40, 3, 6)]
    frame = pack("<9I", 0x19930522, 2 if dual else 1, 0, 0, 0, 0, 0, 0, 1)
    if dual:
        frame += pack("<II", parent, 0)
        actions[1:] = [(40, action, action_kind), (48, 3, 6)]
        body_refs.append((call_ref, stop, 20))
    frame += pack("<II", 0xffffffff, 0)
    for sec, (name, raw, refs, flags, assoc, pick, labels) in enumerate([
        (".text", body, body_refs, 0x60501020, 1, 1,
         [("_test", 0, 32, 2), ("?dtor$2@?0?test@4HA", cleanup, 32, 3)]),
        (".text", bytes(10), [(1, frame_ref, 6), (6, 12, 20)], 0x60501020, 2, 1,
         [(HANDLER, 0, 32, 3)]),
        (".xdata", frame, actions, 0x40301040, association, selection,
         [("$stateUnwindMap$test", unwind, 0, 3)]),
        (".sxdata", pack("<I", sx), [], 0x00300200, 4, 0, []),
    ], 1):
        pos = 180 + len(payload)
        headers.append(pack("<8s8xIIIIHHI", name.encode(), len(raw), pos, pos + len(raw) if refs else 0,
                            0, len(refs), 0, flags))
        payload.extend(raw)
        for ref in refs:
            payload.extend(pack("<IIH", *ref))
        symbols.append(pack("<8sIhHBB", name.encode(), 0, sec, 0, 3, 1))
        symbols.append(pack("<IHH4xHBBH", len(raw), len(refs), 0, assoc, pick, 0, 0))
        for label, value, typ, storage in labels:
            symbols.append(pack("<IIIhHBB", 0, 4 + len(strings), value, sec, typ, storage, 0))
            strings.extend(label.encode() + b"\0")
    symbols.append(pack("<IIIhHBB", 0, 4 + len(strings), 0, 0, 0, 2, 0))
    strings.extend(RUNTIME.encode() + b"\0")
    symbols.append(pack("<8sIhHBB", b"@feat.00", 1, -1, 0, 3, 0))
    if dual:
        symbols.append(pack("<IIIhHBB", 0, 4 + len(strings), last, 1, 32, 3, 0))
        strings.extend(b"?dtor$7@?0?test@4HA\0")
        symbols.append(pack("<IIIhHBB", 0, 4 + len(strings), 0, 0, 0, 2, 0))
        strings.extend(b"___std_terminate\0")
    head = pack("<HHIIIHH", 0x14c, 4, 0, 180 + len(payload), len(symbols), 0, 0)
    return b"".join([head, *headers, payload, *symbols, pack("<I", 4 + len(strings)), strings])


def image():
    result = bytearray(0x400)
    result[:2] = b"MZ"
    pack_into("<I", result, 60, 64)
    pack_into("<4sHH12xH", result, 64, b"PE\0\0", 0x14c, 2, 224)
    pack_into("<H", result, 88, 0x10b)
    for offset, value in ((28, BASE), (60, 0x200), (92, 16), (176, 0x300), (180, 64)):
        pack_into("<I", result, 88 + offset, value)
    for i, (name, flags) in enumerate(((b".text", 0x60000020), (b".rdata", 0x40000040))):
        rva = 0x200 + 0x100 * i
        pack_into("<8sIIII12xI", result, 312 + 40*i, name, 0x100, rva, 0x100, rva, flags)
    pack_into("<I", result, 0x300, 72)
    pack_into("<II", result, 0x340, BASE + 0x350, 1)
    pack_into("<I", result, 0x350, 0x220)
    pack_into("<I", result, 0x204, BASE + 0x220)
    pack_into("<I", result, 0x221, BASE + 0x380)
    pack_into("<I", result, 0x226, 0x230 - 0x22a)
    pack_into("<11I", result, 0x380, 0x19930522, 1, BASE + 0x3a4, 0, 0, 0, 0, 0, 1, 0xffffffff, BASE + 0x20c)
    return bytes(result)


class ClangEH(unittest.TestCase):
    def verify(self, data=None, obj=None, entries=None, **opts):
        data = image() if data is None else data
        obj = fixture() if obj is None else obj
        entries = [ENTRY] if entries is None else entries
        report = check(data, BASE, ROWS, obj)
        attach(data, dict(base=BASE, exception_sections=entries, **opts), ROWS, ROWS, obj, "model", report, report)
        return report

    def test_structural_pair(self):
        r = self.verify()
        self.assertTrue(r["passed"])
        self.assertEqual((r["plugin_functions"], r["plugin_bytes"]), (1, 16))
        eh = r["exception_sections"]
        self.assertEqual((eh["code_bytes"], eh["data_bytes"]), (10, 44))
        self.assertEqual([len(x["relocations"]) for x in eh["results"]], [2, 2])

    def test_no_unverified_owner(self):
        self.assertTrue(check(image(), BASE, ROWS, fixture())["passed"])
        for opts in [dict(entries=[]), dict(pending=["_test"]), dict(pending_exception_sections=[ENTRY]),
                     dict(folded_functions={"alias": "_test"}), dict(entries=[dict(ENTRY, shared_with="g")])]:
            with self.subTest(opts=opts), self.assertRaises(ValueError):
                self.verify(**opts)

    def test_every_byte_and_registration(self):
        for pos in [*range(0x200, 0x210), *range(0x220, 0x22a), *range(0x380, 0x3ac),
                    *range(0x350, 0x354), 0x300, 0x340, 0x344]:
            wrong = bytearray(image())
            wrong[pos] ^= 1
            with self.subTest(pos=pos), self.assertRaises(ValueError):
                self.verify(data=bytes(wrong))

    def test_graph(self):
        for opts in [dict(association=2), dict(selection=1), dict(sx=3), dict(unwind=32),
                     dict(cleanup=16), dict(cleanup=4), dict(frame_ref=9), dict(kind=20)]:
            with self.subTest(opts=opts), self.assertRaises(ValueError):
                self.verify(obj=fixture(**opts))

    def test_registration_overlaps_and_extents(self):
        for changes in [dict(code_size=9), dict(data_size=43), dict(code=0x210), dict(data=0x350),
                        dict(data=0x310), dict(data=0x200), dict(start="other")]:
            with self.subTest(change=changes), self.assertRaises(ValueError):
                self.verify(entries=[dict(ENTRY, **changes)])
        full = dict(ROWS, excluded=dict(kind="plugin", rva=0x381, size=3))
        with self.assertRaises(ValueError):
            check_layout(image(), BASE, full, [ENTRY])

    def test_unknown_records(self):
        for name in ["$cppxdata$test", "$tryMap$test", "$handlerMap$0$test", "?catch$2@a"]:
            obj = make_object([(b".text", bytes(4), [], 0x60501020)], [("x", name, 1, 0, 0, 3)])
            with self.subTest(name=name), self.assertRaises(ValueError):
                check_unit(image(), BASE, ROWS, ROWS, obj, [], "model", {})
        with self.assertRaisesRegex(ValueError, "weak"):
            check_unit(image(), BASE, ROWS, ROWS, virtual_object(), [], "model", {})

    def test_secondary_unit_keeps_eh_separate(self):
        from functions import compare_clang_units, split_clang_units
        from pathlib import Path
        from tempfile import TemporaryDirectory
        from types import SimpleNamespace
        from test_coff import example

        cfg = dict(driver="clang-cl", base=BASE, exception_sections=[ENTRY],
                   clang_units={"aux": {"functions": ["_test"]}})
        layouts = split_clang_units(cfg, ROWS)
        empty = layouts.pop("model")
        with TemporaryDirectory() as tmp:
            args = SimpleNamespace(object=Path(tmp) / "model.obj")
            args.object.with_name("aux.obj").write_bytes(fixture())
            report = check(image(), BASE, empty, example())
            compare_clang_units(args, cfg, Path(tmp), image(), layouts, report, registered=ROWS)
            self.assertEqual(report["plugin_functions"], 1)
            self.assertEqual([r["unit"] for r in report["exception_sections"]["results"]], ["aux", "aux"])
            with self.assertRaisesRegex(ValueError, "unregistered"):
                compare_clang_units(args, dict(cfg, exception_sections=[]), Path(tmp),
                                    image(), layouts, report, registered=ROWS)

    def dual(self, changed=None, **options):
        rows = dict(ROWS, _test=dict(ROWS["_test"], size=32),
                    ___std_terminate=dict(name="___std_terminate", kind="external", size=0, rva=0x240))
        result = bytearray(image())
        pack_into("<I", result, 0x21c, 0x240 - 0x220)
        pack_into("<I", result, 0x384, 2)
        pack_into("<III", result, 0x3a8, BASE + 0x216, 0xffffffff, BASE + 0x20c)
        if changed is not None:
            result[changed] ^= 1
        obj = fixture(dual=True, **options)
        report = check(bytes(result), BASE, rows, obj)
        cfg = dict(base=BASE, exception_sections=[dict(ENTRY, data_size=52)])
        attach(bytes(result), cfg, rows, rows, obj, "model", report, report)
        return report

    def test_noexcept_cleanup(self):
        r = self.dual()
        self.assertEqual((r["plugin_functions"], r["plugin_bytes"]), (1, 32))
        eh = r["exception_sections"]
        self.assertEqual((eh["code_bytes"], eh["data_bytes"]), (10, 52))
        self.assertEqual([len(row["relocations"]) for row in eh["results"]], [2, 3])
        for row in eh["results"]:
            self.assertEqual((row["cleanup_offset"], row["terminate_offset"]), (12, 22))

    def test_noexcept_boundaries(self):
        for opts in (dict(last=12), dict(last=23), dict(action=3), dict(stop=12),
                     dict(parent=0), dict(action_kind=20), dict(cleanup=28)):
            with self.subTest(opts=opts), self.assertRaises(ValueError):
                self.dual(**opts)
        for pos in (0x215, 0x216, 0x21f, 0x3a8, 0x3ac, 0x3b3):
            with self.subTest(pos=pos), self.assertRaises(ValueError):
                self.dual(changed=pos)

    def reserved(self, *, option=8, changed=None, owner_change=None, **options):
        # Inert synthetic COFF. Model the frame fields of two funclets only.
        body = bytearray(76)
        for off in (16, 64):
            pack_into("<7B", body, off, 0x55, 0x83, 0xec, 8, 0x83, 0xc5, 12)
        pack_into("<5B", body, 49, 0x83, 0xc4, 8, 0x5d, 0xc3)
        body[71] = 0xe8
        if changed is not None:
            body[changed] ^= 1
        opts = dict(cleanup=16, last=64, call_ref=72)
        opts.update(options)
        obj = fixture(dual=True, body=bytes(body), **opts)
        addr = 0x280
        rows = dict(ROWS, _test=dict(ROWS["_test"], rva=addr, size=len(body)),
                    ___std_terminate=dict(name="___std_terminate", kind="external", size=0, rva=0x240))
        data = bytearray(image())
        data[addr:addr+len(body)] = body
        pack_into("<I", data, addr+4, BASE+0x220)
        pack_into("<i", data, addr+72, 0x240 - (addr+76))
        pack_into("<I", data, 0x384, 2)
        pack_into("<III", data, 0x3a8, BASE+addr+64, 0xffffffff, BASE+addr+16)
        if owner_change is not None:
            data[owner_change] ^= 1
        entry = dict(ENTRY, data_size=52)
        if option is not None:
            entry["terminate_stack"] = option
        cfg = dict(base=BASE, exception_sections=[entry])
        result = check(bytes(data), BASE, rows, obj)
        attach(bytes(data), cfg, rows, rows, obj, "model", result, result)
        return result

    def test_reserved_cleanup_frames(self):
        result = self.reserved()
        self.assertTrue(result["passed"])
        self.assertEqual(result["plugin_bytes"], 76)
        eh = result["exception_sections"]
        self.assertEqual((eh["code_bytes"], eh["data_bytes"]), (10, 52))
        for row in eh["results"]:
            self.assertEqual((row["cleanup_offset"], row["terminate_offset"]), (16, 64))

    def test_reserved_requires_explicit_two_state_profile(self):
        for value in (None, 0, 4, 12, True, "8", 8.0):
            with self.subTest(value=value), self.assertRaises(ValueError):
                self.reserved(option=value)
        with self.assertRaises(ValueError):
            self.verify(entries=[dict(ENTRY, terminate_stack=8)])
        with self.assertRaises(ValueError):
            self.reserved(cleanup=17)
        with self.assertRaises(ValueError):
            self.reserved(last=63)

    def test_reserved_checks_both_frames_and_target(self):
        for pos in (*range(16, 23), *range(49, 54), *range(64, 76)):
            with self.subTest(pos=pos), self.assertRaises(ValueError):
                self.reserved(changed=pos)
        for opts in (dict(action=3), dict(action_kind=20), dict(stop=12), dict(call_ref=70),
                     dict(call_ref=34), dict(parent=0), dict(association=2), dict(sx=3)):
            with self.subTest(opts=opts), self.assertRaises(ValueError):
                self.reserved(**opts)
        for pos in (0x280, 0x29e, 0x2c0, 0x2cb, 0x220, 0x226, 0x3a8, 0x3b3):
            with self.subTest(pos=pos), self.assertRaises(ValueError):
                self.reserved(owner_change=pos)

    def test_runtime_must_be_disjoint_code(self):
        for address in (0x205, 0x220, 0x223, 0x350, 0x381):
            rows = dict(ROWS)
            rows[RUNTIME] = dict(rows[RUNTIME], rva=address)
            with self.subTest(address=address), self.assertRaises(ValueError):
                check_layout(image(), BASE, rows, [ENTRY])

    def test_safe_table_may_not_overlap_evidence(self):
        for address in (0x205, 0x222, 0x224):
            ref = bytearray(image())
            pack_into("<I", ref, 0x344, 2)
            pack_into("<II", ref, 0x350, *sorted([0x220, address]))
            with self.subTest(address=address), self.assertRaises(ValueError):
                check_layout(bytes(ref), BASE, ROWS, [ENTRY])
        for address in (0x223, 0x380, 0x3a4, 0x310, 0x351):
            rows = dict(ROWS, alias=dict(kind="external", size=0, rva=address))
            with self.subTest(alias=address), self.assertRaises(ValueError):
                check_layout(image(), BASE, rows, [ENTRY])

    def test_opaque_handler_and_private_addends(self):
        def reference(addend, kind):
            return make_object([(b".text", pack("<i", addend), [(0, "ref", kind)], 0x60501020)],
                               [("owner", "f", 1, 0, 32, 2), ("ref", "ptr", 0, 0, 0, 2)])
        caller = dict(kind="plugin", rva=0x240, size=4)
        for addend in (-4, 0, 4):
            rows = dict(f=caller, ptr=dict(kind="external", rva=0x220-addend, size=0))
            with self.subTest(addend=addend), self.assertRaises(ValueError):
                check_unit(image(), BASE, rows, rows, reference(addend, 6), [], "model", {})
        rows = dict(ROWS, f=caller, ptr=dict(kind="external", rva=0x210, size=0))
        layout = dict(rows, _test=dict(rows["_test"], size=0, kind="external"))
        for address in (0x220, 0x223, 0x380, 0x3a4):
            for kind in (6, 20):
                with self.subTest(address=address, kind=kind), self.assertRaisesRegex(ValueError, "pointer"):
                    check_unit(image(), BASE, rows, layout, reference(address-0x210, kind), [ENTRY], "model", {})
        self.assertEqual(check_unit(image(), BASE, rows, layout, reference(0, 6), [ENTRY], "model", {}), [])

    def test_foreign_owner_definition(self):
        layout = dict(ROWS, _test=dict(ROWS["_test"], size=0, kind="external"))
        extra = make_object([(b".text", bytes(8), [], 0x60501020)], [("extra", "_test", 1, 0, 32, 2)])
        with self.assertRaisesRegex(ValueError, "duplicate owner"):
            check_unit(image(), BASE, ROWS, layout, extra, [ENTRY], "model", {})

    def test_eh_permissions(self):
        for flags in (0xc0000040, 0x00000040):
            ref = bytearray(image())
            pack_into("<I", ref, 312 + 40 + 36, flags)
            with self.subTest(flags=flags), self.assertRaises(ValueError):
                check_layout(bytes(ref), BASE, ROWS, [ENTRY])
