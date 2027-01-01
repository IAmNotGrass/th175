"""No game data, Windows programs or network access needed."""
from struct import pack, pack_into
import unittest

from coff import LocalSymbol, objects, read_object, relocate
from functions import split_clang_units, check, progress, registry, select_functions


def example():
    # One 9-byte i386 COMDAT, with a short name and a long external name.
    section = pack("<8sIIIIIIHHI", b".text$mn", 0, 0, 9, 60, 69, 0, 2, 0, 0x60501020)
    header = pack("<HHIIIHH", 0x14c, 1, 0, 89, 2, 0, 0)
    code = pack("<BII", 123, 4, 0)
    refs = pack("<IIHIIH", 1, 1, 6, 5, 1, 20)
    sym = pack("<8sIhHBB", b"f", 0, 1, 0x20, 2, 0)
    ext = pack("<IIIhHBB", 0, 4, 0, 0, 0, 2, 0)
    return header + section + code + refs + sym + ext + pack("<I", 14) + b"some_name\0"


def symbols():
    return registry(["rva,size,kind,name,symbol", "0,9,crt,test,f",
                     "16,0,external,some,some_name"], 32)


def virtual_object(tag=0, search=1, aux=1, name=b"weak", kind=6):
    # One function and one data slot. Auxiliary record 3 names the fallback.
    header = pack("<HHIIIHH", 0x14c, 2, 0, 115, 4, 0, 0)
    code = pack("<8sIIIIIIHHI", b".text", 0, 0, 1, 100, 0, 0, 0, 0, 0x60501020)
    table = pack("<8sIIIIIIHHI", b".rdata", 0, 0, 4, 101, 105, 0, 1, 0, 0x40501040)
    data = pack("<BIIIH", 123, 3, 0, 2, kind)
    method = pack("<8sIhHBB", b"f", 0, 1, 0x20, 2, 0)
    vt = pack("<8sIhHBB", b"vt", 0, 2, 0, 2, 0)
    weak = pack("<8sIhHBB", name, 0, 0, 0, 105, aux)
    return header + code + table + data + method + vt + weak + pack("<II10xI", tag, search, 4)



class ClangUnits(unittest.TestCase):
    def setUp(self):
        self.rows = {k: dict(kind="plugin", size=5, rva=i * 16) for i, k in enumerate(("a", "b", "c"))}
        self.cfg = dict(driver="clang-cl", clang_units={"other": {"functions": ["b"]}})

    def test_shared_layout_and_unique_ownership(self):
        layouts = split_clang_units(self.cfg, self.rows)
        self.assertEqual(set(layouts), {"model", "other"})
        for symbol, row in self.rows.items():
            owner, caller = ("other", "model") if symbol == "b" else ("model", "other")
            self.assertEqual(layouts[owner][symbol], row)
            self.assertEqual(layouts[caller][symbol], dict(row, kind="external", size=0))
            self.assertEqual(row["size"], 5)

    def test_invalid_owners(self):
        for name, symbols in (("model", ["a"]), ("../bad", ["a"]), ("x", []),
                              ("x", ["b"]), ("x", ["a", "a"]), ("x", ["missing"])):
            with self.subTest(name=name, symbols=symbols), self.assertRaises(ValueError):
                units = dict(self.cfg["clang_units"], **{name: {"functions": symbols}})
                split_clang_units(dict(self.cfg, clang_units=units), self.rows)

    def test_cannot_move_excluded_or_folded_function(self):
        with self.assertRaises(ValueError):
            split_clang_units(dict(self.cfg, folded_functions={"alias": "b"}), self.rows)
        with self.assertRaises(ValueError):
            split_clang_units(self.cfg, dict(self.rows, b=dict(kind="external", size=0)))

    def test_prebuilt_unit_missing_and_mismatch(self):
        from pathlib import Path
        from tempfile import TemporaryDirectory
        from types import SimpleNamespace
        from functions import compare_clang_units

        from test_clang_eh import BASE, image as mapped_fixture

        image = bytearray(mapped_fixture())
        rows = registry(["rva,size,kind,name,symbol", "0x240,9,plugin,init,f",
                         "0x250,0,external,helper,some_name"], len(image))
        cfg = dict(driver="clang-cl", base=BASE, clang_units={"other": {"functions": ["f"]}})
        layouts = split_clang_units(cfg, rows)
        main = layouts.pop("model")
        image[0x240:0x249] = pack("<BII", 123, BASE + 0x254, 7)
        with TemporaryDirectory() as directory:
            root = Path(directory)
            args = SimpleNamespace(object=root / "model.obj")
            report = check(image, BASE, main, example())
            with self.assertRaises(FileNotFoundError):
                compare_clang_units(args, cfg, root, image, layouts, report)
            (root / "other.obj").write_bytes(example())
            compare_clang_units(args, cfg, root, image, layouts, report)
            self.assertTrue(report["passed"])
            self.assertEqual(report["plugin_bytes"], 9)
            report = check(image, BASE, main, example())
            image[0x240:0x249] = bytes(9)
            compare_clang_units(args, cfg, root, image, layouts, report)
            self.assertFalse(report["passed"])
            self.assertFalse(report["clang_units"]["other"]["passed"])
            self.assertEqual(report["plugin_bytes"], 0)


