"""Build an independent x86 AVS candidate, or compare a finished PE."""

import argparse
import json
import os
import shutil
import stat
import subprocess
import sys
import tempfile
from pathlib import Path
from struct import unpack_from

import tomllib

sys.path.insert(0, str(Path(__file__).resolve().parent))
from exception_sections import register_shared_handlers
from functions import (CODE_KINDS, ROOT, WINE, WORK, digest, register_mapped_aliases, registry,
                       select_exception_sections, verify_alternate_map)
from linked_pe import compare, mapped
from pe_abi import abi
from project import inspect

DEFAULT_TOOLS = WORK / "random-link-tools"
# Pinned .data virtual size and half-open RTTI range, checked against reference
# descriptors and independent maps (partial trial maps are not authoritative).
MODULES = {
    "system": (0x1C74, 0x920, 0xD38),
    "plang": (0x15A0, 0x770, 0xAA8),
    "regex": (0x18C4, 0x810, 0xC08),
    "liquid": (0xE4BC4, 0x7A0, 0xA68),
    "random": (0x12C0, 0x770, 0x898),
    "keybuffer": (0x1768, 0x770, 0x830),
    "dynamictexture": (0x13E8, 0x780, 0x970),
    "dynamicshape": (0x15D0, 0x790, 0xAE8),
    "steam_api": (0x16DC, 0x798, 0x9A8),
    "gameobject": (0x2368, 0x760, 0x900),
    "input": (0x257C, 0xB40, 0xCE8),
    "tilemap": (0x16B8, 0x770, 0xB88),
}


def module_path(module):
    if module not in MODULES:
        raise ValueError(f"unsupported module: {module}")
    return ROOT / "matching" / module


def relative_input(name):
    """Manifest inputs must stay inside the selected source/tool root."""
    path = Path(name)
    if (
        not isinstance(name, str)
        or not name
        or path.is_absolute()
        or any(part in ("", ".", "..") for part in name.split("/"))
        or "\\" in name
        or ":" in name
    ):
        raise ValueError(f"invalid relative input: {name!r}")
    return path


def tree_manifest(root):
    """Sorted full tree, including directories; reject links and special files."""
    root = Path(root)
    if root.is_symlink() or not root.is_dir():
        raise ValueError(f"expected real directory: {root}")
    rows = []
    for path in sorted(root.rglob("*"), key=lambda p: p.relative_to(root).as_posix()):
        relative = path.relative_to(root).as_posix()
        mode = path.lstat().st_mode
        if stat.S_ISDIR(mode):
            rows.append(["directory", relative])
        elif stat.S_ISREG(mode):
            data = path.read_bytes()
            rows.append(["file", relative, len(data), digest(data)])
        else:
            raise ValueError(f"symlink or special file in input tree: {path}")
    return rows


def tree_digest(root):
    """SHA-256 of UTF-8 canonical JSON rows from tree_manifest (no newline)."""
    return digest(
        json.dumps(tree_manifest(root), ensure_ascii=True, separators=(",", ":")).encode("utf-8")
    )


def copy_input_trees(tools, destination, hashes):
    """Verify, copy real files, then verify again before invoking a compiler."""
    reports = {}
    names = sorted(hashes)
    if any(a != b and relative_input(a) in relative_input(b).parents for a in names for b in names):
        raise ValueError("overlapping input trees")
    for name in names:
        relative = relative_input(name)
        source = tools / relative
        expected = hashes[name]
        if tree_digest(source) != expected:
            raise ValueError(f"input tree SHA-256 mismatch for {name}")
        target = destination / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copytree(source, target, symlinks=False)
        if tree_digest(target) != expected:
            raise ValueError(f"copied tree SHA-256 mismatch for {name}")
        rows = tree_manifest(target)
        reports[name] = dict(
            sha256=expected,
            files=sum(row[0] == "file" for row in rows),
            bytes=sum(row[2] for row in rows if row[0] == "file"),
        )
    return reports


def link_commands(commands, passes):
    """Repeat the linker in the same clean directory, reusing only our own outputs."""
    if type(passes) is not int or passes not in (1, 2):
        raise ValueError("expected one or two link passes")
    return commands + [commands[-1]] * (passes - 1)


