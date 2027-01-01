from struct import pack
import unittest

import clang_static


def candidate(*, parent=2, selection=0, physical_overlap=0):
    # The second .rdata section has only a section auxiliary symbol. It is
    # therefore absent from read_object's scored section payload map.
    pointer = 119
    if physical_overlap == 1:
        pointer = 100
    elif physical_overlap == 2:
        pointer = 111
    header = pack("<HHIIIHH", 0x14c, 2, 0, 123, 6, 0, 0)
    text = pack("<8sIIIIIIHHI", b".text", 0, 0, 5, 100, 105, 0, 1, 0, 0x60501020)
    other = pack("<8sIIIIIIHHI", b".rdata", 0, 0, 4, pointer, 0, 0, 0, 0, 0x40101040)
    code = b"\xe8" + bytes(4) + pack("<IIH", 1, 3, 20)
    labels = (pack("<8sIhHBB", b".text", 0, 1, 0, 3, 1) +
              pack("<IHHIHBBH", 5, 1, 0, 0, 1, 1, 0, 0) +
              pack("<8sIhHBB", b"f", 0, 1, 32, 3, 0) +
              pack("<8sIhHBB", b"external", 0, 0, 32, 2, 0) +
              pack("<8sIhHBB", b".rdata", 0, 2, 0, 3, 1) +
              pack("<IHHIHBBH", 4, 0, 0, 0, parent, selection, 0, 0))
    return header + text + other + code + bytes(8) + labels + pack("<I", 4)


class QStaticReview(unittest.TestCase):
    def test_baseline_without_alias(self):
        clang_static.verify_static(candidate(), "sort", {"f": "sort"})

    def test_unhandled_associative_section_cannot_follow_private_code(self):
        with self.assertRaisesRegex(ValueError, "associative section"):
            clang_static.verify_static(candidate(parent=1, selection=5), "sort", {"f": "sort"})

    def test_ignored_section_cannot_overlap_code_or_relocations(self):
        for overlap in (1, 2):
            with self.assertRaisesRegex(ValueError, "overlapping"):
                clang_static.verify_static(candidate(physical_overlap=overlap), "sort", {"f": "sort"})
