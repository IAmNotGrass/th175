"""Synthetic archive selection tests, no compiler or libraries required."""
import unittest

from functions import registry
from library import library_layout, select_member, unique_member


class Library(unittest.TestCase):
    def test_member_name_is_unique(self):
        self.assertEqual(unique_member("unrelated.obj\nD:\\data\\test.obj\n", "test.obj"),
                         "D:\\data\\test.obj")
        for listing in ["other.obj", "a/test.obj\nb/test.obj"]:
            with self.assertRaises(ValueError):
                unique_member(listing, "test.obj")

    def test_selection_is_independent(self):
        rows = registry(["rva,size,kind,name,symbol", "0,4,crt,first,f",
                         "8,0,external,second,g"], 32)
        layout = library_layout(rows, [{"functions": {"g": 6}}], {"h": 16}, 32)
        selected = select_member(layout, {"g": 6})
        self.assertEqual((selected["f"]["size"], selected["g"]["size"]), (0, 6))
        self.assertEqual((rows["f"]["size"], rows["g"]["size"]), (4, 0))
        self.assertEqual(layout["f"]["size"], 4)

    def test_invalid_ranges(self):
        rows = registry(["rva,size,kind,name,symbol", "0,4,crt,first,f",
                         "8,0,external,second,g"], 32)
        for functions, extra in [({}, {}), ({"f": 3}, {}), ({"g": 1}, {"g": 8}),
                                 ({"g": 0}, {}), ({"g": 1}, {"h": 32}),
                                 ({"g": 25}, {}), ({"g": 4}, {"h": 10}),
                                 ({"g": 4}, {"h": 3})]:
            with self.assertRaises(ValueError):
                library_layout(rows, [{"functions": functions}], extra, 32)
        with self.assertRaises(ValueError):
            library_layout(rows, [{"functions": {"g": 6}}] * 2, {}, 32)
