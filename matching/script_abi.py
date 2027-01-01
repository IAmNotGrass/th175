"""Plan and check the documented x86 Squirrel service views without linking or running them."""
import argparse
from collections import Counter
from pathlib import Path
import re
import subprocess
import sys
import tomllib

ROOT = Path(__file__).resolve().parent
CONTRACT = ROOT / "script_abi.toml"
TRIVIA = re.compile(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'', re.S)
CSV_HEADER = "fileparser_sq/csv_api.hpp"
CSV_UNITS = ("register.cpp", "rowreg.cpp", "readcell.cpp")


def require(condition, message):
    if not condition:
        raise ValueError(message)


def offset(slot):
    return 4 * (1 + slot["index"])


def signature(vm, slot):
    return f'int (__cdecl *)({vm}, int, {slot["last_arg"]})'


def code_files(root):
    for file in sorted(root.rglob("*")):
        if file.suffix in {".cpp", ".hpp", ".h", ".cc", ".inl", ".cxx", ".hxx"} and file.is_file():
            code = TRIVIA.sub(lambda m: " " + "\n" * m[0].count("\n"), file.read_text(encoding="utf-8"))
            yield file.relative_to(root).as_posix(), code


def inventory(root, contract):
    """Catch additions as well as removals. Actual types are checked by Clang below."""
    slots = contract["slots"]
    require(set(slots) >= {"getFloat", "getString", "newSlot"}, "缺少已复核的服务槽")
    require(len({s["index"] for s in slots.values()}) == len(slots), "服务槽为空或重复")
    fields = "|".join(map(re.escape, slots))
    pointer = re.compile(r"\*\s*(" + fields + r")\s*\)\s*\(")
    alias = re.compile(r"(?m)^[ \t]*[\w:]+[ \t]+(" + fields + r")\s*[;={]")
    # Count declarations/definitions only. Adding a call is not an ABI change.
    declaration = re.compile(r"\b(?!return\b)\w+\s+(?:__\w+\s+)?registerRows\s*\(")
    expected = Counter()
    for path, view in contract["views"].items():
        require(view["fields"] and set(view["fields"]) <= slots.keys(), f"{path} 未知或缺失字段")
        expected.update((path, field) for field in view["fields"])
    actual = Counter()
    rows = Counter()
    for path, code in code_files(root):
        actual.update((path, name) for name in pointer.findall(code))
        actual.update((path, name) for name in alias.findall(code))
        if path.startswith("fileparser_sq/"):
            rows[path] += len(declaration.findall(code))
    require(expected == actual, f"服务声明与清单不一致，缺失 {expected-actual}，新增 {actual-expected}")
    require(rows == Counter({CSV_HEADER: 1, "fileparser_sq/rowreg.cpp": 1}), f"registerRows 声明或定义变化 {+rows}")
    provider = root / contract["provider"]["source"]
    code = TRIVIA.sub(" ", provider.read_text(encoding="utf-8"))
    for name, slot in slots.items():
        assignments = re.findall(rf'slots\s*\[\s*{slot["index"]}\s*\]\s*=\s*([^;]+);', code)
        target = "&" + slot["entry"]
        allowed = {target, f"reinterpret_cast<void(__cdecl*)()>({target})"}
        require(len(assignments) == 1 and re.sub(r"\s+", "", assignments[0]) in allowed,
                f"{name} 宿主槽与登记入口不一致")
    return sum(actual.values())


def probes(contract):
    """Generate separate, syntax-only units. Never change matching sources or flags."""
    slots = contract["slots"]
    provider = contract["provider"]
    owner = provider["owner"]
    checks = [f'static_assert(__builtin_offsetof({owner}, slots) == 4);']
    for name, slot in slots.items():
        expected = "void (__cdecl *)()" if slot.get("erased") else signature(provider["vm"], slot)
        checks.append(f'static_assert(__is_same(decltype(&AVS::ABI::{slot["entry"]}), {expected}), "{name}");')
        checks.append(f'static_assert(__builtin_offsetof({owner}, slots[{slot["index"]}]) == {offset(slot)});')
    yield provider["source"], checks
    for path, view in contract["views"].items():
        unit = Path(path).with_name(view["unit"]).as_posix() if "unit" in view else path
        checks = [f'using CheckedService = {view["type"]};']
        for name in view["fields"]:
            slot = slots[name]
            expected = signature(view.get("vm", "void *"), slot)
            checks.extend([
                f'static_assert(__is_same(decltype(CheckedService::{name}), {expected}), "{name} signature");',
                f'static_assert(__builtin_offsetof(CheckedService, {name}) == {offset(slot)}, "{name} offset");',
            ])
        yield unit, checks
    for unit in CSV_UNITS:
        yield "fileparser_sq/" + unit, [
            'static_assert(__is_same(decltype(&registerRows), int (__cdecl *)(VmState *)), "registerRows");'
        ]


