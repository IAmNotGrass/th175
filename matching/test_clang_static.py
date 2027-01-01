"""Synthetic i386 objects. No compiler, private files or image required."""
from struct import pack
import unittest

from clang_static import static_owners, verify_static
from functions import check


def unit(name=b"f", storage=3, typ=32, offset=0, alias=False, assoc=1, selection=1, size=5, flags=0x60501020):
    header = pack("<HHIIIHH", 0x14c, 1, 0, 75, 4 + int(alias), 0, 0)
    section = pack("<8sIIIIIIHHI", b".text", 0, 0, 5, 60, 65, 0, 1, 0, flags)
    data = bytes(5) + pack("<IIH", 1, 3, 20)
    label = pack("<8sIhHBB", b".text", 0, 1, 0, 3, 1)
    aux = pack("<IHHIHBBH", size, 1, 0, 0, assoc, selection, 0, 0)
    symbol = pack("<8sIhHBB", name, offset, 1, typ, storage, 0)
    ext = pack("<8sIhHBB", b"external", 0, 0, 0, 2, 0)
    other = pack("<8sIhHBB", b"other", 0, 1, 0, 3, 0) if alias else b""
    return header + section + data + label + aux + symbol + ext + other + pack("<I", 4)


class TestStatic(unittest.TestCase):
    def setUp(self):
        self.config = dict(driver="clang-cl", clang_units={"aux": dict(functions=["f"], static_functions=["f"])})
        self.rows = dict(f=dict(name="test", rva=0, size=5, kind="plugin"),
                         external=dict(name="target", rva=16, size=0, kind="external"))
        self.owners = static_owners(self.config, self.rows)

    def test_full_private_relocation(self):
        obj = unit()
        verify_static(obj, "aux", self.owners)
        image = pack("<BI", 0, 11) + bytes(12)
        report = check(image, 0, self.rows, obj, include_static=True)
        self.assertTrue(report["passed"])
        self.assertEqual(report["results"][0]["relocations"],
                         [dict(offset=1, symbol="external", type="REL32")])
        self.assertFalse(check(bytes(17), 0, self.rows, obj, include_static=True)["passed"])
        with self.assertRaises(ValueError):
            check(image, 0, self.rows, obj)

    def test_bad_symbols_and_sections(self):
        for obj in (unit(b"g"), unit(storage=2), unit(typ=0), unit(offset=1), unit(alias=True),
                    unit(assoc=2), unit(selection=2), unit(size=4), unit(flags=0x60500020)):
            with self.assertRaises(ValueError):
                verify_static(obj, "aux", self.owners)
        for obj in (unit(), unit(storage=2)):
            with self.assertRaises(ValueError):
                verify_static(obj, "model", self.owners)

    def test_opt_in(self):
        for value in ([], True, ["other"], ["f", "f"]):
            cfg = dict(driver="clang-cl", clang_units={"aux": dict(functions=["f"], static_functions=value)})
            with self.assertRaises(ValueError):
                static_owners(cfg, self.rows)
        for changed in ({}, dict(self.rows, alias=self.rows["f"]), dict(self.rows, f=dict(kind="external"))):
            with self.assertRaises(ValueError):
                static_owners(self.config, changed)
        with self.assertRaises(ValueError):
            static_owners(dict(self.config, folded_functions={"alias": "f"}), self.rows)
        verify_static(b"", "aux", {})


if __name__ == "__main__":
    unittest.main()