def verify_inputs(tools, hashes):
    for name, expected in hashes.items():
        if digest((tools / relative_input(name)).read_bytes()) != expected:
            raise ValueError(f"toolchain SHA-256 mismatch for {name}")


# Shared inputs are regular source files, never a function-probe output or a snapshot.
SHARED_SOURCES = {
    "system": {"model.cpp", "core.cpp", "allocation.hpp", "array.hpp", "api.hpp"},
    "plang": {"model.cpp", "commands.cpp", "script.hpp"},
    "regex": {"model.cpp", "core.cpp", "api.hpp", "allocation.hpp", "array.hpp"},
    "liquid": {"model.cpp", "bindings.hpp", "values.hpp", "types.hpp"},
    "input": {
        "model.cpp", "bindings.hpp", "constructors.hpp", "devices.hpp", "joystick.hpp",
        "keys.hpp", "names.hpp", "values.hpp",
    },
    "gameobject": {"model.cpp", "constants.cpp", "new.cpp", "constants.hpp", "script_index.hpp"},
    "tilemap": {
        "model.cpp", "constants.cpp", "new.cpp", "constants.hpp", "types.hpp", "bindings.hpp",
        "base.cpp", "chip.cpp", "context.cpp", "layerref.cpp", "resource.cpp", "errors.cpp",
        "register_chip.cpp", "draw.cpp",
    },
}


def input_path(source, module, name):
    relative = relative_input(name)
    if module == "random" and name == "script_registration.hpp":
        return source.parent / relative
    if module in SHARED_SOURCES:
        if name == "avs_abi.hpp":
            return source.parent.parent / relative
        if name in SHARED_SOURCES[module]:
            return source.parent / relative
    return source / relative


def build_commands(spec, module, tools, wine, rc, directory):
    sources = [unit + ".cpp" for unit in spec["units"]]
    objects = [unit + ".obj" for unit in spec["units"]]
    libraries = list(spec["libraries"])
    compile_flags = list(spec["compile"])
    cc, linker = tools / "bin/cl.exe", tools / "bin/link.exe"
    commands = [[rc, "/fo", module + ".res", module + ".rc"]]
    intermediates = [*objects, module + ".res"]
    if module in SHARED_SOURCES:
        # This non-LTCG archive supplies one contiguous block of globals.
        # An override following /GL- or /Gw- can silently split the block.
        required = {"/c", "/GL-", "/Gw-", "/volatileMetadata-"}
        supported = required | {"/nologo", "/MT", "/Zl", "/O2", "/GS", "/std:c++14",
                                "/experimental:deterministic"}
        if not required <= set(spec.get("storage_compile", [])) <= supported:
            raise ValueError(f"unsupported {module} storage compiler switches")
        if ("storage.cpp" not in spec["inputs"] or "storage" in spec["units"]
                or "storage.lib" in libraries or "libcpmt.lib" not in libraries):
            raise ValueError(f"{module} requires separate storage and static C++ runtime")
        # Extract the ordinary .bss contribution after the CRT. Linking the
        # object directly would put the globals in front of CRT storage.
        path = "Z:" + str(directory.resolve()).replace("/", "\\")
        compile_flags.append(f"/pathmap:{path}=C:\\model")
        commands.extend([
            [wine, cc, *spec["storage_compile"], f"/pathmap:{path}=C:\\storage",
             "/Fostorage.obj", "storage.cpp"],
            [wine, linker, "/LIB", "/nologo", "/Brepro", "/MACHINE:X86",
             "/OUT:storage.lib", "storage.obj"],
        ])
        libraries.append("storage.lib")
        intermediates.extend(["storage.obj", "storage.lib"])
    if module in {"input", "system"}:
        # These import libraries are built locally from standard DEF files.
        # Resolve the system imports before the static C runtime pulls KERNEL32 members.
        imports = ["winmm.lib"] if module == "system" else ["winmm.lib", "dinput8.lib", "xinput.lib"]
        if set(spec.get("generated_imports", {})) != set(imports):
            raise ValueError(f"{module} requires pinned generated import libraries")
        if libraries[:2] != ["kernel32.lib", "user32.lib"] or set(imports) & set(libraries):
            raise ValueError(f"unexpected {module} library order")
        if module == "input" and ("format.cpp" not in spec["inputs"] or "format" in spec["units"]):
            raise ValueError("input requires a separate format object")
        for library in imports:
            definition = Path(library).with_suffix(".def").name
            if definition not in spec["inputs"]:
                raise ValueError(f"missing {module} import definition")
            commands.append(["llvm-dlltool", "-m", "i386", "-k", "-d", definition, "-l", library])
        libraries[2:2] = imports
        intermediates.extend(imports)
        if module == "input":
            commands.append([wine, cc, *spec["storage_compile"], "/DAVS_INPUT_LINK", "format.cpp"])
            objects.insert(0, "format.obj")
            intermediates.append("format.obj")
    commands.append([wine, cc, *compile_flags, *sources])
    first_link = len(commands)
    commands.append([wine, linker, *spec["link"], *objects, *libraries])
    return link_commands(commands, spec.get("link_passes", 1)), first_link, intermediates


