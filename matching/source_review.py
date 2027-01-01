"""Prepare a human review from two functions.py build directories. Never approves source."""
import argparse
import csv
import io
from hashlib import sha256
import json
from pathlib import Path
import re
import sys
import tomllib

ROOT = Path(__file__).resolve().parent
TRIVIA = re.compile(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'', re.S)
CAST = re.compile(r'\breinterpret_cast\s*<[^<>;]+>\s*\(')
HINT = re.compile(r'\b(?:__builtin_expect|minsize|optnone)\b|#\s*pragma\s+optimize\b')

# A hit is a question for a reader, never an acceptance decision.
PROMPTS = (
    (HINT, "优化提示"),
    (re.compile(r"\b(?:__forceinline|noinline)\b|#\s*pragma\s+function\b"), "内联或库调用控制"),
    (re.compile(r"\b_ReadWriteBarrier\s*\("), "编译器屏障"),
    (re.compile(r"<\s*(?:const\s+)?volatile\b|\bvolatile\b[^;{}()\n]*\*\s*\w+\s*="), "强制内存访问"),
    (re.compile(r"\breinterpret_cast\s*<\s*void\s*\*\s*\*\s*>\s*\(\s*&"), "输出指针类型"),
    (re.compile(r"\breinterpret_cast\s*<\s*(?:(?:unsigned|signed)(?:\s+int)?|int|(?:std::)?u?intptr_t)\s*>"), "地址转整数"),
    (re.compile(r"\[\s*-\s*1\s*\]"), "负下标与分配头"),
)


def require(ok, message):
    if not ok:
        raise ValueError(message)


def checked(path, expected):
    data = path.read_bytes()
    require(sha256(data).hexdigest() == expected, f"摘要不符 {path}")
    return data


def local(directory, name):
    require(Path(name).name == name and name not in ("", ".", ".."), f"文件名无效 {name}")
    return directory / name


def findings(text):
    """Lexical prompts only. Sibling casts are not nested casts."""
    code = TRIVIA.sub(lambda m: re.sub(r"[^\n]", " ", m[0]), text)
    starts = {m.end() - 1: m.start() for m in CAST.finditer(code)}
    stack = []
    hits = set()
    for pos, char in enumerate(code):
        if char == "(":
            if pos in starts:
                for outer in reversed(stack):
                    if outer is not None:
                        hits.add((outer, "嵌套 reinterpret_cast"))
                        break
            stack.append(starts.get(pos))
        elif char == ")" and stack:
            stack.pop()
    for pattern, kind in PROMPTS:
        hits.update((m.start(), kind) for m in pattern.finditer(code))
    # Group repeated prompts on a single line while retaining source order.
    return list(dict.fromkeys((code.count("\n", 0, pos) + 1, kind) for pos, kind in sorted(hits)))


RESULT_KINDS = {"plugin", "crt", "literal", "vtable"}
REGISTRY_FIELDS = {"rva", "size", "kind", "name", "symbol"}
COUNTERS = ("plugin_functions", "plugin_bytes", "crt_functions", "crt_bytes",
            "literal_bytes", "vtable_bytes")


def valid_sha256(value):
    return isinstance(value, str) and re.fullmatch(r"[0-9a-fA-F]{64}", value) is not None


def validate_relocations(row, *, exception=False, candidate=False):
    """Check recorded relocation shapes, not actual symbol resolution or object bytes."""
    refs = row.get("relocations")
    extent = row["built_size"] if candidate else row["size"]
    require(isinstance(refs, list), "重定位结果清单无效")
    offsets = set()
    for ref in refs:
        if exception:
            require(isinstance(ref, list) and len(ref) == 3, "异常节重定位记录无效")
            offset, symbol, kind = ref
            require(type(kind) is int and kind in (6, 11, 20), "异常节重定位类型无效")
        else:
            require(isinstance(ref, dict) and set(ref) == {"offset", "symbol", "type"},
                    "重定位记录无效")
            offset, symbol, kind = ref["offset"], ref["symbol"], ref["type"]
            require(kind in ("DIR32", "SECREL", "REL32"), "重定位类型无效")
        require(isinstance(symbol, str) and bool(symbol) or
                isinstance(symbol, list) and len(symbol) == 2
                and isinstance(symbol[0], str) and bool(symbol[0]) and type(symbol[1]) is int,
                "重定位符号字段无效")
        require(type(offset) is int and 0 <= offset <= extent - 4
                and offset not in offsets, "重定位偏移无效或重复")
        offsets.add(offset)


