"""Exercise the standalone COFF path without a compiler or a game image."""
import sys
import tempfile
import unittest
from hashlib import sha256
from pathlib import Path
from subprocess import CompletedProcess
from types import SimpleNamespace
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
import clang_probe
import functions
from test_coff import example


class ClangProbeTests(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        self.compiler = self.root / "clang-cl"
        self.compiler.write_bytes(b"compiler")
        self.digest = sha256(b"compiler").hexdigest()

    def test_unpinned_compiler_stops_before_execution(self):
        with patch("clang_probe.subprocess.run") as run, self.assertRaisesRegex(ValueError, "compiler SHA"):
            clang_probe.compile_object(self.compiler, b"", [], "bad")
        run.assert_not_called()

    def test_check_all_library_hashes(self):
        libraries = {name: sha256(name.encode()).hexdigest() for name in ("front", "back")}
        for name in libraries:
            (self.root / name).write_text(name)
        with patch.object(clang_probe, "LIBRARIES", libraries):
            clang_probe.verify_libraries(self.root)
            (self.root / "back").write_bytes(b"changed")
            with self.assertRaisesRegex(ValueError, "library SHA-256: back"):
                clang_probe.verify_libraries(self.root)

    def test_exact_object_and_clean_environment(self):
        def compile_one(command, *, cwd, env, **kwargs):
            self.assertEqual((Path(cwd) / "model.cpp").read_bytes(), b"source")
            self.assertEqual(command[0], str(self.compiler))
            self.assertTrue({"--target=i686-pc-windows-msvc", "/Brepro", "/c", "/X", "/Zl", "/O2"} <= set(command))
            self.assertNotIn("CL", env)
            self.assertNotIn("INCLUDE", env)
            (Path(cwd) / "model.obj").write_bytes(b"complete object")
            return CompletedProcess(command, 0, b"", b"")
        with patch("clang_probe.verify_libraries") as verify, patch("clang_probe.subprocess.run", compile_one):
            obj, info = clang_probe.compile_object(self.compiler, b"source", ["/O2"], self.digest)
        verify.assert_called_once()
        self.assertEqual(obj, b"complete object")
        self.assertEqual(info["source_sha256"], sha256(b"source").hexdigest())
        self.assertNotIn("headers", info)

    def test_pinned_legacy_profile_is_isolated(self):
        compiler = self.root / "bin/clang-cl"
        compiler.parent.mkdir()
        compiler.write_bytes(b"compiler")
        lib = self.root / "lib"
        lib.mkdir()
        (lib / "backend.so").write_bytes(b"backend")
        libraries = {"backend.so": sha256(b"backend").hexdigest()}

        def compile_one(command, *, cwd, env, **kwargs):
            self.assertEqual(env["LD_LIBRARY_PATH"], str(lib))
            self.assertNotIn("--no-default-config", command)
            (Path(cwd) / "model.obj").write_bytes(b"complete")
            return CompletedProcess(command, 0, b"", b"")

        with patch.object(clang_probe, "CLANG14_SHA256", self.digest), \
                patch.object(clang_probe, "CLANG14_LIBRARIES", libraries), \
                patch("clang_probe.subprocess.run", side_effect=compile_one) as run:
            obj, info = clang_probe.compile_object(compiler, b"source", [], self.digest)
            self.assertEqual(obj, b"complete")
            self.assertEqual(info["library_sha256"], libraries)
            config = compiler.parent / "clang-cl.cfg"
            config.write_text("/O1")
            with self.assertRaisesRegex(ValueError, "unexpected configuration"):
                clang_probe.compile_object(compiler, b"source", [], self.digest)
            config.unlink()
            (lib / "backend.so").write_bytes(b"changed")
            with self.assertRaisesRegex(ValueError, "library SHA"):
                clang_probe.compile_object(compiler, b"source", [], self.digest)
            run.assert_called_once()

    def test_default_compiler_is_selected_by_pinned_hash(self):
        legacy = clang_probe.default_compiler(clang_probe.CLANG14_SHA256)
        self.assertEqual(legacy.parts[-3:], ("clang-14.0.6", "bin", "clang-cl"))
        self.assertEqual(clang_probe.default_compiler("other"), Path("/usr/bin/clang-cl"))

    def test_compilation_error_never_uses_an_object(self):
        failure = CompletedProcess(["clang-cl"], 1, b"", b"bad source")
        with patch("clang_probe.verify_libraries"), patch("clang_probe.subprocess.run", return_value=failure):
            with self.assertRaisesRegex(ValueError, "bad source"):
                clang_probe.compile_object(self.compiler, b"source", [], self.digest)

    def test_headers_are_staged_and_hashed_per_translation_unit(self):
        source = b'#include "vm.hpp"\n'
        vm = b"struct Vm;\r\n"
        (self.root / "vm.hpp").write_bytes(vm)
        (self.root / "unused.hpp").write_bytes(b"not declared")

        def compile_one(command, *, cwd, **kwargs):
            root = Path(cwd)
            self.assertEqual(sorted(p.name for p in root.iterdir()), ["model.cpp", "vm.hpp"])
            self.assertEqual((root / "model.cpp").read_bytes(), source)
            self.assertEqual((root / "vm.hpp").read_bytes(), vm)
            (self.root / "vm.hpp").write_bytes(b"changed after staging")
            (root / "model.obj").write_bytes(b"synthetic object")
            return CompletedProcess(command, 0, b"", b"")

        with patch("clang_probe.verify_libraries"), patch("clang_probe.subprocess.run", compile_one):
            obj, info = clang_probe.compile_object(self.compiler, source, [], self.digest,
                                                   module_dir=self.root, headers=["vm.hpp"])
        self.assertEqual(obj, b"synthetic object")
        self.assertEqual(info["headers"], {"vm.hpp": sha256(vm).hexdigest()})

    def test_invalid_header_paths_and_duplicates_stop_before_execution(self):
        for headers in ("vm.hpp", {"vm.hpp": True}, None, ["../vm.hpp"], ["a/vm.hpp"], ["C:vm.hpp"],
                        [".hpp"], ["AVS_ABI.hpp"], ["a\\vm.hpp"], ["NUL.hpp"], [7],
                        ["vm.hpp", "vm.hpp"], ["vm.hpp", "VM.hpp"]):
            with self.subTest(headers=headers), patch("clang_probe.subprocess.run") as run:
                with self.assertRaises(ValueError):
                    clang_probe.compile_object(self.compiler, b"", [], self.digest,
                                               module_dir=self.root, headers=headers)
                run.assert_not_called()

    def test_rejects_missing_directory_and_symlink_header(self):
        (self.root / "directory.hpp").mkdir()
        (self.root / "symlink.hpp").symlink_to(self.compiler)
        (self.root / "dangling.hpp").symlink_to(self.root / "absent.hpp")
        for name in ("missing.hpp", "directory.hpp", "symlink.hpp", "dangling.hpp"):
            with self.subTest(name=name), patch("clang_probe.verify_libraries"), patch("clang_probe.subprocess.run") as run:
                with self.assertRaises(ValueError):
                    clang_probe.compile_object(self.compiler, b"", [], self.digest,
                                               module_dir=self.root, headers=[name])
                run.assert_not_called()

    def test_exact_header_name_may_be_shared_but_case_variant_is_rejected(self):
        config = dict(clang_headers=["vm.hpp"], clang_units={"push": {"headers": ["vm.hpp"]}, "allocator": {}})
        clang_probe.validate_clang_headers(config)
        config["clang_units"]["push"]["headers"] = ["VM.hpp"]
        with self.assertRaisesRegex(ValueError, "ambiguous local header spelling"):
            clang_probe.validate_clang_headers(config)

    def test_additional_unit_receives_its_own_header_list(self):
        (self.root / "push.cpp").write_bytes(b"push translation unit")
        config = dict(base=0, flags=["/O2"], compiler_sha256=self.digest, clang_headers=["main.hpp"],
                      clang_units={"push": {"headers": ["vm.hpp"], "flags": ["/Gy"]}})
        args = SimpleNamespace(cl=self.compiler, object=None)
        report = {}
        obj = example()
        with patch("clang_probe.compile_object", return_value=(obj, {"headers": {"vm.hpp": "hash"}})) as compile_one, \
                patch("functions.check", return_value={"passed": True}), patch("jmcprobe.merge_unit"):
            objects = functions.compare_clang_units(args, config, self.root, b"", {"push": {}}, report)
        compile_one.assert_called_once_with(self.compiler, b"push translation unit", ["/O2", "/Gy"], self.digest,
                                            module_dir=self.root, headers=["vm.hpp"])
        self.assertEqual(objects, {"push.obj": obj})
        self.assertEqual(report["clang_units"]["push"]["build"]["headers"], {"vm.hpp": "hash"})