def build(out, tools, wine, module="random"):
    """Use only project sources, compiler, libraries and resources. No reference PE."""
    source = module_path(module) / "linked"
    config = (source / "link.toml").read_bytes()
    spec = tomllib.loads(config.decode())
    tools = tools.resolve(strict=True)
    verify_inputs(tools, spec["sha256"])
    wine = wine.resolve(strict=True)
    rc = shutil.which("llvm-rc")
    if not rc:
        raise ValueError("llvm-rc required")
    env = dict(
        os.environ,
        WINEPREFIX=str(WORK / "wine-v142"),
        WINEDEBUG="-all",
        WINEDLLOVERRIDES="winemenubuilder.exe,mscoree,mshtml=d",
        VSCMD_SKIP_SENDTELEMETRY="1",
    )
    for key in (
        "DISPLAY",
        "WAYLAND_DISPLAY",
        "CL",
        "_CL_",
        "LINK",
        "_LINK_",
        "INCLUDE",
        "LIB",
        "LIBPATH",
    ):
        env.pop(key, None)
    sources = [unit + ".cpp" for unit in spec["units"]]
    for name in sources + spec["inputs"] + spec["libraries"]:
        relative_input(name)
    tree_hashes = spec.get("tree_sha256", {})
    if module == "steam_api" and "steam_api.lib" not in spec["libraries"]:
        raise ValueError("steam_api requires the pinned Steam name-import library")
    if module in {"dynamictexture", "dynamicshape", "steam_api", "regex", "system"}:
        if not {"include", "ucrt"} <= set(tree_hashes):
            raise ValueError(f"{module} requires pinned include and ucrt trees")
        if "libcpmt.lib" not in spec["libraries"]:
            raise ValueError(f"{module} requires libcpmt.lib")
        if not {"/Iinclude", "/Iucrt"} <= set(spec["compile"]):
            raise ValueError(f"{module} requires /Iinclude and /Iucrt")
    for name in sources + spec["inputs"] + spec["libraries"]:
        if any(
            relative_input(name) == relative_input(tree)
            or relative_input(tree) in relative_input(name).parents
            for tree in tree_hashes
        ):
            raise ValueError("source/library input overlaps a pinned tree")
    for name in spec["libraries"]:
        if "lib/" + name not in spec["sha256"]:
            raise ValueError(f"unpinned library: {name}")
    report = dict(
        kind="independent-link",
        module=module,
        config_sha256=digest(config),
        dependencies=spec["sha256"],
        wine_sha256=digest(wine.read_bytes()),
        llvm_rc_sha256=digest(Path(rc).read_bytes()),
        inputs={},
        steps=[],
        outputs={},
    )
    if out.exists():
        raise ValueError(f"output directory already exists: {out}")
    with tempfile.TemporaryDirectory() as tmp:
        d = Path(tmp)
        commands, first_link, intermediates = build_commands(spec, module, tools, wine, rc, d)
        if module in {"input", "system"}:
            dlltool = shutil.which("llvm-dlltool")
            if not dlltool:
                raise ValueError(f"llvm-dlltool required for {module}")
            report["llvm_dlltool_sha256"] = digest(Path(dlltool).read_bytes())
            for command in commands:
                if command[0] == "llvm-dlltool":
                    command[0] = dlltool
        report["input_trees"] = copy_input_trees(tools, d, tree_hashes)
        for name in sources + spec["inputs"]:
            data = input_path(source, module, name).read_bytes()
            if name == module + ".manifest":
                # Resource strings in the Win32 manifest use CRLF on disk.
                data = data.replace(b"\r\n", b"\n").replace(b"\n", b"\r\n")
            (d / name).parent.mkdir(parents=True, exist_ok=True)
            (d / name).write_bytes(data)
            report["inputs"][name] = digest(data)
        for name in spec["libraries"]:
            shutil.copyfile(tools / "lib" / name, d / name)
        for step, cmd in enumerate(commands):
            if module in {"input", "system"} and step == first_link:
                verify_inputs(d, spec["generated_imports"])
            proc = subprocess.run(cmd, cwd=d, env=env, capture_output=True, timeout=150)
            log = (proc.stdout + proc.stderr).decode(errors="replace").strip()
            if proc.returncode:
                raise ValueError(f"{cmd[0]} exited {proc.returncode}: {log}")
            record = dict(command=list(map(str, cmd)), log=log)
            if step >= first_link:
                record["linked_sha256"] = digest((d / (module + ".avs")).read_bytes())
            report["steps"].append(record)
        link_map = (d / (module + ".map")).read_bytes()
        report["runtime_owners"] = runtime_owners(link_map.decode(errors="replace"))
        aliases = dict(flag.split(":", 1)[1].split("=", 1) for flag in spec["link"]
                       if flag.startswith("/ALTERNATENAME:"))
        if aliases:
            report["alternate_addresses"] = verify_alternate_map(link_map, aliases)
        report["intermediates"] = {n: digest((d / n).read_bytes()) for n in intermediates}
        out.mkdir(parents=True, exist_ok=False)
        for suffix in (".avs", ".map", ".pdb", ".iobj"):
            name = module + suffix
            data = (d / name).read_bytes()
            (out / name).write_bytes(data)
            report["outputs"][name] = digest(data)
    (out / "build.json").write_text(json.dumps(report, indent=2) + "\n")
    return report