class VirtualTables(unittest.TestCase):
    def setUp(self):
        self.rows = registry(["rva,size,kind,name,symbol", "0,1,crt,method,f",
                              "8,4,vtable,table,vt"], 32)
        self.image = pack("<B7xI20x", 123, 0x1003)

    def test_weak_fallback_uses_aux_index_and_preserves_addend(self):
        report = check(self.image, 0x1000, self.rows, virtual_object())
        self.assertTrue(report["passed"])
        self.assertEqual(report["weak_fallbacks"], {"weak": "f"})
        self.assertEqual((report["crt_bytes"], report["vtable_bytes"]), (1, 4))
        changed = bytearray(virtual_object())
        changed[101] ^= 1
        wrong = check(self.image, 0x1000, self.rows, changed)
        self.assertFalse(wrong["passed"])
        self.assertEqual(wrong["results"][1]["first_difference"], 0)
        self.assertEqual((wrong["crt_bytes"], wrong["vtable_bytes"]), (1, 0))

    def test_invalid_weak_targets(self):
        for opts in [dict(tag=2), dict(tag=3), dict(tag=4), dict(aux=0), dict(aux=2),
                     dict(search=3), dict(name=b"f")]:
            with self.subTest(opts=opts), self.assertRaises(ValueError):
                objects(virtual_object(**opts))

    def test_whole_table_and_slot_type(self):
        with self.assertRaisesRegex(ValueError, "DIR32"):
            check(self.image, 0x1000, self.rows, virtual_object(kind=20))
        for size in [-4, 3]:
            with self.assertRaises(ValueError):
                registry(["rva,size,kind,name,symbol", "0,1,crt,method,f",
                          f"8,{size},vtable,table,vt"], 32)
        self.rows["vt"]["size"] = 8
        wrong = check(self.image, 0x1000, self.rows, virtual_object())
        self.assertFalse(wrong["passed"])
        self.assertEqual(wrong["results"][1]["first_difference"], 4)

    def test_legacy_skips_plugin_tables(self):
        legacy = select_functions(self.rows, [], True, False)
        self.assertEqual(legacy["vt"]["size"], 0)
        self.assertEqual(self.rows["vt"]["size"], 4)
        self.assertEqual(check(self.image, 0x1000, legacy, virtual_object())["vtable_bytes"], 0)


