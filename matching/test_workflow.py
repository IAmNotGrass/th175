"""Public-source regression tests for planning and shared declaration checks."""
from pathlib import Path
import shutil
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
import script_abi as abi
import workflow

ROOT = abi.ROOT


class WorkPlan(unittest.TestCase):
    def setUp(self):
        self.cfg = workflow.load(abi.CONTRACT)

    def test_all_registered_modules_have_briefs(self):
        for manifest in ROOT.glob("*/module.toml"):
            module = manifest.parent.name
            with self.subTest(module=module):
                text = workflow.brief(module, self.cfg)
                self.assertIn(workflow.load(manifest)["sha256"], text)
                self.assertEqual("functions.py" in text, (manifest.parent / "symbols.csv").is_file())
                self.assertEqual("link_avs.py" in text, (manifest.parent / "linked/link.toml").is_file())

    def test_units_and_failure_paths(self):
        self.assertIn("core.cpp", workflow.brief("regex", self.cfg))
        self.assertIn("rowreg.cpp", workflow.brief("fileparser_sq", self.cfg))
        self.assertIn("不写输出", workflow.brief("liquid", self.cfg))

    def test_impact_includes_provider_and_link_only(self):
        plan = abi.plan(ROOT, self.cfg, "getFloat")
        self.assertIn("lang_squirrel3.1  函数双编", plan)
        self.assertIn("dynamicshape  独立链接", plan)
        self.assertIn("liquid/bindings.hpp", plan)
        self.assertNotIn("regex/model.cpp", plan)

    def test_wrong_build_cannot_be_attached(self):
        with patch.object(workflow.source_review, "prepare", return_value=({"module": "input"}, {}, {})):
            with self.assertRaisesRegex(ValueError, "模块不同"):
                workflow.review("regex", None, None, self.cfg, "clang++")

    def test_failed_abi_blocks_packet_even_after_pair(self):
        with patch.object(workflow.source_review, "prepare", return_value=({"module": "input"}, {}, {})), \
             patch.object(abi, "check", side_effect=ValueError("声明冲突")):
            with self.assertRaisesRegex(ValueError, "声明冲突"):
                workflow.review("input", None, None, self.cfg, "clang++")


class ContractInventory(unittest.TestCase):
    def setUp(self):
        self.cfg = workflow.load(abi.CONTRACT)
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        for path in [*self.cfg["views"], self.cfg["provider"]["source"], "fileparser_sq/rowreg.cpp"]:
            (self.root / path).parent.mkdir(exist_ok=True, parents=True)
            shutil.copyfile(ROOT / path, self.root / path)

    def test_new_inline_member_needs_review(self):
        (self.root / "extra.hpp").write_text("struct S { int (__cdecl *newSlot)(void*, int, int); };")
        with self.assertRaisesRegex(ValueError, "extra.hpp"):
            abi.inventory(self.root, self.cfg)

    def test_alias_member_needs_review(self):
        (self.root / "extra.hpp").write_text("struct S {\n  Slot getFloat;\n};")
        with self.assertRaisesRegex(ValueError, "extra.hpp"):
            abi.inventory(self.root, self.cfg)

    def test_duplicate_csv_declaration(self):
        (self.root / "fileparser_sq/readcell.cpp").write_text("void __cdecl registerRows(Vm);")
        with self.assertRaisesRegex(ValueError, "registerRows"):
            abi.inventory(self.root, self.cfg)

    def test_comments_and_ordinary_calls_are_not_declarations(self):
        (self.root / "fileparser_sq/test.cpp").write_text(
            '/* int (*newSlot)(int); */\nconst char *s = "void registerRows(Vm);";\nregisterRows(vm);')
        self.assertGreater(abi.inventory(self.root, self.cfg), 0)

    def test_changed_provider_binding(self):
        file = self.root / self.cfg["provider"]["source"]
        file.write_text(file.read_text().replace("&sq_fn_0a150", "&sq_fn_09950"))
        with self.assertRaisesRegex(ValueError, "newSlot"):
            abi.inventory(self.root, self.cfg)

    def test_missing_contract_is_not_clean(self):
        del self.cfg["slots"]["getString"]
        with self.assertRaisesRegex(ValueError, "缺少"):
            abi.inventory(self.root, self.cfg)


@unittest.skipUnless(shutil.which("clang++"), "C++ syntax checks need clang++")
class X86Probe(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.cfg = workflow.load(abi.CONTRACT)

    def reject(self, unit, before, after, message):
        code = (ROOT / unit).read_text()
        self.assertIn(before, code)
        dst = self.root / unit
        dst.parent.mkdir(parents=True, exist_ok=True)
        checks = dict(abi.probes(self.cfg))[unit]
        dst.write_text(code)
        abi.compile_probe(self.root, unit, checks, "clang++")
        dst.write_text(code.replace(before, after, 1))
        with self.assertRaisesRegex(ValueError, message):
            abi.compile_probe(self.root, unit, checks, "clang++")

    def test_ignored_return_type(self):
        self.reject(abi.CSV_HEADER, "int(__cdecl *newSlot)", "void(__cdecl *newSlot)", "newSlot signature")

    def test_calling_convention(self):
        self.reject(abi.CSV_HEADER, "__cdecl *newSlot", "__stdcall *newSlot", "newSlot signature")

    def test_offset_with_unchanged_total_size(self):
        self.reject(abi.CSV_HEADER, "void *unused138[14];\n    int(__cdecl *newSlot)(Vm, int, int); // 0x170\n"
                    "    void *unused174[26];", "void *unused138[13];\n    int(__cdecl *newSlot)(Vm, int, int);\n"
                    "    void *unused174[27];", "newSlot offset")

    def test_output_indirection(self):
        self.reject("fileparser_sq/script.hpp", "int, const char **", "int, const char *", "getString signature")