def runtime_owners(text):
    expected = {
        "__DllMainCRTStartup@12": "libcmt:dll_dllmain.obj",
        "??3@YAXPAXI@Z": "libcmt:delete_scalar_size.obj",
        "___std_exception_copy": "libvcruntime:std_exception.obj",
        "___std_exception_destroy": "libvcruntime:std_exception.obj",
        "__CxxThrowException@8": "libvcruntime:throw.obj",
        "_free": "libucrt:free.obj",
        "_malloc": "libucrt:malloc.obj",
    }
    owners = {}
    for line in text.splitlines():
        fields = line.split()
        if len(fields) >= 4 and fields[1] in expected and fields[0].startswith("0001:"):
            if fields[1] in owners:
                raise ValueError("ambiguous runtime symbol in link map")
            owners[fields[1]] = fields[-1]
    if owners != expected:
        raise ValueError(f"unexpected runtime symbol sources: {owners}")
    return owners


def directory(image, index):
    (pe,) = unpack_from("<I", image, 60)
    return unpack_from("<II", image, pe + 24 + 96 + index * 8)


def rdata_differences(reference, candidate, section, *, regions=None, details=None):
    """Classify every changed byte by the pinned image's PE directories."""
    # Named regions break down "other" for diagnostics only. They never
    # add an exception to the comparison or change any acceptance condition.
    regions = regions or {}
    if regions and details is None:
        raise ValueError("named rdata regions require a diagnostic output")
    previous = section["rva"]
    for label, bounds in regions.items():
        if not isinstance(bounds, list) or len(bounds) != 2 or any(type(v) is not int for v in bounds):
            raise ValueError("invalid rdata diagnostic range")
        first, end = bounds
        if label == "unclassified" or not previous <= first < end <= section["rva"] + section["virtual_size"]:
            raise ValueError("unordered or out-of-section rdata diagnostic range")
        previous = end
    if details is not None:
        details.update({label: 0 for label in regions})
        details["unclassified"] = 0
    spans = []
    pos, size = directory(reference, 12)
    spans.append((pos, pos + size, "iat"))
    pos, size = directory(reference, 6)
    for record in range(pos, pos + size, 28):
        spans.append((record + 4, record + 8, "debug_timestamp"))
        kind, length, rva = unpack_from("<III", reference, record + 12)
        if kind == 2 and length >= 24 and reference[rva : rva + 4] == b"RSDS":
            spans += [(rva + 4, rva + 20, "pdb_guid"), (rva + 24, rva + length, "pdb_path")]
    counts = dict(iat=0, debug_timestamp=0, pdb_guid=0, pdb_path=0, other=0)
    for i in range(section["rva"], section["rva"] + section["virtual_size"]):
        if i >= len(candidate) or reference[i] != candidate[i]:
            key = next((k for start, end, k in spans if start <= i < end), "other")
            counts[key] += 1
            if key == "other" and details is not None:
                label = next((k for k, (a, b) in regions.items() if a <= i < b), "unclassified")
                details[label] += 1
    return counts


