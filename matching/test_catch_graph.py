"""Independent negative cases against opt-in, code-only x86 EH3 catch support."""
from struct import pack, pack_into
import unittest

from test_exception_reference_identity import make_object
from exception_sections import check_exceptions

CODE = 0x60501020
DATA = 0x40501040


def compare(*, append_source=None, rogue_target=None, catch_offset=8,
            false_namesake=False, catch_section=1, owner_size=12, base=0):
    handler = "__ehhandler$f"
    frame = "__ehfuncinfo$f"
    unwind = "__unwindtable$f"
    block = "__tryblocktable$f"
    clause = "__catchsym$f$5"
    target = "__catch$f$0"
    body_rva, handler_rva, frame_rva = 0, 16, 32
    raw_frame = pack("<9I4i9I", 0x19930522, 2, 0, 1, 0, 0, 0, 0, 1,
                     -1, 0, -1, 0, 0, 0, 1, 1, 0, 0x40, 0, 0, 0)
    frame_relocs = [(8, "unwind", 6), (16, "block", 6), (68, "clause", 6), (84, "catch", 6)]
    symbols = [
        ("owner", "f", 1, 0, 0x20, 2),
        ("handler", handler, 2, 0, 0x20, 3),
        ("frame", frame, 3, 0, 0, 3),
        ("unwind", unwind, 3, 36, 0, 3),
        ("block", block, 3, 52, 0, 3),
        ("clause", clause, 3, 72, 0, 3),
        ("catch", target, catch_section, catch_offset, 0x20, 3),
    ]
    if false_namesake:
        symbols.append(("catch-undefined", target, 0, 0, 0, 2))
        frame_relocs[-1] = (84, "catch-undefined", 6)
    sections = [
        (b".text", bytes(12), [(0, "handler", 6)], CODE),
        (b".text$eh", bytes(8), [(0, "frame", 6)], CODE),
        (b".xdata$x", raw_frame, frame_relocs, DATA),
    ]
    if append_source is not None:
        if append_source == "unregistered":
            sections.append((b".rdata", bytes(4), [(0, rogue_target, 6)], DATA & ~0x1000))
        elif append_source == "registered":
            sections.append((b".rdata", bytes(4), [(0, rogue_target, 6)], DATA))
            symbols.append(("foreign", "foreign", 4, 0, 0, 2))
        else:
            raise ValueError(append_source)
    obj = make_object(sections, symbols)
    rows = {"f": dict(name="f", rva=body_rva, size=owner_size),
            handler: dict(name=handler, rva=handler_rva, size=0)}
    image = bytearray(128)
    image[frame_rva:frame_rva + len(raw_frame)] = raw_frame
    for at, value in [(0, 16), (16, 32), (40, 68), (48, 84), (100, 104), (116, catch_offset)]:
        pack_into("<I", image, at, (base + value) & 0xffffffff)
    entries = [dict(owner="f", start=handler, code=handler_rva, code_size=8,
                    data=frame_rva, data_size=88, catch_all=True)]
    return check_exceptions(image, base, rows, obj, entries, {})


class CatchGraphTests(unittest.TestCase):
    def test_valid_graph_passes(self):
        self.assertTrue(compare()["passed"])

    def test_undefined_catch_namesake_cannot_satisfy_native_relocation(self):
        with self.assertRaises((KeyError, ValueError)):
            compare(false_namesake=True)

    def test_catch_target_is_bound_to_exact_section_index(self):
        with self.assertRaises((KeyError, ValueError)):
            compare(catch_section=2, catch_offset=4)

    def test_unselected_section_must_not_reference_private_graph(self):
        for target in ("handler", "frame", "unwind", "block", "clause", "catch"):
            with self.subTest(target=target), self.assertRaises(ValueError):
                compare(append_source="unregistered", rogue_target=target)

    def test_selected_section_must_not_reference_private_unwind_table(self):
        with self.assertRaises(ValueError):
            compare(append_source="registered", rogue_target="unwind")

    def test_catch_entry_cannot_point_inside_a_relocation_operand(self):
        with self.assertRaises(ValueError):
            compare(catch_offset=1)

    def test_image_addresses_for_frame_graph_cannot_wrap(self):
        with self.assertRaises(ValueError):
            compare(base=0xfffffff0)


if __name__ == "__main__":
    unittest.main(verbosity=2)