def result_key(row):
    """The producer's result identity excludes the compiler's private symbol."""
    require(isinstance(row, dict), "结果记录无效")
    require(isinstance(row["name"], str) and bool(row["name"]), "结果名称无效")
    require(isinstance(row["rva"], str) and re.fullmatch(r"0x[0-9a-fA-F]+", row["rva"]),
            "结果地址无效")
    require(type(row["size"]) is int and row["size"] > 0 and row["kind"] in RESULT_KINDS,
            "结果类型或大小无效")
    unit = row.get("unit", "model")
    require(isinstance(unit, str) and bool(unit), "结果编译单元无效")
    return unit, int(row["rva"], 16), row["size"], row["kind"], row["name"]


def result_inventory(report):
    """Validate complete ordinary and mapped rows; only ordinary rows contribute totals."""
    rows = report["results"]
    mapped = report.get("mapped_bodies", [])
    require(isinstance(rows, list) and isinstance(mapped, list) and rows, "结果清单无效或为空")
    totals = dict.fromkeys(COUNTERS, 0)
    key_sets = []
    for group in (rows, mapped):
        keys = set()
        end = -1
        for row in sorted(group, key=lambda entry: result_key(entry)[1]):
            key = result_key(row)
            _, start, size, kind, _ = key
            require(key not in keys, "重复结果")
            keys.add(key)
            if group is rows:
                require(start >= end, "普通结果地址重复或重叠")
                end = start + size
                if kind in ("plugin", "crt"):
                    totals[kind + "_functions"] += 1
                totals[kind + "_bytes"] += size
            require(row["identical"] is True and type(row["built_size"]) is int
                    and size == row["built_size"] and valid_sha256(row.get("candidate_sha256"))
                    and valid_sha256(row.get("reference_sha256"))
                    and row["candidate_sha256"] == row["reference_sha256"]
                    and type(row["differing_bytes"]) is int and row["differing_bytes"] == 0
                    and "unverified_handlers" not in row and row.get("first_difference") is None,
                    f"未完整匹配 {row['name']}")
            validate_relocations(row)
        key_sets.append(keys)
    for field, value in totals.items():
        require(type(report.get(field)) is int and report[field] == value, f"结果计数不一致: {field}")
    require(totals["plugin_functions"] > 0, "没有插件结果")
    return tuple(key_sets)


def read_registry(data):
    """Read only the declared inventory schema, not an image or object."""
    reader = csv.DictReader(io.StringIO(data.decode()))
    require(reader.fieldnames is not None and len(reader.fieldnames) == len(REGISTRY_FIELDS)
            and set(reader.fieldnames) == REGISTRY_FIELDS, "登记字段未知")
    rows = {}
    end = -1
    for row in reader:
        symbol, kind, name = row["symbol"], row["kind"], row["name"]
        start, size = int(row["rva"], 0), int(row["size"])
        require(None not in row and symbol and symbol not in rows and isinstance(name, str)
                and (name or size == 0) and start >= max(end, 0) and size >= 0,
                "登记记录重复、重叠或无效")
        require((kind in ("plugin", "crt", "literal") and size > 0)
                or (kind == "vtable" and size % 4 == 0)
                or (kind == "external" and size == 0), "登记类型或大小无效")
        rows[symbol] = (start, size, kind, name)
        end = start + max(size, 1)
    require(any(row[2] in ("plugin", "crt") for row in rows.values()), "登记清单没有函数")
    return rows