def data_differences(reference, candidate, section, module="random", candidate_section=None):
    """Partition complete reference .data extents, including diagnostic layouts."""
    if module not in MODULES:
        raise ValueError(f"unsupported module: {module}")
    extent, rtti_start, rtti_end = MODULES[module]
    start = section["rva"]
    if section["virtual_size"] != extent:
        raise ValueError(f"unexpected {module}.avs data extent")
    if start < 0 or start + extent > len(reference):
        raise ValueError("reference .data outside mapped image")
    other = section if candidate_section is None else candidate_section
    candidate_start = other["rva"]
    candidate_extent = other["virtual_size"]

    def changed(offset):
        position = candidate_start + offset
        return (
            offset >= candidate_extent
            or position >= len(candidate)
            or position < 0
            or reference[start + offset] != candidate[position]
        )

    # Compare reference-relative offsets even for diagnostics with a different layout.
    # Missing candidate bytes count as differences; no range is truncated.
    # .data, .data$r + .data$rs (RTTI), .bss. Count all bytes, including zeros.
    spans = (("initialized", 0, rtti_start), ("rtti", rtti_start, rtti_end), ("bss", rtti_end, extent))
    return {name: sum(changed(i) for i in range(a, b)) for name, a, b in spans}


def text_differences(reference, candidate, section, rows, exceptions):
    """Account for a mapped .text delta. Never use these ranges for link placement or acceptance."""
    start = section["rva"]
    stop = start + section["virtual_size"]
    if not 0 <= start < stop <= min(len(reference), len(candidate)):
        raise ValueError("text section outside mapped images")
    ranges = [(r["rva"], r["size"], r["name"], r["kind"])
              for r in rows.values() if r["kind"] in CODE_KINDS]
    function_count = len(ranges)
    for entry in exceptions:
        owner = rows.get(entry["owner"])
        if not owner or owner["kind"] not in CODE_KINDS:
            raise ValueError("unknown exception owner in text comparison")
        ranges.append((entry["code"], entry["code_size"], owner["name"], "exception"))
    # Count gaps separately, including bytes immediately after the last instruction.
    # A larger or shorter candidate cannot disappear by slicing to registered lengths.
    cursor = start
    changed = []
    other = []
    for rva, size, name, kind in sorted(ranges):
        if not cursor <= rva < rva + size <= stop:
            raise ValueError("overlapping or invalid registered text interval")
        other.extend(i for i in range(cursor, rva) if reference[i] != candidate[i])
        cursor = rva + size
        delta = [i for i in range(rva, cursor) if reference[i] != candidate[i]]
        if delta:
            changed.append(dict(name=name, kind=kind, rva=hex(rva), size=size,
                                first_difference=delta[0] - rva, differing_bytes=len(delta)))
    other.extend(i for i in range(cursor, stop) if reference[i] != candidate[i])
    return dict(functions=function_count, exception_sections=len(exceptions), changed=changed,
                unassigned_bytes=len(other), first_unassigned_rvas=[hex(i) for i in other[:16]],
                differing_bytes=len(other) + sum(r["differing_bytes"] for r in changed))