class Coff(unittest.TestCase):
    def test_private_function_comdat_is_opt_in(self):
        data = bytearray(example())
        data[89 + 16] = 3  # IMAGE_SYM_CLASS_STATIC
        self.assertNotIn("f", objects(data))
        self.assertEqual(read_object(data, include_static=True)[0], objects(example()))
        data[89 + 14] = 0  # static data/section label
        self.assertNotIn("f", read_object(data, include_static=True)[0])

    def test_uninitialized_data_is_not_a_candidate(self):
        data = bytearray(example())
        pack_into("<II", data, 40, 0, 0)
        pack_into("<H", data, 52, 0)
        pack_into("<I", data, 56, 0xc0401080)
        self.assertEqual(objects(data), {})
        pack_into("<I", data, 56, 0x60501020)
        with self.assertRaisesRegex(ValueError, "unsupported section"):
            objects(data)

    def test_static_cannot_replace_external_weak_target(self):
        data = bytearray(virtual_object())
        data[115 + 16] = 3
        with self.assertRaisesRegex(ValueError, "weak fallback"):
            read_object(data, include_static=True)

    def test_relocations_and_addend(self):
        code, refs, executable = objects(example())["f"]
        self.assertTrue(executable)
        linked = relocate(code, refs, 0x1000, {"some_name": 0x1010})
        self.assertEqual(linked, pack("<BII", 123, 0x1014, 7))
        self.assertEqual(relocate(bytes(4), [(0, "a", 20)], 8, {"a": 0}), pack("<i", -12))

    def test_not_masked(self):
        rows = symbols()
        image = pack("<BII", 123, 0x1014, 7) + bytes(23)
        self.assertTrue(check(image, 0x1000, rows, example())["passed"])
        rows["some_name"]["rva"] += 1
        wrong = check(image, 0x1000, rows, example())
        self.assertFalse(wrong["passed"])
        self.assertEqual(wrong["results"][0]["first_difference"], 1)
        self.assertEqual(wrong["crt_bytes"], 0)

    def test_compare_entire_section(self):
        rows = symbols()
        rows["f"]["size"] = 8
        image = pack("<BII", 123, 0x1014, 7) + bytes(23)
        self.assertFalse(check(image, 0x1000, rows, example())["passed"])

    def test_pending_scope_preserves_addresses_and_rejects_typos(self):
        rows = registry(["rva,size,kind,name,symbol", "0,9,plugin,init,f",
                         "16,5,plugin,helper,some_name", "24,4,crt,copy,copy"], 32)
        stable = select_functions(rows, ["some_name"], False, False)
        self.assertEqual(stable["some_name"]["size"], 0)
        self.assertEqual(stable["some_name"]["rva"], 16)
        full = select_functions(rows, ["some_name"], False, True)
        self.assertEqual(full["some_name"]["size"], 5)
        self.assertEqual(set(select_functions(rows, [], True, False)), {"copy"})
        for name in ["typo", "copy"]:
            with self.assertRaises(ValueError):
                select_functions(rows, [name], False, False)

    def test_legacy_crt_keeps_sized_delete_as_a_link_target(self):
        rows = registry(["rva,size,kind,name,symbol", "0,9,crt,copy,f",
                         "16,5,crt,delete,some_name"], 32)
        legacy = select_functions(rows, [], True, False, ["some_name"])
        image = pack("<BII", 123, 0x1014, 7) + bytes(23)
        self.assertTrue(check(image, 0x1000, legacy, example())["passed"])
        self.assertEqual(rows["some_name"]["size"], 5)
        with self.assertRaises(ValueError):
            select_functions(rows, [], True, False, ["typo"])

    def test_plugin_counts_and_relative_target(self):
        rows = registry(["rva,size,kind,name,symbol", "0,9,plugin,init,f",
                         "16,0,external,some,some_name"], 32)
        image = pack("<BII", 123, 0x1014, 7) + bytes(23)
        report = check(image, 0x1000, rows, example())
        self.assertTrue(report["passed"])
        self.assertEqual((report["plugin_functions"], report["plugin_bytes"]), (1, 9))
        self.assertEqual((report["crt_functions"], report["crt_bytes"]), (0, 0))
        changed = bytearray(example())
        changed[60 + 5] ^= 1  # REL32 addend only
        wrong = check(image, 0x1000, rows, changed)
        self.assertFalse(wrong["passed"])
        self.assertEqual(wrong["results"][0]["first_difference"], 5)
        self.assertEqual(wrong["plugin_bytes"], 0)

    def test_plugin_rejects_missing_or_non_code_section(self):
        image = bytes(32)
        rows = symbols()
        rows["f"]["kind"] = "plugin"
        data = bytearray(example())
        pack_into("<I", data, 56, 0x40501040)
        with self.assertRaisesRegex(ValueError, "wrong section type"):
            check(image, 0, rows, data)
        rows["absent"] = rows.pop("f")
        with self.assertRaisesRegex(ValueError, "missing COMDAT"):
            check(image, 0, rows, example())

    def test_plugin_progress_omits_data(self):
        lines = ["FN 1000 9 entry"]
        result = dict(name="init", kind="plugin", identical=True, size=9, rva="0x1000")
        table = progress(lines, 0, [result, dict(result, kind="literal", rva="0x1020")])
        self.assertEqual(table, [["0x1000", "entry", 9, "init", 9, "matched-plugin"]])

    def test_invalid_operands(self):
        for refs in ([(0, "?", 6)], [(6, "a", 6)], [(0, "a", 5)],
                     [(1, "a", 6), (2, "a", 20)]):
            with self.subTest(refs=refs), self.assertRaises(ValueError):
                relocate(bytes(9), refs, 0, {"a": 0})

    def test_invalid_objects(self):
        for n in [0, 18, 60, 88, 90, len(example()) - 1]:
            with self.subTest(n=n), self.assertRaises(ValueError):
                objects(example()[:n])
        bad = bytearray(example())
        pack_into("<I", bad, 73, 99)
        with self.assertRaises(ValueError):
            objects(bad)

    def test_invalid_registry(self):
        for extra in ["8,4,crt,overlap,g", "20,0,external,duplicate,f",
                      "31,2,crt,overrun,h", "20,0,crt,empty,i",
                      "32,0,external,outside,j", "20,0,plugin,empty,k"]:
            with self.subTest(extra=extra), self.assertRaises(ValueError):
                registry(["rva,size,kind,name,symbol", "0,9,crt,test,f", extra], 32)

    def test_progress_separates_discovery_and_verification(self):
        lines = ["BLOCK .text 1000 size 128 x", "FN 1000 7 unknown", "FN 1010 4 later"]
        result = dict(name="copy", kind="crt", identical=True, size=8, rva="0x1000")
        rows = progress(lines, 0, [result, dict(result, rva="0x1020", identical=False)])
        self.assertEqual(rows[0][2:], [7, "copy", 8, "matched-crt"])
        self.assertEqual(rows[1][-1], "unverified")
        self.assertEqual(rows[2][-1], "different")
        with self.assertRaises(ValueError):
            progress([], 0, [])