def expected_inventory(report, module, config, registry_data):
    """Derive the complete scored inventory using the source producer's declared selection rules."""
    registered = read_registry(registry_data)
    opts = config.get("ltcg", {})
    pending = [*opts.get("pending", config.get("pending", [])), *config.get("pending_crt", [])]
    expected_excluded = [registered[symbol][3] for symbol in pending]
    excluded = report["excluded_pending"]
    require(isinstance(excluded, list) and excluded in ([], expected_excluded),
            "待定项排除清单不一致")
    if "selection" in report:
        require(report["selection"] in ("default", "include-pending")
                and excluded == (expected_excluded if report["selection"] == "default" else []),
                "比较范围标记与待定项排除清单不一致")
    disabled = set(pending if excluded else ())
    # The producer registers mapped aliases before applying its pending selection.
    mapped_aliases = opts.get("map_aliases", {})
    mapped = set()
    owner_names = {symbol: fields[3] for symbol, fields in registered.items()}
    for alias, target in mapped_aliases.items():
        require(alias and alias not in registered and target in registered and target not in mapped_aliases,
                "映射登记不一致")
        start, size, kind, _ = registered[target]
        require(kind in ("plugin", "crt", "external"), "映射登记类型未知")
        owner_names[alias] = alias
        if size:
            mapped.add(("model", start, size, kind, alias))

    clang_units = config.get("clang_units", {})
    debug_units = config.get("debug_units", [])
    require(not (clang_units and debug_units), "不支持混合编译单元清单")
    owners = {}
    for unit, unit_config in clang_units.items():
        for symbol in unit_config["functions"]:
            require(symbol in registered and symbol not in owners
                    and registered[symbol][2] == "plugin" and symbol not in disabled,
                    "Clang 编译单元登记不一致")
            owners[symbol] = unit

    ordinary = set()
    for symbol, fields in registered.items():
        if symbol not in disabled and fields[1]:
            ordinary.add((owners.get(symbol, "model"), *fields))
    expected_scope = "crt-and-plugin" if any(k[0] == "model" and k[2] and k[3] == "crt"
                                            for k in ordinary | mapped) else "plugin-only"
    require(report["scope"] == expected_scope, "构建范围与登记不一致")

    reports = report.get("debug_units", {})
    require(len(set(debug_units)) == len(debug_units) and set(reports) == set(debug_units),
            "调试编译单元登记不一致")
    for unit in debug_units:
        entry = reports[unit]
        data = checked(local(module, unit + ".csv"), entry["symbols_sha256"])
        for fields in read_registry(data).values():
            if fields[1]:
                require((unit, *fields) not in ordinary, "调试编译单元重复登记")
                ordinary.add((unit, *fields))
        runtime = entry.get("runtime", {})
        expected_groups = {"exception", "bad_alloc", "deleting"} if unit == "allocate" else set()
        require(set(runtime) == expected_groups, "调试运行库清单不一致")
        for group in expected_groups:
            record = runtime[group]
            require(record["passed"] is True, "调试运行库未通过")
            data = checked(local(module, group + ".csv"), record["symbols_sha256"])
            for fields in read_registry(data).values():
                if fields[1]:
                    require((unit, *fields) not in ordinary, "调试运行库重复登记")
                    ordinary.add((unit, *fields))
    validate_exception_sharing(report, config, owner_names)
    return ordinary, mapped


def validate_exception_report(report):
    """Check internal report integrity, not the producer's complete EH inventory."""
    require(isinstance(report, dict) and report.get("passed") is True, "异常节未通过")
    rows = report.get("results")
    require(isinstance(rows, list), "异常节结果清单无效")
    keys = set()
    totals = {"code": 0, "data": 0}
    for row in rows:
        require(isinstance(row, dict), "异常节结果记录无效")
        unit = row.get("unit", "model")
        strings = (unit, row.get("owner"), row.get("symbol"))
        require(all(isinstance(value, str) and value for value in strings)
                and row.get("region") in ("code", "data")
                and isinstance(row.get("rva"), str) and re.fullmatch(r"0x[0-9a-fA-F]+", row["rva"])
                and type(row.get("size")) is int and row["size"] > 0
                and type(row.get("handler_offset")) is int and isinstance(row.get("relocations"), list),
                "异常节结果字段无效")
        key = (unit, row["owner"], row["region"])
        require(key not in keys, "重复异常节结果")
        keys.add(key)
        require(row.get("identical") is True and row.get("difference_offsets") == []
                and valid_sha256(row.get("candidate_sha256")) and valid_sha256(row.get("reference_sha256"))
                and row["candidate_sha256"] == row["reference_sha256"], "异常节记录未完整匹配")
        validate_relocations(row, exception=True)
        if "shared_with" in row:
            require(isinstance(row["shared_with"], str) and bool(row["shared_with"]),
                    "共享异常节字段无效")
        else:
            totals[row["region"]] += row["size"]
    for region, count in totals.items():
        key = region + "_bytes"
        require(type(report.get(key)) is int and report[key] == count, f"异常节计数不一致: {key}")


