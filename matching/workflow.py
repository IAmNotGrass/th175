"""Prepare a module brief or a review packet. Does not approve matches or execute any targets."""
import argparse
from pathlib import Path
import subprocess
import sys
import tomllib

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT))
import script_abi
import source_review


def load(path):
    return tomllib.loads(path.read_text(encoding="utf-8"))


def brief(module, contract, root=ROOT):
    folder = root / module
    cfg = load(folder / "module.toml")
    lines = [f"# {module} 开工单", "", f"历史映像摘要 `{cfg['sha256']}`",
             "", "## 先确定设计，再分配可写文件", "",
             "- 范围与排除项、实现者、独立读码人、整合人各是谁？",
             "- 类型由谁定义？哪些文件只读？列出提供方、调用方和共用的头文件。",
             "- 输入如何校验？失败时哪些输出不写？借用、释放、重入及异常退出各由谁负责？",
             "- 先写出自然的 C++。本次只改变哪一个因素？用哪些未参与调参的函数验证？",
             "- 当前仍有何差异？哪些条件会停止合入？", "", "## 构建范围", ""]
    if "source" in cfg:
        ltcg = cfg.get("ltcg", {})
        units = [cfg["source"], *ltcg.get("sources", [])]
        if "standard_library_unit" in ltcg:
            units.append(ltcg["standard_library_unit"])
        for group in ("clang_units", "debug_units"):
            units.extend(key + ".cpp" for key in cfg.get(group, {}))
        lines += ["- 已登记编译单元包括 " + "、".join(f"`{unit}`" for unit in units),
                  f"- 以 `{module}/module.toml` 和 `symbols.csv` 为准，另查辅助文件、头文件及编译器摘要。",
                  f"- 在两个新目录分别运行 `python3 -IB matching/functions.py --module {module} --out 新目录`。",
                  "- 另在两个新目录加入 `--include-pending`。逐项对照两次结果，保留原有差异，禁止缩小登记范围。",
                   f"- 使用 `python3 -IB matching/workflow.py pending {module} 默认一 默认二 待定一 待定二` 提取非批准诊断。"]
    else:
        lines.append("- 只有链接流程，没有登记函数双编入口。")
    if (folder / "linked/link.toml").is_file():
        tool = f"python3 -IB matching/link_avs.py --module {module}"
        lines += [f"- 独立链接两次，分别执行 `{tool} build --out 新目录`。",
                  f"- 对各自产物执行 `{tool} compare 新目录/{module}.avs`。代码节与严格映像分别记录。"]
    else:
        lines.append("- 尚无独立链接清单，不能报整映像通过。")
    if module == "fileparser_sq":
        lines.append("- registerRows 只在 csv_api.hpp 公开声明，由 rowreg.cpp 实现。")
    fields = {name for path, view in contract["views"].items() if path.startswith(module + "/")
              for name in view["fields"]}
    if module == contract["provider"]["source"].split("/")[0]:
        fields.update(contract["slots"])
    if fields:
        lines += ["", "## 脚本服务", ""]
        for name in sorted(fields):
            slot = contract["slots"][name]
            lines += [f"- `{name}` 偏移 `{script_abi.offset(slot):#x}`。{slot['failure']}",
                      f"  共享变更先查 `python3 -IB matching/script_abi.py plan {name}`。"]
    return "\n".join(lines)


def review(module, first, second, contract, compiler):
    a, sources, cfg = source_review.prepare(first, second)
    if a["module"] != module:
        raise ValueError("双编报告与申请复审的模块不同")
    total = script_abi.check(ROOT, contract, compiler)
    return "\n".join([source_review.card(a, sources, cfg), "",
                      f"本次跨模块声明检查覆盖 {total} 个脚本字段。独立链接及人工结论另验。",
                      f"双编目录为 `{first}`、`{second}`。", "",
                      "请附开工时的原始记录及变更说明，下面按当前清单重新列出范围。", "",
                      brief(module, contract)])


def main():
    modules = sorted(f.parent.name for f in ROOT.glob("*/module.toml"))
    parser = argparse.ArgumentParser(description=__doc__)
    actions = parser.add_subparsers(dest="action", required=True)
    actions.add_parser("plan").add_argument("module", choices=modules)
    accept = actions.add_parser("review")
    accept.add_argument("module", choices=[n for n in modules if (ROOT / n / "symbols.csv").is_file()])
    accept.add_argument("first", type=Path)
    accept.add_argument("second", type=Path)
    accept.add_argument("--compiler", default="clang++")
    pending = actions.add_parser("pending")
    pending.add_argument("module", choices=[n for n in modules if (ROOT / n / "symbols.csv").is_file()])
    for name in ("first", "second", "pending_first", "pending_second"):
        pending.add_argument(name, type=Path)
    args = parser.parse_args()
    if args.action == "pending":
        result = source_review.prepare_pending(args.first, args.second, args.pending_first, args.pending_second)
        if result[0] != args.module:
            raise ValueError("诊断报告与申请模块不同")
        print(source_review.pending_card(*result))
        return int(not result[1] or any(row[2] == "accepted-regression" for row in result[2]))
    contract = load(script_abi.CONTRACT)
    if args.action == "plan":
        script_abi.inventory(ROOT, contract)
        print(brief(args.module, contract))
    else:
        print(review(args.module, args.first, args.second, contract, args.compiler))


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, subprocess.TimeoutExpired, ValueError, KeyError, TypeError, AttributeError) as exc:
        sys.exit(f"无法生成工作记录，{exc}")

