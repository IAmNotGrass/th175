"""Offline checks for source review preparation. No private inputs required."""
from hashlib import sha256
import json
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import source_review as review


class ReviewTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.dirs = [self.root / name for name in ("one", "two")]
        self.module = self.root / "sample"
        self.module.mkdir()
        config = b'source="model.cpp"\nsha256="sample"\nsnapshot="image"\nflags=["/O2"]\n'
        (self.module / "module.toml").write_bytes(config)
        (self.module / "symbols.csv").write_bytes(b"")
        (self.module / "model.cpp").write_bytes(b"void f() {}")
        self.report = dict(kind="mapped-function-comparison", module="sample", passed=True,
                           scope="plugin-only", plugin_functions=1, excluded_pending=["unverified"],
                           snapshot="image", snapshot_sha256="sample", config_sha256=sha256(config).hexdigest(),
                           symbols_sha256=sha256(b"").hexdigest(), object_sha256=sha256(b"obj").hexdigest(),
                           build=dict(sources={"model.cpp": sha256(b"void f() {}").hexdigest()},
                                      compiler_sha256="compiler", steps=[dict(command=["cl", "/O2"])]),
                           results=[dict(name="f", identical=True, size=1, built_size=1,
                                         candidate_sha256="a", reference_sha256="a", differing_bytes=0)])
        for path in self.dirs:
            path.mkdir()
            (path / "model.obj").write_bytes(b"obj")
        self.save()

    def save(self):
        for path in self.dirs:
            (path / "report.json").write_text(json.dumps(self.report))

    def prepare(self):
        return review.prepare(*self.dirs, self.root)

    def test_no_automatic_approval(self):
        text = review.card(*self.prepare())
        self.assertIn("源码待审", text)
        self.assertIn("unverified", text)

    def test_shared_build(self):
        with self.assertRaises(ValueError):
            review.prepare(self.dirs[0], self.dirs[0], self.root)

    def test_stale_source(self):
        (self.module / "model.cpp").write_text("changed")
        with self.assertRaisesRegex(ValueError, "摘要"):
            self.prepare()

    def test_changed_object(self):
        (self.dirs[1] / "model.obj").write_bytes(b"other")
        with self.assertRaisesRegex(ValueError, "摘要"):
            self.prepare()

    def test_different_flags(self):
        self.report["build"]["steps"][0]["command"].append("/Os")
        (self.dirs[1] / "report.json").write_text(json.dumps(self.report))
        with self.assertRaisesRegex(ValueError, "不一致"):
            self.prepare()

    def test_failed_exception_check(self):
        self.report["exception_sections"] = {"passed": False}
        self.save()
        with self.assertRaisesRegex(ValueError, "异常节"):
            self.prepare()

    def test_incomplete_match(self):
        self.report["results"][0]["built_size"] = 2
        self.save()
        with self.assertRaisesRegex(ValueError, "未完整匹配"):
            self.prepare()

    def test_object_only(self):
        self.report["build"]["prebuilt"] = "model.obj"
        self.save()
        with self.assertRaisesRegex(ValueError, "预编译"):
            self.prepare()

    def test_lexical_prompts(self):
        text = """// reinterpret_cast<int>(reinterpret_cast<int>(a))
        auto d = reinterpret_cast<char *>(a) - reinterpret_cast<char *>(b);
        auto p = reinterpret_cast<T *>(
            reinterpret_cast<unsigned>(a) + 4);
        /* __builtin_expect */
        """
        self.assertEqual(review.findings(text), [(3, "嵌套 reinterpret_cast"), (4, "地址转整数")])

    def test_memory_and_codegen_prompts(self):
        text = """auto p = static_cast<void **>(data)[-1];
        query(id, reinterpret_cast<void **>(&out));
        auto d = reinterpret_cast<unsigned>(end) - reinterpret_cast<unsigned>(begin);
        _ReadWriteBarrier();
        unsigned i = static_cast<volatile unsigned &>(n);
        __forceinline int count();
        #pragma function(memset)
        """
        self.assertEqual(review.findings(text), [
            (1, "负下标与分配头"), (2, "输出指针类型"), (3, "地址转整数"),
            (4, "编译器屏障"), (5, "强制内存访问"),
            (6, "内联或库调用控制"), (7, "内联或库调用控制")])

    def test_prompts_ignore_trivia_and_siblings(self):
        text = """// _ReadWriteBarrier();
        auto name = "x[-1] noinline";
        auto n = reinterpret_cast<char *>(end) - reinterpret_cast<char *>(begin);
        /* static_cast<volatile int &>(x); */
        """
        self.assertEqual(review.findings(text), [])