def validate_exception_sharing(report, config, owner_names):
    """Bind shared rows to their declared, nonshared owners using the registry's names."""
    rows = report.get("exception_sections", {}).get("results", [])
    entries = list(config.get("exception_sections", []))
    if not report["excluded_pending"]:
        entries.extend(config.get("pending_exception_sections", []))
    if not (any("shared_with" in row for row in rows) or
            any("shared_with" in entry or "shared_data_with" in entry for entry in entries)):
        return

    # The MSVC producer's shared_with value names a registry symbol, not its displayed owner.
    # The Clang producer has no shared rows.
    require(config.get("driver", "msvc") == "msvc", "未知共享异常节编译规则")
    declared = {}
    for entry in entries:
        owner = entry["owner"]
        code, data = entry.get("shared_with"), entry.get("shared_data_with")
        require(owner in owner_names and owner not in declared, "共享异常节所有者登记无效")
        if code is not None:
            require(data is None and code in declared and declared[code]["code"] is None,
                    "共享异常节代码目标不是独立登记")
            data = declared[code]["data"] or code
        if data is not None:
            require(data in declared and declared[data]["data"] is None,
                    "共享异常节数据目标不是独立登记")
        declared[owner] = {"code": code, "data": data}

    expected = {}
    identities = set()
    for owner, sharing in declared.items():
        for region, target in sharing.items():
            key = ("model", owner_names[owner], region)
            require(key not in identities, "共享异常节所有者显示名称不唯一")
            identities.add(key)
            if target is not None:
                expected[key] = target

    by_key = {(row.get("unit", "model"), row["owner"], row["region"]): row for row in rows}
    actual = {key: row["shared_with"] for key, row in by_key.items() if "shared_with" in row}
    require(actual == expected, "共享异常节清单与配置不一致")
    for key, target in expected.items():
        row = by_key[key]
        canonical = by_key.get((key[0], owner_names[target], key[2]))
        require(canonical is not None and "shared_with" not in canonical and canonical is not row
                and int(canonical["rva"], 16) == int(row["rva"], 16)
                and canonical["size"] == row["size"]
                and canonical["candidate_sha256"] == row["candidate_sha256"]
                and canonical["reference_sha256"] == row["reference_sha256"],
                "共享异常节与独立目标范围或摘要不一致")


def normalize_steps(build):
    for step in build["steps"]:
        # Only the temporary source directory in the deterministic MSVC path map varies.
        step["command"] = [r"/pathmap:<temp>=C:\model"
                           if re.fullmatch(r"/pathmap:Z:\\[^=]+=C:\\model", arg) else arg
                           for arg in step["command"]]


def read_build(directory):
    report = json.loads((directory / "report.json").read_bytes())
    require(report["kind"] == "mapped-function-comparison" and report["passed"] is True
            and report["scope"] in ("plugin-only", "crt-and-plugin"), "需要通过的插件函数构建")
    result_inventory(report)
    if "exception_sections" in report:
        validate_exception_report(report["exception_sections"])
    for unit in [report, *report.get("clang_units", {}).values(), *report.get("debug_units", {}).values()]:
        build = unit["build"]
        require(unit["passed"] is True and build.get("steps") and "prebuilt" not in build,
                "需要实际构建记录，不能用预编译对象复查代替")
        normalize_steps(build)
    return report


def main_source_identity(module, cfg, build):
    """Bind per-file and combined producer identities to the declared staging order."""
    opts = cfg.get("ltcg", {})
    names = [cfg["source"], *opts.get("sources", [])]
    require(len(names) == len(set(names)) and set(build["sources"]) == set(names),
            "翻译单元清单不完整或重复")
    files = {name: checked(local(module, name), build["sources"][name]) for name in names}
    if cfg.get("driver", "msvc") == "clang-cl":
        require(len(names) == 1, "Clang 主单元不支持合并源文件")
        combined = files[names[0]]
    else:
        require(cfg.get("driver", "msvc") == "msvc", "未知主单元编译规则")
        combined = b"\n".join(files.values())
    require(sha256(combined).hexdigest() == build.get("source_sha256"),
            "主单元合并源文件摘要不符")
    # The legacy support path always stages interfaces.hpp; registered roots do not.
    require(bool(opts and not opts.get("registered_roots")) == ("interface_sha256" in build),
            "接口头文件构建记录不完整")
    if opts.get("standard_library_unit"):
        require(build.get("standard_library_unit", {}).get("name") == opts["standard_library_unit"],
                "标准库翻译单元名称不符")
    return files


