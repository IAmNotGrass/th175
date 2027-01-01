import struct
import unittest
from test_linked_pe import fixture
from linked_pe import mapped
from pe_abi import abi


def specimen():
    b = bytearray(mapped(fixture()))
    opt = 0x98
    struct.pack_into('<HH', b, opt+68, 2, 0x140)
    struct.pack_into('<II', b, opt+96, 0x1100, 0x80)
    struct.pack_into('<II', b, opt+104, 0x1200, 40)
    struct.pack_into('<IIIIIII', b, 0x110c, 0x1150, 7, 1, 1, 0x1160, 0x1164, 0x1168)
    b[0x1150:0x1156] = b'x.dll\0'
    struct.pack_into('<IIH', b, 0x1160, 0x1000, 0x1170, 0)
    b[0x1170:0x1174] = b'foo\0'
    struct.pack_into('<IIIII', b, 0x1200, 0x1250, 0, 0, 0x1240, 0x1260)
    b[0x1240:0x1246] = b'k.dll\0'
    struct.pack_into('<III', b, 0x1250, 0x1270, 0x80000008, 0)
    struct.pack_into('<H', b, 0x1270, 5)
    b[0x1272:0x1276] = b'bar\0'
    return b


class TestAbi(unittest.TestCase):
    def test_tables(self):
        x = abi(specimen())
        self.assertEqual(x['export_slots'], 1)
        self.assertEqual(x['exports'], [dict(name='foo', ordinal=7, rva=0x1000)])
        self.assertEqual(x['imports'], [dict(dll='k.dll', functions=[dict(name='bar', hint=5), dict(ordinal=8)])])
        self.assertEqual((x['subsystem'], x['dll_characteristics']), (2, 0x140))
    def test_bounds(self):
        b = specimen()
        struct.pack_into('<I', b, 0x1164, len(b))
        with self.assertRaises(ValueError): abi(b)
        b = specimen()
        struct.pack_into('<H', b, 0x1168, 1)
        with self.assertRaises(ValueError): abi(b)
        b = specimen()
        struct.pack_into('<I', b, 0x1200, 0)
        with self.assertRaises(ValueError): abi(b)

if __name__ == '__main__': unittest.main()
