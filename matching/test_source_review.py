"""Offline checks for source review preparation. No private inputs required."""
from copy import deepcopy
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
        config = b'source="model.cpp"\nsha256="sample"\nsnapshot="image"\nflags=["/O2"]\npending=["unverified"]\n'
        (self.module / "module.toml").write_bytes(config)
        this_registry = b"rva,size,kind,name,symbol\n0x10,1,plugin,f,f\n0x20,2,plugin,unverified,unverified\n"
        (self.module / "symbols.csv").write_bytes(this_registry)
        (self.module / "model.cpp").write_bytes(b"void f() {}")
        self.report = dict(kind="mapped-function-comparison", module="sample", passed=True,
                           scope="plugin-only", plugin_functions=1, plugin_bytes=1, crt_functions=0, crt_bytes=0,
                           literal_bytes=0, vtable_bytes=0, excluded_pending=["unverified"],
                           snapshot="image", snapshot_sha256="sample", config_sha256=sha256(config).hexdigest(),
                           symbols_sha256=sha256(this_registry).hexdigest(), object_sha256=sha256(b"obj").hexdigest(),
                           build=dict(sources={"model.cpp": sha256(b"void f() {}").hexdigest()},
                                       source_sha256=sha256(b"void f() {}").hexdigest(),
                                      compiler_sha256="compiler", steps=[dict(command=["cl", "/O2"])]),
                           results=[dict(name="f", rva="0x10", kind="plugin", identical=True, size=1, built_size=1,
                                         candidate_sha256=sha256(b"synthetic").hexdigest(),
                                         reference_sha256=sha256(b"synthetic").hexdigest(), differing_bytes=0,
                                         relocations=[])])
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
        self.assertIn("不能证明构建过程独立", text)
        self.assertIn("未独立确认完整应有范围或重算字节", text)
        self.assertIn("未重新解释符号或重算对象字节", text)

    def test_main_source_combined_digest_required_and_consistent(self):
        original = self.report["build"].pop("source_sha256")
        self.save()
        with self.assertRaisesRegex(ValueError, "主单元合并"):
            self.prepare()
        self.report["build"]["source_sha256"] = "0" * 64
        self.save()
        with self.assertRaisesRegex(ValueError, "主单元合并"):
            self.prepare()
        self.report["build"]["source_sha256"] = original
        self.save()
        self.prepare()

    def test_msvc_combined_digest_uses_manifest_order_not_report_order(self):
        names = ["model.cpp", "other.cpp", "third.cpp"]
        data = [b"void f() {}", b"void g() {}", b"\n"]
        for name, content in zip(names, data):
            (self.module / name).write_bytes(content)
        cfg = {"source": names[0], "ltcg": {"sources": names[1:], "registered_roots": True}}
        build = {"sources": dict(reversed([(name, sha256(content).hexdigest())
                                               for name, content in zip(names, data)])),
                 "source_sha256": sha256(b"\n".join(data)).hexdigest()}
        self.assertEqual(list(review.main_source_identity(self.module, cfg, build)), names)
        build["source_sha256"] = sha256(b"\n".join(reversed(data))).hexdigest()
        with self.assertRaisesRegex(ValueError, "主单元合并"):
            review.main_source_identity(self.module, cfg, build)
        cfg["ltcg"]["sources"].append(names[0])
        with self.assertRaisesRegex(ValueError, "重复"):
            review.main_source_identity(self.module, cfg, build)

    def test_clang_single_source_identity(self):
        cfg = {"source": "model.cpp", "driver": "clang-cl"}
        build = deepcopy(self.report["build"])
        review.main_source_identity(self.module, cfg, build)
        build["source_sha256"] = "0" * 64
        with self.assertRaisesRegex(ValueError, "主单元合并"):
            review.main_source_identity(self.module, cfg, build)

    def test_interface_identity_requires_exact_producer_branch(self):
        cfg = {"source": "model.cpp", "ltcg": {"support": "synthetic.cpp"}}
        build = deepcopy(self.report["build"])
        with self.assertRaisesRegex(ValueError, "接口头"):
            review.main_source_identity(self.module, cfg, build)
        build["interface_sha256"] = sha256(b"").hexdigest()
        review.main_source_identity(self.module, cfg, build)
        cfg["ltcg"]["registered_roots"] = True
        with self.assertRaisesRegex(ValueError, "接口头"):
            review.main_source_identity(self.module, cfg, build)
        del build["interface_sha256"]
        review.main_source_identity(self.module, cfg, build)

    def test_standard_library_unit_name_matches_config(self):
        cfg = {"source": "model.cpp", "ltcg": {"registered_roots": True,
                                               "standard_library_unit": "standard.cpp"}}
        build = deepcopy(self.report["build"])
        for name in ("alternate.cpp", None):
            build["standard_library_unit"] = {"name": name, "sha256": sha256(b"").hexdigest()}
            with self.assertRaisesRegex(ValueError, "标准库"):
                review.main_source_identity(self.module, cfg, build)
        build["standard_library_unit"]["name"] = "standard.cpp"
        review.main_source_identity(self.module, cfg, build)

    def pending_pair(self, *, matching=False):
        self.report["selection"] = "default"
        self.save()
        self.pending_dirs = [self.root / name for name in ("three", "four")]
        for path in self.pending_dirs:
            path.mkdir()
            (path / "model.obj").write_bytes(b"obj")
        self.pending_report = deepcopy(self.report)
        self.pending_report.update(selection="include-pending", excluded_pending=[], passed=matching)
        row = dict(self.pending_report["results"][0], name="unverified", rva="0x20", size=2,
                   built_size=2, identical=matching, first_difference=None if matching else 1,
                   differing_bytes=0 if matching else 1)
        if not matching:
            row["candidate_sha256"] = sha256(b"different").hexdigest()
        else:
            self.pending_report.update(plugin_functions=2, plugin_bytes=3)
        self.pending_report["results"].append(row)
        self.save_pending()

    def save_pending(self):
        for path in self.pending_dirs:
            (path / "report.json").write_text(json.dumps(self.pending_report))

    def prepare_pending(self):
        return review.prepare_pending(*self.dirs, *self.pending_dirs, self.root)

    def test_failed_pending_is_diagnostic_not_pass(self):
        self.pending_pair()
        result = self.prepare_pending()
        self.assertFalse(result[1])
        self.assertIn("pending-failed", [row[2] for row in result[2]])
        self.assertIn("未通过", review.pending_card(*result))
        self.assertIn("非源码批准", review.pending_card(*result))
        self.assertNotIn("pending-failed", review.card(*self.prepare()))
        with self.assertRaises(ValueError):
            review.prepare(*self.pending_dirs, self.root)

    def test_matching_pending_remains_nonapproval(self):
        self.pending_pair(matching=True)
        result = self.prepare_pending()
        self.assertTrue(result[1])
        self.assertIn("pending-matched", [row[2] for row in result[2]])
        self.assertIn("仍待独立复审", review.pending_card(*result))

    def test_explicit_selection_also_binds_strict_default_inventory(self):
        self.report["selection"] = "include-pending"
        self.save()
        with self.assertRaisesRegex(ValueError, "范围标记"):
            self.prepare()
        self.report["selection"] = "crt-only"
        self.save()
        with self.assertRaisesRegex(ValueError, "范围标记"):
            self.prepare()
        self.report["selection"] = "default"
        self.save()
        self.prepare()

    def test_pending_pair_needs_selection_and_full_inventory(self):
        self.pending_pair()
        self.pending_report["selection"] = "default"
        self.save_pending()
        with self.assertRaisesRegex(ValueError, "显式"):
            self.prepare_pending()
        self.pending_report["selection"] = "include-pending"
        self.pending_report["results"].pop()
        self.pending_report["passed"] = True
        self.save_pending()
        with self.assertRaisesRegex(ValueError, "完整登记"):
            self.prepare_pending()

    def test_pending_pair_rejects_status_and_counter_contradictions(self):
        self.pending_pair()
        for field, value in (("passed", True), ("plugin_functions", 2)):
            original = self.pending_report[field]
            self.pending_report[field] = value
            self.save_pending()
            with self.assertRaises(ValueError):
                self.prepare_pending()
            self.pending_report[field] = original

    def test_pending_failed_length_and_hash_shape(self):
        self.pending_pair()
        row = self.pending_report["results"][1]
        for field, value in (("differing_bytes", 0), ("first_difference", 2),
                             ("candidate_sha256", row["reference_sha256"]), ("built_size", -1),
                             ("first_difference", True)):
            original = row[field]
            row[field] = value
            self.save_pending()
            with self.assertRaisesRegex(ValueError, "诊断"):
                self.prepare_pending()
            row[field] = original
        row.update(built_size=3, first_difference=2, differing_bytes=1)
        self.save_pending()
        self.prepare_pending()

    def test_pending_relocations_use_candidate_length(self):
        self.pending_pair()
        row = self.pending_report["results"][1]
        row.update(built_size=6, first_difference=2, differing_bytes=4,
                   relocations=[dict(offset=2, symbol="x", type="REL32")])
        self.save_pending()
        self.prepare_pending()
        row["relocations"][0]["offset"] = 3
        self.save_pending()
        with self.assertRaisesRegex(ValueError, "偏移"):
            self.prepare_pending()

    def test_pending_handler_failure_is_not_matched_bytes_only_pass(self):
        self.pending_pair(matching=True)
        row = self.pending_report["results"][1]
        row["unverified_handlers"] = ["__ehhandler$x"]
        self.pending_report.update(plugin_functions=1, plugin_bytes=1, passed=False)
        self.save_pending()
        result = self.prepare_pending()
        self.assertIn("pending-failed", [r[2] for r in result[2]])
        self.assertFalse(result[1])

    def test_pending_baseline_regression_remains_visible(self):
        self.pending_pair(matching=True)
        row = self.pending_report["results"][0]
        row.update(identical=False, first_difference=0, differing_bytes=1,
                   candidate_sha256=sha256(b"changed").hexdigest())
        self.pending_report.update(plugin_functions=1, plugin_bytes=2, passed=False)
        self.save_pending()
        self.assertIn("accepted-regression", [r[2] for r in self.prepare_pending()[2]])

    def test_pending_pair_requires_same_build_and_distinct_artifacts(self):
        self.pending_pair()
        self.pending_report["build"]["source_sha256"] = "0" * 64
        self.save_pending()
        with self.assertRaisesRegex(ValueError, "来源"):
            self.prepare_pending()
        self.pending_report["build"] = deepcopy(self.report["build"])
        self.save_pending()
        path = self.pending_dirs[0] / "model.obj"
        path.unlink()
        path.hardlink_to(self.dirs[0] / "model.obj")
        with self.assertRaisesRegex(ValueError, "重复使用"):
            self.prepare_pending()

    def test_pending_rejects_split_diagnostics(self):
        self.pending_pair()
        self.pending_report["results"][1]["first_difference"] = 0
        (self.pending_dirs[1] / "report.json").write_text(json.dumps(self.pending_report))
        with self.assertRaisesRegex(ValueError, "不一致"):
            self.prepare_pending()

    def test_pending_eh_valid_failure_and_missing_record(self):
        data = (self.module / "symbols.csv").read_bytes()
        digest = sha256(b"x").hexdigest()
        cfg = {"pending_exception_sections": [dict(owner="unverified", code=0x100, data=0x200,
                                                   code_size=4, data_size=4)]}
        base = dict(owner="unverified", symbol="sym", size=4, handler_offset=0, relocations=[],
                    candidate_sha256=digest, reference_sha256=digest, difference_offsets=[], identical=True)
        code = dict(base, region="code", rva="0x100", identical=False, difference_offsets=[0],
                    candidate_sha256=sha256(b"y").hexdigest())
        record = dict(exception_sections=dict(passed=False, code_bytes=0, data_bytes=4,
                                             results=[code, dict(base, region="data", rva="0x200")]))
        self.assertEqual(review.diagnostic_exceptions(record, cfg, data), (("model", "unverified", "code"),))
        record["exception_sections"]["results"].pop()
        with self.assertRaisesRegex(ValueError, "遗漏"):
            review.diagnostic_exceptions(record, cfg, data)

    def test_pending_mapped_failure_not_counted_but_not_hidden(self):
        self.pending_pair(matching=True)
        row = dict(self.pending_report["results"][1], name="alias", identical=False,
                   differing_bytes=1, first_difference=0, candidate_sha256=sha256(b"z").hexdigest())
        self.pending_report["mapped_bodies"] = [row]
        current = review.diagnostic_rows(self.pending_report)
        self.assertFalse(next(iter(current[1].values()))[1])
        self.assertEqual(self.pending_report["plugin_functions"], 2)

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

    def test_matching_invalid_digest_values(self):
        row = self.report["results"][0]
        original = row["candidate_sha256"]
        for value in (None, "", "a", [], {}, "G" * 64, "a" * 63, "a" * 65):
            with self.subTest(value=value):
                row["candidate_sha256"] = row["reference_sha256"] = value
                self.save()
                with self.assertRaisesRegex(ValueError, "未完整匹配"):
                    self.prepare()
        row["candidate_sha256"] = row["reference_sha256"] = original
        self.save()
        self.prepare()

    def test_one_invalid_digest(self):
        row = self.report["results"][0]
        row["reference_sha256"] = None
        self.save()
        with self.assertRaisesRegex(ValueError, "未完整匹配"):
            self.prepare()

    def make_exceptions(self):
        digest = sha256(b"synthetic-exception").hexdigest()
        common = dict(owner="owner", symbol="handler", region="code", rva="0x100",
                      size=4, handler_offset=0, identical=True, difference_offsets=[],
                      relocations=[], candidate_sha256=digest, reference_sha256=digest)
        shared = dict(common, owner="shared", shared_with="owner")
        data = dict(common, symbol="frame", region="data", rva="0x200", size=8)
        return dict(passed=True, results=[common, shared, data], code_bytes=4, data_bytes=8)

    def test_exception_internal_fields_and_shared_totals(self):
        ex = self.make_exceptions()
        review.validate_exception_report(ex)
        ex["code_bytes"] = 8
        with self.assertRaisesRegex(ValueError, "异常节计数不一致"):
            review.validate_exception_report(ex)

    def configure_shared_exceptions(self, *, data_only=False):
        config_path = self.module / "module.toml"
        config = config_path.read_text() + (
            '\n[[exception_sections]]\nowner="root-symbol"\n'
            '\n[[exception_sections]]\nowner="other-symbol"\n')
        config += ('shared_data_with' if data_only else 'shared_with') + '="root-symbol"\n'
        config_path.write_text(config)
        self.report["config_sha256"] = sha256(config.encode()).hexdigest()
        registry_path = self.module / "symbols.csv"
        self.set_registry(registry_path.read_bytes().replace(b",f,f\n", b",f,root-symbol\n") +
                          b"0x30,1,plugin,shared-owner,other-symbol\n")
        self.report["results"].append(dict(self.report["results"][0], rva="0x30", name="shared-owner"))
        self.report.update(plugin_functions=2, plugin_bytes=2)
        ex = self.make_exceptions()
        code, shared, data = ex["results"]
        code["owner"] = data["owner"] = "f"
        shared.update(owner="shared-owner", shared_with="root-symbol")
        if data_only:
            shared.pop("shared_with")
            shared["rva"] = "0x300"
            ex["code_bytes"] += shared["size"]
        ex["results"].append(dict(data, owner="shared-owner", shared_with="root-symbol"))
        self.report["exception_sections"] = ex
        self.save()
        return ex

    def test_configured_shared_code_and_data_targets_use_registry_names(self):
        self.configure_shared_exceptions()
        a, sources, cfg = self.prepare()
        self.assertIn("4 项异常节记录", review.card(a, sources, cfg))

    def test_configured_data_only_sharing_preserves_own_code_count(self):
        self.configure_shared_exceptions(data_only=True)
        a, _, _ = self.prepare()
        self.assertEqual(a["exception_sections"]["code_bytes"], 8)

    def test_shared_ghost_or_missing_marker_is_rejected(self):
        baseline = deepcopy(self.configure_shared_exceptions())
        for value in ("ghost", None):
            with self.subTest(value=value):
                ex = self.report["exception_sections"] = deepcopy(baseline)
                if value is None:
                    del ex["results"][1]["shared_with"]
                    ex["code_bytes"] += ex["results"][1]["size"]
                else:
                    ex["results"][1]["shared_with"] = value
                self.save()
                with self.assertRaisesRegex(ValueError, "共享异常节清单与配置不一致"):
                    self.prepare()

    def test_shared_canonical_absence_and_range_or_hash_difference(self):
        baseline = deepcopy(self.configure_shared_exceptions())
        for field, value in ((None, None), ("rva", "0x101"), ("size", 3),
                             ("digest", sha256(b"other").hexdigest())):
            with self.subTest(field=field):
                ex = self.report["exception_sections"] = deepcopy(baseline)
                if field is None:
                    ex["code_bytes"] -= ex["results"][0]["size"]
                    del ex["results"][0]
                elif field == "digest":
                    ex["results"][1]["candidate_sha256"] = value
                    ex["results"][1]["reference_sha256"] = value
                else:
                    ex["results"][1][field] = value
                self.save()
                with self.assertRaisesRegex(ValueError, "共享异常节与独立目标范围或摘要不一致"):
                    self.prepare()

    def test_unconfigured_shared_rows_cannot_reduce_totals(self):
        self.report["exception_sections"] = self.make_exceptions()
        self.save()
        with self.assertRaisesRegex(ValueError, "共享异常节清单与配置不一致"):
            self.prepare()

    def test_relocation_record_shapes_and_offsets(self):
        ordinary = dict(self.report["results"][0], size=8, built_size=8)
        valid = [{"offset": 0, "symbol": "f", "type": "REL32"},
                 {"offset": 4, "symbol": ["object", 0], "type": "DIR32"}]
        review.validate_relocations(dict(ordinary, relocations=valid))
        for refs in (None, [{}], [dict(valid[0], offset=-1)], [dict(valid[0], offset=5)],
                     [dict(valid[0], type="invalid")], [dict(valid[0], symbol=[])],
                     [valid[0], valid[0]]):
            with self.subTest(refs=refs), self.assertRaisesRegex(ValueError, "重定位"):
                review.validate_relocations(dict(ordinary, relocations=refs))
        row = self.make_exceptions()["results"][0]
        review.validate_relocations(dict(row, relocations=[[0, "x", 6]]), exception=True)
        for refs in ([[0, "x"]], [[0, "x", 99]], [[1, "x", 6]], [[0, [], 6]],
                     [[0, "x", 6], [0, "y", 20]]):
            with self.subTest(refs=refs), self.assertRaisesRegex(ValueError, "重定位"):
                review.validate_relocations(dict(row, relocations=refs), exception=True)

    def test_duplicate_exception_owner_region(self):
        ex = self.report["exception_sections"] = self.make_exceptions()
        ex["results"].append(dict(ex["results"][0]))
        ex["code_bytes"] += 4
        self.save()
        with self.assertRaisesRegex(ValueError, "重复异常节结果"):
            self.prepare()

    def test_exception_bad_rows(self):
        for changed, msg in [
            (None, "异常节结果记录无效"),
            ([], "异常节结果记录无效"),
            ({"owner": "owner"}, "异常节结果字段无效"),
        ]:
            with self.subTest(changed=changed):
                ex = self.report["exception_sections"] = self.make_exceptions()
                ex["results"][0] = changed
                self.save()
                with self.assertRaisesRegex(ValueError, msg):
                    self.prepare()
        ex = self.report["exception_sections"] = self.make_exceptions()
        ex["results"] = {}
        self.save()
        with self.assertRaisesRegex(ValueError, "异常节结果清单无效"):
            self.prepare()

    def test_exception_bad_digest_and_report_contradiction(self):
        for key, value in (("candidate_sha256", None), ("reference_sha256", "G" * 64),
                           ("identical", False), ("difference_offsets", [1])):
            with self.subTest(key=key):
                ex = self.report["exception_sections"] = self.make_exceptions()
                ex["results"][0][key] = value
                self.save()
                with self.assertRaisesRegex(ValueError, "异常节记录未完整匹配"):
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

    def test_omitted_registered_result_after_counter_adjustment(self):
        path = self.module / "symbols.csv"
        self.set_registry(path.read_bytes() + b"0x30,2,plugin,another,another\n")
        with self.assertRaisesRegex(ValueError, "结果清单与登记不一致"):
            self.prepare()

    def test_duplicate_ordinary_result_even_when_totals_agree(self):
        self.report["results"].append(dict(self.report["results"][0]))
        self.report["plugin_functions"] = 2
        self.report["plugin_bytes"] = 2
        self.save()
        with self.assertRaisesRegex(ValueError, "重复结果"):
            self.prepare()

    def test_wrong_counter(self):
        for key in review.COUNTERS:
            with self.subTest(key=key):
                self.report[key] += 1
                self.save()
                with self.assertRaisesRegex(ValueError, "结果计数不一致"):
                    self.prepare()
                self.report[key] -= 1

    def test_bool_is_not_counter(self):
        self.report["plugin_functions"] = True
        self.save()
        with self.assertRaisesRegex(ValueError, "结果计数不一致"):
            self.prepare()

    def test_contradictory_first_difference(self):
        self.report["results"][0]["first_difference"] = {"offset": 0}
        self.save()
        with self.assertRaisesRegex(ValueError, "未完整匹配"):
            self.prepare()

    def test_mixed_plugin_crt_literal_vtable_counters(self):
        path = self.module / "symbols.csv"
        self.set_registry(path.read_bytes() +
                          b"0x30,2,crt,f,other\n0x40,3,literal,value,value\n0x50,4,vtable,table,table\n")
        row = self.report["results"][0]
        for address, size, kind, name in (("0x30", 2, "crt", "f"),
                                          ("0x40", 3, "literal", "value"),
                                          ("0x50", 4, "vtable", "table")):
            self.report["results"].append(dict(row, rva=address, size=size, built_size=size,
                                                kind=kind, name=name))
        self.report.update(scope="crt-and-plugin", crt_functions=1, crt_bytes=2, literal_bytes=3, vtable_bytes=4)
        self.save()
        self.prepare()
        self.report["scope"] = "plugin-only"
        self.save()
        with self.assertRaisesRegex(ValueError, "构建范围与登记不一致"):
            self.prepare()

    def test_result_address_not_in_registry(self):
        self.report["results"][0]["rva"] = "0x11"
        self.save()
        with self.assertRaisesRegex(ValueError, "结果清单与登记不一致"):
            self.prepare()

    def test_excluded_pending_cannot_be_invented(self):
        self.report["excluded_pending"] = ["unverified", "invented"]
        self.save()
        with self.assertRaisesRegex(ValueError, "待定项排除清单不一致"):
            self.prepare()

    def set_registry(self, data):
        (self.module / "symbols.csv").write_bytes(data)
        self.report["symbols_sha256"] = sha256(data).hexdigest()
        self.save()

    def test_include_pending_requires_its_result(self):
        self.report["excluded_pending"] = []
        self.save()
        with self.assertRaisesRegex(ValueError, "结果清单与登记不一致"):
            self.prepare()
        self.report["results"].append(dict(self.report["results"][0], rva="0x20",
                                            name="unverified", size=2, built_size=2))
        self.report.update(plugin_functions=2, plugin_bytes=3)
        self.save()
        self.prepare()

    def test_external_and_zero_vtable_do_not_contribute(self):
        path = self.module / "symbols.csv"
        self.set_registry(path.read_bytes() + b"0x30,0,external,callee,callee\n0x40,0,vtable,table,table\n")
        self.prepare()

    def test_unknown_inventory_schema_fails_closed(self):
        path = self.module / "symbols.csv"
        self.set_registry(path.read_bytes().replace(b"rva", b"address", 1))
        with self.assertRaisesRegex(ValueError, "登记字段未知"):
            self.prepare()

    def test_mapped_results_checked_and_not_counted(self):
        registry = (self.module / "symbols.csv").read_bytes()
        cfg = dict(pending=["unverified"], ltcg={"map_aliases": {"alias": "f"}})
        alias = dict(self.report["results"][0], name="alias")
        self.report["mapped_bodies"] = [alias]
        self.assertEqual(review.result_inventory(self.report),
                         review.expected_inventory(self.report, self.module, cfg, registry))
        alias["identical"] = False
        with self.assertRaisesRegex(ValueError, "未完整匹配"):
            review.result_inventory(self.report)
        alias["identical"] = True
        self.report["mapped_bodies"] = []
        self.assertNotEqual(review.result_inventory(self.report),
                            review.expected_inventory(self.report, self.module, cfg, registry))

    def test_clang_units_results_keep_identity(self):
        registry = (self.module / "symbols.csv").read_bytes()
        cfg = dict(pending=["unverified"], clang_units={"other": {"functions": ["f"]}})
        result = self.report["results"][0]
        result["unit"] = "other"
        self.assertEqual(review.result_inventory(self.report),
                         review.expected_inventory(self.report, self.module, cfg, registry))
        result.pop("unit")
        self.assertNotEqual(review.result_inventory(self.report),
                            review.expected_inventory(self.report, self.module, cfg, registry))

    def test_debug_runtime_registry_is_bound(self):
        registry = (self.module / "symbols.csv").read_bytes()
        cfg = dict(pending=["unverified"], debug_units=["allocate"])
        data = b"rva,size,kind,name,symbol\n0x30,1,crt,other,other\n"
        (self.module / "allocate.csv").write_bytes(data)
        runtime = {}
        for idx, group in enumerate(("exception", "bad_alloc", "deleting")):
            address = hex(0x40 + idx * 16)
            groupdata = f"rva,size,kind,name,symbol\n{address},1,crt,{group},{group}\n".encode()
            (self.module / (group + ".csv")).write_bytes(groupdata)
            runtime[group] = dict(passed=True, symbols_sha256=sha256(groupdata).hexdigest())
            self.report["results"].append(dict(self.report["results"][0], name=group, rva=address,
                                                kind="crt", unit="allocate"))
        self.report["results"].append(dict(self.report["results"][0], name="other", rva="0x30",
                                            kind="crt", unit="allocate"))
        self.report.update(crt_functions=4, crt_bytes=4, debug_units={
            "allocate": dict(symbols_sha256=sha256(data).hexdigest(), runtime=runtime)})
        self.assertEqual(review.result_inventory(self.report),
                         review.expected_inventory(self.report, self.module, cfg, registry))
        (self.module / "bad_alloc.csv").write_bytes(b"changed")
        with self.assertRaisesRegex(ValueError, "摘要不符"):
            review.expected_inventory(self.report, self.module, cfg, registry)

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