def local_labels(*, offset=4, sec=1, typ=0, storage=3, kind=6):
    # Both functions have a $LN1. Only the relocation's symbol index
    # identifies which of the two sections and offsets it belongs to.
    header = pack("<HHIIIHH", 0x14c, 2, 0, 136, 4, 0, 0)
    a = pack("<8sIIIIIIHHI", b".text", 0, 0, 8, 100, 116, 0, 1, 0, 0x60501020)
    b = pack("<8sIIIIIIHHI", b".text", 0, 0, 8, 108, 126, 0, 1, 0, 0x60501020)
    symbols = (
        pack("<8sIhHBB", b"f", 0, 1, 0x20, 2, 0)
        + pack("<8sIhHBB", b"$LN1", offset, sec, typ, storage, 0)
        + pack("<8sIhHBB", b"g", 0, 2, 0x20, 2, 0)
        + pack("<8sIhHBB", b"$LN1", 5, 2, 0, 3, 0)
    )
    relocs = pack("<IIHIIH", 0, 1, kind, 0, 3, kind)
    return header + a + b + pack("<IIII", 1, 0, 2, 0) + relocs + symbols + pack("<I", 4)


class LocalLabels(unittest.TestCase):
    def setUp(self):
        self.layout = {"f": 0x1000, "g": 0x2000}
        self.rows = registry(["rva,size,kind,name,symbol", "0,8,plugin,f,f", "16,8,plugin,g,g"], 32)
        self.image = bytearray(32)
        pack_into("<I", self.image, 0, 0x1005)
        pack_into("<I", self.image, 16, 0x1017)

    def test_loop_labels_are_local_and_cannot_escape_the_function(self):
        data = local_labels().replace(b"$LN1", b"$LL1")
        self.assertEqual(read_object(data), read_object(local_labels()))
        for bad in (local_labels(sec=2), local_labels(offset=8), local_labels(storage=2)):
            with self.assertRaisesRegex(ValueError, "section-local"):
                read_object(bad.replace(b"$LN1", b"$LL1"))

    def test_duplicate_names_are_scoped_by_symbol_index_and_comdat(self):
        code, _ = read_object(local_labels())
        self.assertEqual(code["f"][1], [(0, LocalSymbol("f", 4), 6)])
        self.assertEqual(code["g"][1], [(0, LocalSymbol("g", 5), 6)])
        for key, expected in [("f", 0x1005), ("g", 0x2007)]:
            raw, refs, _ = code[key]
            result = relocate(raw, refs, self.layout[key], self.layout)
            self.assertEqual(result, pack("<II", expected, 0))

    def test_local_label_rejects_out_of_range_wrong_type_storage_or_section(self):
        for kw in [dict(offset=8), dict(offset=9), dict(offset=0xffffffff), dict(sec=0),
                   dict(sec=2), dict(typ=0x20), dict(storage=2), dict(storage=7)]:
            with self.subTest(kw=kw), self.assertRaisesRegex(ValueError, "section-local"):
                read_object(local_labels(**kw))

    def test_static_and_label_storage_classes_are_both_supported(self):
        self.assertEqual(read_object(local_labels(storage=3)), read_object(local_labels(storage=6)))

    def test_local_label_relocation_uses_operand_addend_and_rel32(self):
        raw, refs, _ = objects(local_labels(kind=20))["f"]
        self.assertEqual(relocate(raw, refs, 0x1000, self.layout), pack("<II", 1, 0))
        raw, refs, _ = objects(local_labels(kind=7))["f"]
        with self.assertRaisesRegex(ValueError, "unsupported i386 relocation"):
            relocate(raw, refs, 0x1000, self.layout)

    def test_duplicate_positions_of_mixed_target_types_raise_value_error(self):
        refs = [(0, "g", 6), (0, LocalSymbol("f", 4), 6)]
        for pair in (refs, refs[::-1]):
            with self.subTest(pair=pair), self.assertRaisesRegex(ValueError, "overlapping"):
                relocate(bytes(8), pair, 0x1000, self.layout)

    def test_direct_local_targets_must_map_to_current_owner_address(self):
        for layout in [{}, {"f": 0x2000}]:
            with self.subTest(layout=layout), self.assertRaisesRegex(ValueError, "local COFF symbol"):
                relocate(bytes(8), [(0, LocalSymbol("f", 4), 6)], 0x1000, layout)

    def test_local_addends_are_signed_and_bounded_by_owning_section(self):
        refs = [(0, LocalSymbol("f", 4), 6)]
        actual = relocate(pack("<iI", -1, 0), refs, 0x1000, self.layout)
        self.assertEqual(actual, pack("<II", 0x1003, 0))
        for addend in [-5, 4, 0x7fffffff, -0x80000000]:
            with self.subTest(addend=addend), self.assertRaisesRegex(ValueError, "addend outside"):
                relocate(pack("<iI", addend, 0), refs, 0x1000, self.layout)

    def test_folded_local_tables_are_conservatively_rejected(self):
        data = bytearray(local_labels())
        # Even equal bytes and offsets have different owners.
        pack_into("<I", data, 108, 1)
        pack_into("<I", data, 136 + 3 * 18 + 8, 4)
        with self.assertRaisesRegex(ValueError, "different folded code COMDAT"):
            check(bytes(32), 0x1000, {"f": self.rows["f"]}, data, folded_functions={"g": "f"})

    def test_local_label_offset_changes_are_not_masked(self):
        self.assertFalse(check(self.image, 0x1000, self.rows, local_labels(offset=5))["passed"])

    def test_local_labels_cannot_belong_to_data_sections(self):
        data = bytearray(local_labels())
        pack_into("<I", data, 56, 0x40501040)
        with self.assertRaisesRegex(ValueError, "section-local"):
            read_object(data)

    def test_complete_function_and_table_bytes_are_still_compared(self):
        self.assertTrue(check(self.image, 0x1000, self.rows, local_labels())["passed"])
        self.image[7] = 1
        self.assertFalse(check(self.image, 0x1000, self.rows, local_labels())["passed"])
