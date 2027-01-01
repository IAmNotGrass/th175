"""Synthetic CRT TLS layout and COFF relocation checks."""
from struct import pack, pack_into
import unittest

from coff import relocate
from tlsprobe import verify_map


class ThreadLocalStatics(unittest.TestCase):
    def setUp(self):
        self.image = bytearray(1024)
        pack_into("<I", self.image, 60, 64)
        pack_into("<II", self.image, 64 + 24 + 96 + 9 * 8, 512, 24)
        pack_into("<III", self.image, 512, 0x1400 - 16, 0x1400 - 8, 0x1300)
        pack_into("<II", self.image, 1008, 0, 0x80000000)
        self.rows = {"__tls_index": {"rva": 768}, "__Init_thread_header": {"rva": 120},
                     "__Init_thread_footer": {"rva": 100}}
        self.map = b"""
 0000:0000002c __tls_array 0000002c <absolute>
 0001:00000010 __Init_thread_footer 10001010 f thread_safe_statics.obj
 0001:00000024 __Init_thread_header 10001024 f thread_safe_statics.obj
 0002:00000780 __tls_start 10002780 tlssup.obj
 0002:00000784 __Init_thread_epoch 10002784 thread_safe_statics.obj
 0002:00000788 __tls_end 10002788 tlssup.obj
 0003:00000000 __tls_index 10003000 tlssup.obj
"""

    def layout(self):
        return verify_map(self.map, self.image, 0x1000, self.rows)

    def test_verified_tls_operands_ignore_image_base(self):
        refs = [(0, "__tls_array", 6), (4, "__Init_thread_epoch", 11)]
        self.assertEqual(relocate(bytes(8), refs, 0x500000, {}, tls=self.layout()), pack("<II", 44, 4))

    def test_wrong_or_unverified_relocation_is_rejected(self):
        for kind in (6, 20, 11):
            with self.subTest(kind=kind), self.assertRaises(ValueError):
                relocate(bytes(4), [(0, "__Init_thread_epoch", kind)], 0, {},
                         tls=None if kind == 11 else self.layout())
        with self.assertRaises(ValueError):
            relocate(bytes(4), [(0, "other", 11)], 0, {"other": 4}, tls=self.layout())

    def test_tls_addend_and_ambiguous_address_are_rejected(self):
        refs = [(0, "__tls_array", 6)]
        with self.assertRaises(ValueError):
            relocate(pack("<I", 1), refs, 0, {}, tls=self.layout())
        with self.assertRaises(ValueError):
            relocate(bytes(4), refs, 0, {"__tls_array": 44}, tls=self.layout())

    def test_wrong_absolute_value_or_member_fails(self):
        original = self.map
        for key, bad in ((b"0000002c", b"00000030"), (b"tlssup.obj", b"other.obj"),
                         (b"10002784", b"10002788"), (b"10001024", b"10001030")):
            with self.subTest(key=key), self.assertRaises(ValueError):
                self.map = original.replace(key, bad)
                self.layout()

    def test_duplicate_and_missing_map_entries_fail(self):
        original = self.map
        for data in (original + original, original.replace(b"__tls_index", b"other")):
            self.map = data
            with self.assertRaises(ValueError):
                self.layout()

    def test_mapped_template_and_index_are_checked(self):
        for index in (512, 520, 1015):
            with self.subTest(index=index), self.assertRaises(ValueError):
                self.image[index] ^= 1
                self.layout()
            self.image[index] ^= 1
