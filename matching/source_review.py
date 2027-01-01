"""Prepare a human review from two functions.py build directories. Never approves source."""
import argparse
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


def read_build(directory):
    report = json.loads((directory / "report.json").read_bytes())
    require(report["kind"] == "mapped-function-comparison" and report["passed"] is True
            and report["scope"] in ("plugin-only", "crt-and-plugin"), "需要通过的插件函数构建")
    require(report["results"] and report["plugin_functions"] > 0, "没有插件结果")
    for row in report["results"]:
        require(row["identical"] is True and row["size"] == row["built_size"]
                and row["candidate_sha256"] == row["reference_sha256"]
                and row["differing_bytes"] == 0 and not row.get("unverified_handlers"),
                f"未完整匹配 {row['name']}")
    if "exception_sections" in report:
        require(report["exception_sections"]["passed"] is True, "异常节未通过")
    for unit in [report, *report.get("clang_units", {}).values(), *report.get("debug_units", {}).values()]:
        build = unit["build"]
        require(unit["passed"] is True and build.get("steps") and "prebuilt" not in build,
                "需要实际构建记录，不能用预编译对象复查代替")
        for step in build["steps"]:
            # Only the temporary source directory in the deterministic MSVC path map varies.
            step["command"] = [r"/pathmap:<temp>=C:\model"
                               if re.fullmatch(r"/pathmap:Z:\\[^=]+=C:\\model", arg) else arg
                               for arg in step["command"]]
    return report


def prepare(first, second, root=ROOT):
    require(not first.samefile(second), "需两个构建目录")
    a = read_build(first)
    b = read_build(second)
    require(a == b, "两份构建记录不一致，请先核对输入、编译参数、对象和比较结果")
    module = local(root, a["module"])
    cfg = tomllib.loads(checked(module / "module.toml", a["config_sha256"]).decode())
    checked(module / "symbols.csv", a["symbols_sha256"])
    require(cfg["sha256"] == a["snapshot_sha256"] and cfg["snapshot"] == a["snapshot"],
            "映像登记不一致")
    opts = cfg.get("ltcg", {})
    build = a["build"]
    require(set(build["sources"]) == {cfg["source"], *opts.get("sources", [])}, "翻译单元清单不完整")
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

    for name, digest in build["sources"].items():
        add(local(module, name), digest)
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


def card(report, sources, cfg):
    stamp = sha256(json.dumps(report, sort_keys=True).encode()).hexdigest()
    flags = cfg["flags"] + cfg.get("ltcg", {}).get("flags", [])
    eh = report.get("exception_sections", {}).get("results", [])
    lines = [f"# {report['module']} 源码待审", "", f"复审记录标识 `{stamp}`",
             f"两份报告一致，覆盖 {report['plugin_functions']} 个插件函数，{len(eh)} 项异常节记录。",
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