def compile_probe(root, unit, checks, compiler):
    code = "\n".join([f'#include "{unit}"', 'static_assert(sizeof(void *) == 4);', *checks])
    command = [compiler, "--target=i686-pc-windows-msvc", "-std=c++17", "-x", "c++",
               "-fsyntax-only", "-Wno-invalid-offsetof", "-I", str(root.resolve()), "-"]
    result = subprocess.run(command, input=code, capture_output=True, text=True, timeout=30)
    require(result.returncode == 0, f"{unit}\n{result.stderr.strip()}")


def check(root, contract, compiler):
    total = inventory(root, contract)
    errors = []
    for unit, checks in probes(contract):
        try:
            compile_probe(root, unit, checks, compiler)
        except ValueError as exc:
            errors.append(str(exc))
    require(not errors, "\n".join(errors))
    return total


def plan(root, contract, field):
    provider = contract["provider"]
    names = [field] if field else list(contract["slots"])
    lines = ["# 脚本接口变更计划", "", f'提供方为 {provider["source"]} 的 {provider["owner"]}。']
    affected = {provider["source"].split("/")[0]}
    files = list(code_files(root))
    for name in names:
        slot = contract["slots"][name]
        lines += ["", f"## {name}  ·  {offset(slot):#x}",
                  f'宿主入口 `{slot["entry"]}`，消费方签名 `{signature("VM", slot)}`。',
                  slot["failure"]]
        if slot.get("erased"):
            lines.append("宿主声明未保留参数及返回类型，需沿实现另核对。")
        for path, view in contract["views"].items():
            if name in view["fields"]:
                affected.add(path.split("/")[0])
                lines.append(f'- `{path}`  `{view["type"]}`，VM 为 `{view.get("vm", "void *")}`')
        lines += ["", "同名调用线索，须确认接收对象及失败分支。", ""]
        call = re.compile(rf"(?:->|\.)\s*{re.escape(name)}\s*\(")
        for path, code in files:
            hits = [str(code.count("\n", 0, m.start()) + 1) for m in call.finditer(code)]
            if hits:
                lines.append(f'- `{path}` 第 {"、".join(hits)} 行')
    lines += ["", "## 共享声明变更时的复验范围", ""]
    for module in sorted(affected):
        checks = []
        if all((root / module / file).is_file() for file in ("module.toml", "symbols.csv")):
            checks.append("函数双编")
        if (root / module / "linked/link.toml").is_file():
            checks.append("独立链接与严格映像")
        lines.append(f'- {module}  ' + ("、".join(checks) or "人工核对构建入口"))
    lines += ["", "## 开工前填写", "", "- 负责人、独立复审人、可写文件及冻结的调用接口",
              "- 涉及的调用者、所有权、错误返回、写回与栈变化证据",
              "- 自然写法、唯一实验变量、保留验证样本及停止条件",
              "- 双编目录、原有差异和回归范围"]
    return "\n".join(lines)


def main():
    cfg = tomllib.loads(CONTRACT.read_text(encoding="utf-8"))
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="action", required=True)
    commands.add_parser("plan").add_argument("field", nargs="?", choices=sorted(cfg["slots"]))
    commands.add_parser("check").add_argument("--compiler", default="clang++")
    args = parser.parse_args()
    if args.action == "plan":
        inventory(ROOT, cfg)
        print(plan(ROOT, cfg, args.field))
    else:
        total = check(ROOT, cfg, args.compiler)
        print(f"已核对 {len(cfg['views'])} 处服务声明、{total} 个字段、宿主槽及 registerRows。仍需独立读码与真实复编。")


if __name__ == "__main__":
    try:
        main()
    except (OSError, subprocess.TimeoutExpired, ValueError, KeyError) as exc:
        sys.exit(f"接口检查失败，{exc}")