def prepare(first, second, root=ROOT):
    require(not first.samefile(second), "需两个构建目录")
    a = read_build(first)
    b = read_build(second)
    require(a == b, "两份构建记录不一致，请先核对输入、编译参数、对象和比较结果")
    module = local(root, a["module"])
    cfg = tomllib.loads(checked(module / "module.toml", a["config_sha256"]).decode())
    registry_data = checked(module / "symbols.csv", a["symbols_sha256"])
    require(cfg["sha256"] == a["snapshot_sha256"] and cfg["snapshot"] == a["snapshot"],
            "映像登记不一致")
    require(result_inventory(a) == expected_inventory(a, module, cfg, registry_data),
            "结果清单与登记不一致")
    opts = cfg.get("ltcg", {})
    build = a["build"]
    main_sources = main_source_identity(module, cfg, build)
    require(set(build.get("headers", {})) == set(cfg.get("clang_headers", opts.get("headers", []))),
            "主单元头文件清单不完整")
    require(bool(cfg.get("shared_abi")) == ("abi_sha256" in build)
            and bool(opts) == ("support_sha256" in build)
            and bool(opts.get("standard_library_unit")) == ("standard_library_unit" in build),
            "构建依赖记录不完整")
    require(not cfg.get("exception_sections") or a.get("exception_sections", {}).get("results"),
            "缺少异常节结果")
    sources = {}
    objects = {"model.iobj" if opts else "model.obj": a["object_sha256"]}

    def add(path, digest):
        sources[path.relative_to(root)] = checked(path, digest).decode()

    for name, data in main_sources.items():
        sources[local(module, name).relative_to(root)] = data.decode()
    for key, filename in (("abi_sha256", root / "avs_abi.hpp"),
                          ("interface_sha256", module / "interfaces.hpp")):
        if key in build:
            add(filename, build[key])
    if "support_sha256" in build:
        if opts.get("registered_roots"):
            path = module / "support.cpp" if opts.get("module_support") else root / "avs_link_support.cpp"
        else:
            path = local(module, opts["support"])
        add(path, build["support_sha256"])
    if "standard_library_unit" in build:
        stl = build["standard_library_unit"]
        add(local(module, stl["name"]), stl["sha256"])
    for key in ("clang_units", "debug_units"):
        units = a.get(key, {})
        require(set(units) == set(cfg.get(key, ())), f"{key} 清单不完整")
        for name, unit in units.items():
            headers = (cfg[key][name].get("headers", []) if key == "clang_units"
                       else cfg.get("debug_headers", {}).get(name, []))
            require(set(headers) == set(unit["build"].get("headers", {})), f"{name} 头文件清单不完整")
            objects[name + ".obj"] = unit["object_sha256"]
            add(local(module, name + ".cpp"), unit["build"]["source_sha256"])
            if key == "debug_units":
                checked(local(module, name + ".csv"), unit["symbols_sha256"])
    for unit in [a, *a.get("clang_units", {}).values(), *a.get("debug_units", {}).values()]:
        record = unit["build"]
        require(record["compiler_sha256"] == cfg.get("compiler_sha256", build["compiler_sha256"]),
                "编译器记录不一致")
        for name, digest in record.get("headers", {}).items():
            add(local(module, name), digest)
    if "map_sha256" in build:
        objects["probe.map"] = build["map_sha256"]
    for name, digest in objects.items():
        x, y = local(first, name), local(second, name)
        require(not x.samefile(y), f"重复使用同一产物 {name}")
        checked(x, digest)
        checked(y, digest)
    return a, sources, cfg