def check_candidate(candidate, module="random"):
    config = tomllib.loads((module_path(module) / "module.toml").read_text())
    reference = (ROOT / config["snapshot"]).read_bytes()
    if digest(reference) != config["sha256"]:
        raise ValueError("wrong snapshot SHA-256")
    report = compare(reference, candidate)
    if report["reference_base"] != config["base"]:
        raise ValueError("unexpected snapshot base")
    if candidate == reference:
        raise ValueError("snapshot cannot serve as its own candidate")
    loaded = mapped(candidate, report["reference_base"])
    target = mapped(reference)
    left, right = abi(target), abi(loaded)
    sections = {row["name"]: row for row in report["sections"]}
    expected = inspect(reference)
    actual = inspect(candidate)
    layout = [s["name"] for s in actual["sections"]] == [
        s["name"] for s in expected["sections"]
    ] and all(row["reference"] == row["candidate"] for row in sections.values())
    static_data_matches = False
    rdata_row = sections.get(".rdata", {})
    data_row = sections.get(".data", {})
    if layout:
        details = {} if "rdata_diagnostics" in config else None
        if module in SHARED_SOURCES:
            symbols = (module_path(module) / "symbols.csv").read_bytes()
            rows = registry(symbols.decode().splitlines(), len(target))
            expanded = register_mapped_aliases(rows, config.get("ltcg", {}).get("map_aliases", {}))
            entries = select_exception_sections(config, expanded, include_pending=True)
            # Validate shared extents before counting physical code ranges once.
            register_shared_handlers(expanded, entries)
            exceptions = [e for e in entries if "shared_with" not in e]
            report["text_diagnostics"] = text_differences(
                target, loaded, sections[".text"]["reference"], rows, exceptions
            )
            report["symbols_sha256"] = digest(symbols)
        counts = rdata_differences(
            target, loaded, rdata_row["reference"], regions=config.get("rdata_diagnostics"), details=details
        )
        if details is not None:
            report["rdata_other_breakdown"] = details
        report["rdata_changed_bytes"] = counts
    if data_row.get("reference") is not None and data_row.get("candidate") is not None:
        data = data_differences(target, loaded, data_row["reference"], module, data_row["candidate"])
        report["data_changed_bytes"] = data
        report["data_comparison_coordinates"] = "section-relative offsets; reference RTTI extents"
        if layout:
            static_data_matches = counts["other"] == 0 and data["rtti"] == 0
    report["diagnostic_only"] = not layout
    matched = [
        name
        for name, row in sections.items()
        if "loaded_comparison" in row and row["loaded_comparison"]["first_difference"] is None
    ]
    passed = (
        layout
        and left == right
        and report["reference_entry"] == report["candidate_entry"]
        and {".text", ".rsrc", ".reloc"} <= set(matched)
        and static_data_matches
    )
    report["all_sections_identical"] = layout and len(matched) == len(sections)
    report.update(
        kind="mapped-code-and-layout",
        module=module,
        layout_matches=layout,
        abi_matches=left == right,
        reference_abi=left,
        candidate_abi=right,
        matched_sections=matched,
        snapshot_sha256=digest(reference),
        candidate=actual,
        passed=passed,
        disk_original_verified=False,
    )
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--module", choices=MODULES, default="random")
    sub = parser.add_subparsers(dest="action", required=True)
    builder = sub.add_parser("build", help="link from sources without any snapshot")
    builder.add_argument("--out", type=Path, required=True)
    builder.add_argument("--tools", type=Path, default=DEFAULT_TOOLS)
    builder.add_argument("--wine", type=Path, default=WINE)
    checker = sub.add_parser("compare", help="check mapped code and layout, not disk equality")
    checker.add_argument("file", type=Path)
    hasher = sub.add_parser("hash-tree", help="print a sorted full-tree input digest")
    hasher.add_argument("directory", type=Path)
    args = parser.parse_args()
    if args.action == "build":
        result = build(args.out, args.tools, args.wine, args.module)
    elif args.action == "compare":
        result = check_candidate(args.file.read_bytes(), args.module)
    else:
        rows = tree_manifest(args.directory)
        result = dict(
            sha256=tree_digest(args.directory),
            files=sum(row[0] == "file" for row in rows),
            bytes=sum(row[2] for row in rows if row[0] == "file"),
        )
    print(json.dumps(result, indent=2))
    return 0 if result.get("passed", True) else 1


def cli():
    try:
        sys.exit(main())
    except (ValueError, KeyError, OSError, subprocess.SubprocessError) as exc:
        print(f"AVS link: {exc}", file=sys.stderr)
        sys.exit(2)


if __name__ == "__main__":
    cli()
