import json
import struct
import unittest
from linked_pe import mapped, compare
from pathlib import Path
from link_avs import input_path


def fixture(base=0x400000, value=None, reloc=True):
    b = bytearray(0x600)
    b[:2] = b'MZ'
    struct.pack_into('<I', b, 60, 0x80)
    b[0x80:0x84] = b'PE\0\0'
    struct.pack_into('<HH', b, 0x84, 0x14c, 2)
    struct.pack_into('<H', b, 0x94, 0xe0)
    o = 0x98
    struct.pack_into('<H', b, o, 0x10b)
    struct.pack_into('<I', b, o+16, 0x1000)
    struct.pack_into('<I', b, o+28, base)
    struct.pack_into('<I', b, o+56, 0x3000)
    struct.pack_into('<I', b, o+60, 0x200)
    struct.pack_into('<I', b, o+92, 16)
    if reloc:
        struct.pack_into('<II', b, o+96+40, 0x2000, 12)
    for pos, name, vs, rva, sz, off in [(0x178, b'.text', 0x10, 0x1000, 0x200, 0x200), (0x1a0, b'.reloc', 12, 0x2000, 0x200, 0x400)]:
        b[pos:pos+len(name)] = name
        struct.pack_into('<IIII', b, pos+8, vs, rva, sz, off)
    struct.pack_into('<I', b, 0x204, base + 0x123 if value is None else value)
    struct.pack_into('<IIHH', b, 0x400, 0x1000, 12, 0x3004, 0)
    return bytes(b)


class TestLinked(unittest.TestCase):
    def test_mapping_and_relocation(self):
        original = fixture()
        image = mapped(original, 0x500000)
        self.assertEqual(struct.unpack_from('<I', image, 0x1004)[0], 0x500123)
        self.assertEqual(struct.unpack_from('<I', original, 0x204)[0], 0x400123)
        self.assertEqual(len(image), 0x3000)

    def test_compare(self):
        reference = fixture(0x500000)
        candidate = fixture(0x400000)
        result = compare(reference, candidate)
        json.dumps(result)
        text = result['sections'][0]['raw_comparison']
        self.assertEqual(text['equal_bytes'], 15)
        self.assertEqual(text['first_difference'], 6)
        self.assertEqual(result['relocated_text']['equal_bytes'], 16)
        self.assertIsNone(result['relocated_text']['first_difference'])
        self.assertEqual(result['sections'][0]['loaded_comparison']['equal_bytes'], 16)
        self.assertEqual(result['sections'][0]['loaded_comparison']['reference_sha256'], result['sections'][0]['loaded_comparison']['candidate_sha256'])

    def test_invalid_relocation(self):
        with self.assertRaises(ValueError):
            mapped(fixture(reloc=False), 0x500000)
        b = bytearray(fixture())
        struct.pack_into('<H', b, 0x408, 0xa004)
        with self.assertRaises(ValueError):
            mapped(bytes(b), 0x500000)

    def test_relocation_bounds_and_overlap(self):
        for page, block, a, b in [(0x1001, 12, 0x3004, 0), (0x3000, 12, 0x3004, 0),
                                   (0x1000, 12, 0x3004, 0x3006), (0x1000, 14, 0x3004, 0),
                                   (0x1000, 12, 0x3fff, 0)]:
            image = bytearray(fixture())
            struct.pack_into('<IIHH', image, 0x400, page, block, a, b)
            with self.subTest(page=page, block=block, a=a, b=b):
                with self.assertRaises(ValueError): mapped(bytes(image), 0x500000)

    def test_last_byte_difference(self):
        candidate = bytearray(fixture())
        candidate[0x20f] = 1
        result = compare(fixture(), bytes(candidate))
        row = result['sections'][0]
        self.assertEqual(row['raw_comparison']['first_difference'], 15)
        self.assertEqual(row['loaded_comparison']['equal_bytes'], 15)
        self.assertNotEqual(row['loaded_comparison']['reference_sha256'], row['loaded_comparison']['candidate_sha256'])

    def test_virtual_zero_fill(self):
        b = bytearray(fixture())
        struct.pack_into('<I', b, 0x178+16, 8)
        image = mapped(bytes(b))
        self.assertEqual(image[0x1008:0x1010], bytes(8))

class LinkedInputRouteTests(unittest.TestCase):
    def test_random_shared_registration_stays_module_relative(self):
        source = Path("fixture/random/linked")
        self.assertEqual(input_path(source, "random", "script_registration.hpp"),
                         source.parent / "script_registration.hpp")

    def test_random_regular_source_and_other_module_remain_local(self):
        source = Path("fixture/random/linked")
        self.assertEqual(input_path(source, "random", "script.cpp"), source / "script.cpp")
        other = Path("fixture/system/linked")
        self.assertEqual(input_path(other, "system", "model.cpp"), other.parent / "model.cpp")


if __name__ == '__main__':
    unittest.main()