def diagnostic_rows(report):
    """Validate complete ordinary/mapped report records without treating failures as passes."""
    totals = dict.fromkeys(COUNTERS, 0)
    groups = []
    for label in ("results", "mapped_bodies"):
        rows = report.get(label, [] if label == "mapped_bodies" else None)
        require(isinstance(rows, list) and (rows or label != "results"), "诊断结果清单无效")
        seen = {}
        end = -1
        for row in sorted(rows, key=lambda entry: result_key(entry)[1]):
            key = result_key(row)
            _, start, size, kind, _ = key
            require(key not in seen, "重复诊断结果")
            if label == "results":
                require(start >= end, "诊断普通结果地址重复或重叠")
                end = start + size
            built, identical = row.get("built_size"), row.get("identical")
            difference, first = row.get("differing_bytes"), row.get("first_difference")
            cand, ref = row.get("candidate_sha256"), row.get("reference_sha256")
            require(type(built) is int and built >= 0 and type(identical) is bool
                    and type(difference) is int and valid_sha256(cand) and valid_sha256(ref),
                    "诊断结果字段无效")
            if identical:
                require(built == size and difference == 0 and first is None and cand == ref,
                        "诊断相同记录矛盾")
            else:
                gap = abs(built - size)
                require(cand != ref and type(first) is int and 0 <= first <= min(built, size)
                        and first < max(built, size) and max(gap, 1) <= difference <= max(size, built)
                        and ((first == min(built, size) and gap > 0 and difference == gap)
                             or (first < min(built, size) and
                                 gap < difference <= gap + min(built, size) - first)),
                        "诊断不同记录矛盾")
            handlers = row.get("unverified_handlers")
            if "unverified_handlers" in row:
                require(kind in ("plugin", "crt") and isinstance(handlers, list) and bool(handlers)
                        and all(isinstance(h, str) and h.startswith("__ehhandler$") for h in handlers)
                        and handlers == sorted(set(handlers)), "诊断未核查处理器记录无效")
            verified = identical and "unverified_handlers" not in row
            validate_relocations(row, candidate=True)
            seen[key] = (row, verified)
            if label == "results" and verified:
                if kind in ("plugin", "crt"):
                    totals[kind + "_functions"] += 1
                totals[kind + "_bytes"] += size
        groups.append(seen)
    for field, value in totals.items():
        require(type(report.get(field)) is int and report[field] == value, f"诊断结果计数不一致: {field}")
    return tuple(groups)


def diagnostic_exceptions(report, config, registry_data):
    """Check inclusive declared EH rows/status; not actual byte or relocation resolution."""
    entries = [*config.get("exception_sections", []), *config.get("pending_exception_sections", [])]
    if not entries:
        require("exception_sections" not in report, "未声明的诊断异常节")
        return ()
    registry = read_registry(registry_data)
    names = {symbol: row[3] for symbol, row in registry.items()}
    names.update({alias: alias for alias in config.get("ltcg", {}).get("map_aliases", {})})
    units = {symbol: unit for unit, spec in config.get("clang_units", {}).items()
             for symbol in spec["functions"]}
    expected = {}
    for entry in entries:
        owner = entry["owner"]
        for region in ("code", "data"):
            key = (units.get(owner, "model"), names[owner], region)
            require(key not in expected, "重复诊断异常节登记")
            expected[key] = (entry[region], entry[region + "_size"])
    eh = report.get("exception_sections", {})
    require(type(eh.get("passed")) is bool and isinstance(eh.get("results"), list),
            "缺少诊断异常节记录")
    found = set()
    totals = {"code": 0, "data": 0}
    failed = []
    for row in eh["results"]:
        key = (row.get("unit", "model"), row["owner"], row["region"])
        require(key in expected and key not in found, "诊断异常节清单不一致")
        found.add(key)
        require(isinstance(row["rva"], str) and re.fullmatch(r"0x[0-9a-fA-F]+", row["rva"])
                and type(row["size"]) is int and row["size"] > 0
                and (int(row["rva"], 16), row["size"]) == expected[key]
                and isinstance(row["symbol"], str) and bool(row["symbol"])
                and type(row["handler_offset"]) is int and type(row["identical"]) is bool,
                "诊断异常节字段不符")
        offsets = row.get("difference_offsets")
        cand, ref = row.get("candidate_sha256"), row.get("reference_sha256")
        require(isinstance(offsets, list) and
                all(type(off) is int and 0 <= off < row["size"] for off in offsets)
                and offsets == sorted(set(offsets)) and valid_sha256(cand) and valid_sha256(ref)
                and row["identical"] == (not offsets) == (cand == ref), "诊断异常节结果矛盾")
        validate_relocations(row, exception=True)
        if row["identical"]:
            if "shared_with" not in row:
                totals[row["region"]] += row["size"]
        else:
            failed.append(key)
    require(found == set(expected), "遗漏诊断异常节")
    require(eh["passed"] == (not failed), "诊断异常节状态矛盾")
    for region, total in totals.items():
        require(type(eh.get(region + "_bytes")) is int and eh[region + "_bytes"] == total,
                "诊断异常节计数不一致")
    return tuple(sorted(failed))


def read_pending_build(directory):
    report = json.loads((directory / "report.json").read_bytes())
    require(report.get("kind") == "mapped-function-comparison"
            and report.get("selection") == "include-pending" and report.get("excluded_pending") == []
            and type(report.get("passed")) is bool
            and report.get("scope") in ("plugin-only", "crt-and-plugin"), "需要显式含待定项的构建记录")
    for unit in [report, *report.get("clang_units", {}).values(), *report.get("debug_units", {}).values()]:
        build = unit["build"]
        require(type(unit.get("passed")) is bool and build.get("steps") and "prebuilt" not in build,
                "诊断需要实际构建记录，不能用预编译对象")
        normalize_steps(build)
    return report


def diagnostic_artifacts(report, cfg):
    files = {"model.iobj" if cfg.get("ltcg") else "model.obj": report["object_sha256"]}
    for kind in ("clang_units", "debug_units"):
        for name, unit in report.get(kind, {}).items():
            files[name + ".obj"] = unit["object_sha256"]
    if "map_sha256" in report["build"]:
        files["probe.map"] = report["build"]["map_sha256"]
    return files


def prepare_pending(first, second, pending_first, pending_second, root=ROOT):
    """Four distinct reports; inclusive evidence is a separate, nonapproving diagnostic."""
    directories = (first, second, pending_first, pending_second)
    require(all(not x.samefile(y) for i, x in enumerate(directories) for y in directories[:i]),
            "诊断需要四个不同构建目录")
    baseline, _, cfg = prepare(first, second, root)
    module = local(root, baseline["module"])
    registry_data = checked(module / "symbols.csv", baseline["symbols_sha256"])
    # Legacy baseline scope is inferred only from a nonempty exact excluded list.
    require(baseline.get("selection") == "default" or
            ("selection" not in baseline and bool(baseline["excluded_pending"])),
            "需要默认范围的回归报告")
    declared_pending = [*cfg.get("ltcg", {}).get("pending", cfg.get("pending", [])),
                        *cfg.get("pending_crt", [])]
    registered = read_registry(registry_data)
    require(baseline["excluded_pending"] == [registered[sym][3] for sym in declared_pending], "默认报告待定项排除清单不符")
    a, b = read_pending_build(pending_first), read_pending_build(pending_second)
    require(a == b, "两份含待定项的诊断报告不一致")
    for field in ("module", "snapshot", "snapshot_sha256", "config_sha256", "symbols_sha256",
                  "object_sha256", "build"):
        require(a.get(field) == baseline.get(field), f"诊断来源与默认报告不一致: {field}")
    for kind in ("clang_units", "debug_units"):
        before, after = baseline.get(kind, {}), a.get(kind, {})
        require(set(before) == set(after), "诊断子单元清单不一致")
        for unit in before:
            require({k: v for k, v in before[unit].items() if k != "passed"} ==
                    {k: v for k, v in after[unit].items() if k != "passed"}, "诊断子单元来源不一致")
    rows = diagnostic_rows(a)
    require(tuple(set(group) for group in rows) == expected_inventory(a, module, cfg, registry_data),
            "诊断结果清单与完整登记不一致")
    eh_failures = diagnostic_exceptions(a, cfg, registry_data)
    any_row_failure = any(not verified for group in rows for _, verified in group.values())
    child_statuses = []
    for kind in ("clang_units", "debug_units"):
        for name, unit in a.get(kind, {}).items():
            verified = [state for group in rows for key, (_, state) in group.items() if key[0] == name]
            require(verified and unit["passed"] == all(verified), "诊断子单元状态矛盾")
            child_statuses.append(unit["passed"])
    child_failure = not all(child_statuses)
    def exception_keys(report):
        return {(row.get("unit", "model"), row["owner"], row["region"]): row
                for row in report.get("exception_sections", {}).get("results", [])}
    old_eh, current_eh = exception_keys(baseline), exception_keys(a)
    require(set(old_eh) <= set(current_eh), "诊断缺少原有异常节")
    for key, previous in old_eh.items():
        row = current_eh[key]
        require(row["reference_sha256"] == previous["reference_sha256"]
                and (not row["identical"] or row == previous), "诊断原有异常节证据矛盾")
    require(a["passed"] == (not (any_row_failure or eh_failures or child_failure)), "诊断总状态矛盾")
    files = diagnostic_artifacts(a, cfg)
    require(files == diagnostic_artifacts(baseline, cfg), "诊断产物清单不一致")
    for name, digest in files.items():
        paths = [local(directory, name) for directory in directories]
        require(all(not x.samefile(y) for i, x in enumerate(paths) for y in paths[:i]),
                f"诊断重复使用同一产物 {name}")
        for path in paths[2:]:
            checked(path, digest)
    outcomes = []
    for label, old_rows, current in zip(("ordinary", "mapped"),
                                       (baseline["results"], baseline.get("mapped_bodies", [])), rows):
        old = {result_key(row): row for row in old_rows}
        require(set(old) <= set(current), "诊断缺少原有回归结果")
        for key, (row, verified) in current.items():
            previous = old.get(key)
            if previous is not None:
                require(row["reference_sha256"] == previous["reference_sha256"], "诊断参考摘要不一致")
                status = "unchanged-pass" if verified and row == previous else "accepted-regression"
            else:
                status = "pending-matched" if verified else "pending-failed"
            outcomes.append((label, key, status))
    # An unexpected change in a previously accepted row is never converted into approval.
    return a["module"], a["passed"], tuple(outcomes), eh_failures


def pending_card(module, reported_passed, outcomes, eh_failures):
    lines = [f"# {module} 待定项诊断（非源码批准）",
             f"含待定项比较记录：{'通过' if reported_passed else '未通过'}。",
             "只核对报告登记与一致性，不重算字节、不独立验证重定位或构建过程。",
             "新增相同结果仍待独立复审，不替换默认回归记录。"]
    if any(status == "accepted-regression" for _, _, status in outcomes):
        lines.append("原有回归项有变化，不可视为通过。")
    for category, key, status in outcomes:
        unit, _, _, kind, name = key
        if status != "unchanged-pass":
            lines.append(f"- {category}/{unit}/{kind}: {name} — {status}")
    for unit, owner, region in eh_failures:
        lines.append(f"- 异常节 {unit}/{owner}/{region} — failed")
    return "\n".join(lines)


def card(report, sources, cfg):
    stamp = sha256(json.dumps(report, sort_keys=True).encode()).hexdigest()
    flags = cfg["flags"] + cfg.get("ltcg", {}).get("flags", [])
    eh = report.get("exception_sections", {}).get("results", [])
    lines = [f"# {report['module']} 源码待审", "", f"复审记录标识 `{stamp}`",
             f"两份报告一致，覆盖 {report['plugin_functions']} 个插件函数，{len(eh)} 项异常节记录。",
             "已核对普通结果及映射项的登记与计数；两个不同文件及相同摘要不能证明构建过程独立。",
             "异常节核对既有报告的字段、状态、计数与已登记共享关系，未独立确认完整应有范围或重算字节；仍需另验。",
             "重定位仅核对报告记录的格式和偏移范围，未重新解释符号或重算对象字节。",
             "未纳入本次比较的待定项为 " + ("、".join(report["excluded_pending"]) or "无"),
             "", "## 当前复编配置，原工具链身份待考证", "",
             f"- {cfg.get('driver', 'msvc')} `{report['build']['compiler_sha256']}`",
             "- 主单元 `" + " ".join(flags) + "`"]
    for name, unit in cfg.get("clang_units", {}).items():
        lines.append(f"- {name} 附加 `{' '.join(unit['flags'])}`")
    lines.extend(["", "## 文件和复审线索", ""])
    for path, text in sorted(sources.items()):
        hits = "，".join(f"L{line} {kind}" for line, kind in findings(text))
        lines.append(f"- `{path}` " + (hits or "仍需人工阅读"))
    lines.extend(["", "## 由独立复审人填写", "",
                  "- [ ] 用自己的话解释类型、布局、生命周期及仍未知的语义。",
                  "- [ ] 沿分配、初始化、借用、回调、释放核对实际类型和所有权，含别名及异常退出。",
                  "- [ ] 核对空值、边界、单位、符号、溢出和未初始化读取，逐项写出依赖的外部契约。",
                  "- [ ] 区分 ABI 需求、编译器代码生成和线程同步，核对共享类型的全部调用者。",
                  "- [ ] 记录最自然写法、完整复编结果和每处保留特殊写法的理由。",
                  "- [ ] 记录参数对照和未参与调参的验证样本，注明原编译器证据的局限。",
                  "- [ ] 查阅两次构建来源、重定位、异常节及未纳入项，另列独立链接和映像结论。",
                  "", "作者、复审人、证据位置和结论待填。生成此表不代表源码通过。"])
    return "\n".join(lines)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("first", type=Path)
    parser.add_argument("second", type=Path)
    args = parser.parse_args()
    try:
        print(card(*prepare(args.first, args.second)))
    except (OSError, ValueError, KeyError, TypeError, AttributeError) as exc:
        sys.exit(f"无法建立复审记录，{exc}")
