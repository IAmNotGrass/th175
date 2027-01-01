"""Build and compare whole x86 functions against a pinned AVS snapshot."""
import argparse
import csv
from hashlib import sha256
import json
import os
from pathlib import Path
import re
from struct import unpack_from
import subprocess
import sys
import tempfile
import tomllib

sys.path.insert(0, str(Path(__file__).resolve().parent))
from coff import private_initializer_pairs, read_object, relocate
from local_headers import copy_headers
from project import ROOT, difference, inspect

MODULE = ROOT / "matching/random"
WORK = ROOT / "work/matching"
CODE_KINDS = {"crt", "plugin"}
WINE = Path.home() / ".local/share/Steam/steamapps/common/Proton - Experimental/files/bin/wine"


def digest(data):
    return sha256(data).hexdigest()


def registry(stream, extent):
    rows = {}
    end = -1
    for row in csv.DictReader(stream):
        name, kind = row["symbol"], row["kind"]
        start, size = int(row["rva"], 0), int(row["size"])
        if not name or name in rows or start < end or not 0 <= start < extent or start + size > extent:
            raise ValueError(f"invalid or overlapping symbol: {name}")
        if kind in CODE_KINDS or kind == "literal":
            if size <= 0:
                raise ValueError(f"invalid size: {name}")
        elif kind == "vtable":
            if size < 0 or size % 4:
                raise ValueError(f"invalid vtable size: {name}")
        elif kind != "external" or size != 0:
            raise ValueError(f"invalid kind or size: {name}")
        rows[name] = dict(row, rva=start, size=size)
        end = start + max(size, 1)
    if not any(row["kind"] in CODE_KINDS for row in rows.values()):
        raise ValueError("no functions to compare")
    return rows


def selection_mode(crt_only, include_pending):
    return ("crt-only-include-pending" if crt_only and include_pending else
            "crt-only" if crt_only else "include-pending" if include_pending else "default")


def select_functions(rows, pending, crt_only, include_pending, additional_crt=(), *, pending_crt=()):
    """Keep the default regression set separate from named work in progress."""
    if any(rows.get(name, {}).get("kind") != "plugin" for name in pending):
        raise ValueError("unknown or non-plugin pending function")
    if any(rows.get(name, {}).get("kind") != "crt" for name in additional_crt):
        raise ValueError("unknown or non-CRT link-time function")
    if any(rows.get(name, {}).get("kind") != "crt" for name in pending_crt):
        raise ValueError("unknown or non-CRT pending function")
    selected = dict(rows)
    if not include_pending:
        for name in pending_crt:
            selected[name] = dict(rows[name], kind="external", size=0)
    if crt_only:
        selected = {k: r for k, r in selected.items() if r["kind"] != "plugin"}
        for name, row in selected.items():
            if row["kind"] == "vtable":
                selected[name] = dict(row, size=0)
        for name in additional_crt:
            selected[name] = dict(rows[name], kind="external", size=0)
        if not any(r["kind"] == "crt" for r in selected.values()):
            raise ValueError("missing CRT functions")
    else:
        if not include_pending:
            for name in pending:
                # An unverified callee can still be a valid link target.
                selected[name] = dict(rows[name], kind="external", size=0)
        if not any(r["kind"] == "plugin" for r in selected.values()):
            raise ValueError("missing plugin functions")
    return selected


def select_exception_sections(config, rows, include_pending):
    """An accepted handler can have a pending owner. A pending handler must have one."""
    accepted = config.get("exception_sections", [])
    pending = config.get("pending_exception_sections", [])
    pending_functions = set(config.get("ltcg", {}).get("pending", config.get("pending", [])))
    pending_functions.update(config.get("pending_crt", []))
    checked = set()
    for entry in (*accepted, *pending):
        owner = entry["owner"]
        if rows.get(owner, {}).get("kind") not in CODE_KINDS:
            raise ValueError(f"invalid exception owner: {owner}")
        if owner in checked:
            raise ValueError(f"duplicate exception owner: {owner}")
        checked.add(owner)
    if any(entry["owner"] not in pending_functions for entry in pending):
        raise ValueError("pending exception owner is not a pending function")
    return [*accepted, *pending] if include_pending else accepted


def verify_alternate_map(data, aliases):
    """Verify the addresses LINK actually assigned, independent of the reference layout."""
    wanted = set(aliases) | set(aliases.values())
    addresses = {}
    for line in data.decode("ascii", errors="replace").splitlines():
        fields = line.split()
        if len(fields) < 4 or fields[1] not in wanted or fields[3] != "f":
            continue
        section, name, address = fields[:3]
        location = re.fullmatch(r"([0-9a-fA-F]{1,4}):([0-9a-fA-F]{1,8})", section)
        if (name in addresses or not location
                or not re.fullmatch(r"[0-9a-fA-F]{1,8}", address)):
            raise ValueError(f"ambiguous or invalid link map entry: {name}")
        segment, offset = (int(part, 16) for part in location.groups())
        if not segment:
            raise ValueError(f"invalid link map section: {name}")
        addresses[name] = (segment, offset, int(address, 16))
    for alias, target in aliases.items():
        if alias not in addresses or addresses[alias] != addresses.get(target):
            raise ValueError(f"unresolved or different link map addresses: {alias}")
    return {alias: hex(addresses[alias][2]) for alias in aliases}


def register_mapped_aliases(rows, mapped):
    """Extend the layout after determining the actual link roots. No alias adds coverage."""
    expanded = dict(rows)
    for alias, target in mapped.items():
        if (not alias or alias in rows or target in mapped or target not in rows
                or rows[target]["kind"] not in (*CODE_KINDS, "external")):
            raise ValueError(f"invalid mapped alias: {alias}")
        expanded[alias] = dict(rows[target], symbol=alias, name=alias)
    return expanded


def verify_mapped_bodies(obj, rows, mapped, entries):
    """Require identical COMDATs modulo the separately checked shared EH handler."""
    sections, weak = read_object(obj)
    shared = {e["owner"]: e["shared_with"] for e in entries if "shared_with" in e}
    for alias, target in mapped.items():
        if rows[target]["kind"] == "external":
            if any(n in sections or n in weak for n in (alias, target)):
                raise ValueError(f"expected two external link targets: {alias}")
            continue
        if (not rows[alias]["size"] or alias not in sections or target not in sections
                or shared.get(alias) != target):
            raise ValueError(f"missing shared EH owner: {alias}")
        raw, refs, code = sections[alias]
        handler = "__ehhandler$" + alias
        refs = [(p, "__ehhandler$" + target if n == handler else n, k) for p, n, k in refs]
        if not code or (raw, refs, code) != sections[target]:
            raise ValueError(f"different mapped function: {alias}")


def check(image, base, rows, obj, *, include_static=False, folded_functions=None,
          alternate_names=None, tls=None, mapped_bodies=(), exception_owners=None, private_initializers=()):
    # The candidate is produced solely from the object and the symbol map.
    section_numbers = {}
    private_names = {symbol for pair in private_initializer_pairs(private_initializers) for symbol in pair}
    if any(rows.get(symbol, {}).get("kind") not in CODE_KINDS or not rows[symbol]["size"]
           for symbol in private_names):
        raise ValueError("private initializer pair requires two registered complete functions")
    options = {"private_initializers": private_initializers} if private_names else {}
    sections, fallbacks = read_object(obj, include_static=include_static,
                                      section_numbers=section_numbers, **options)
    layout = {sym: base + row["rva"] for sym, row in rows.items()}
    # A folded address may occur in more than one vtable. Require both
    # complete code sections, with the same bytes AND symbolic relocations.
    # The canonical section below must still match the mapped image.
    folded = folded_functions or {}
    for alias, canonical in folded.items():
        if not alias or alias in layout or rows.get(canonical, {}).get("kind") not in CODE_KINDS:
            raise ValueError(f"invalid folded function: {alias}")
        if canonical not in sections or alias not in sections or not sections[alias][2]:
            raise ValueError(f"missing folded code COMDAT: {alias}")
        if section_numbers[alias] == section_numbers[canonical]:
            raise ValueError(f"folded symbols use the same code COMDAT: {alias}")
        if sections[alias] != sections[canonical]:
            raise ValueError(f"different folded code COMDAT: {alias}")
        layout[alias] = layout[canonical]
    # /ALTERNATENAME keeps a call opaque to LTCG. Unlike folded methods,
    # the alias must be undefined and its target must have an actual body.
    aliases = alternate_names or {}
    for alias, target in aliases.items():
        if (not alias or alias in layout or alias in sections or alias in fallbacks
                or target not in rows or target not in sections or not sections[target][2]):
            raise ValueError(f"invalid alternate function: {alias}")
        layout[alias] = layout[target]
    used_fallbacks = {}
    duplicates = []
    results = []
    for sym, row in rows.items():
        if not row["size"]:
            continue
        if sym not in sections:
            raise ValueError(f"missing COMDAT: {sym}")
        raw, refs, code = sections[sym]
        if code != (row["kind"] in CODE_KINDS):
            raise ValueError(f"wrong section type for {sym}")
        if row["kind"] == "vtable":
            slots = sorted((offset, kind) for offset, _, kind in refs)
            if slots != [(offset, 6) for offset in range(0, len(raw), 4)]:
                raise ValueError(f"expected one DIR32 per vtable slot: {sym}")
        for _, target, _ in refs:
            if target not in layout and target in fallbacks:
                fallback = fallbacks[target]
                if fallback not in layout:
                    raise ValueError(f"unmapped weak fallback: {fallback}")
                layout[target] = layout[fallback]
                used_fallbacks[target] = fallback
        candidate = relocate(raw, refs, layout[sym], layout, tls=tls)
        start = row["rva"]
        expected = image[start:start + row["size"]]
        if len(expected) != row["size"]:
            raise ValueError("short reference")
        delta = difference(expected, candidate)
        mismatches = sum(x != y for x, y in zip(expected, candidate))
        length_gap = abs(len(expected) - len(candidate))
        results.append(dict(name=row["name"], rva=hex(start), size=len(expected),
                            built_size=len(candidate), kind=row["kind"], identical=delta is None,
                            first_difference=delta, differing_bytes=mismatches + length_gap,
                            candidate_sha256=digest(candidate),
                            reference_sha256=digest(expected),
                            relocations=[{"offset": pos, "symbol": target,
                                          "type": {6: "DIR32", 11: "SECREL", 20: "REL32"}[kind]}
                                         for pos, target, kind in refs]))
        # Identical bytes alone cannot establish a verified MSVC EH owner.
        # Folded COMDATs have identical references. Mapped bodies are checked
        # under their own names before they leave the unique-address totals.
        if code and exception_owners is not None:
            missing = sorted({target for _, target, _ in refs
                              if isinstance(target, str) and target.startswith("__ehhandler$")
                              and (sym not in exception_owners or target != "__ehhandler$" + sym)})
            if missing:
                results[-1]["unverified_handlers"] = missing
        if sym in mapped_bodies:
            duplicates.append(results.pop())

    def verified(row):
        return row["identical"] and "unverified_handlers" not in row

    report = dict(passed=all(verified(r) for r in (*results, *duplicates)), results=results)
    if duplicates:
        report["mapped_bodies"] = duplicates
    report["weak_fallbacks"] = used_fallbacks
    if private_names:
        report["private_initializers"] = list(private_initializers)
    if aliases:
        report["alternate_names"] = aliases
    if folded:
        report["folded_functions"] = folded
    report["literal_bytes"] = sum(r["size"] for r in results if r["kind"] == "literal" and r["identical"])
    report["vtable_bytes"] = sum(r["size"] for r in results if r["kind"] == "vtable" and r["identical"])
    for kind in sorted(CODE_KINDS):
        same = [r for r in results if r["kind"] == kind and verified(r)]
        report[kind + "_functions"] = len(same)
        report[kind + "_bytes"] = sum(r["size"] for r in same)
    return report


def stage_standard_library_unit(module_dir, directory, tools, options):
    """Stage a separate /GL source with the same pinned header trees as independent links."""
    from link_avs import copy_input_trees

    name = options["standard_library_unit"]
    if (not isinstance(name, str) or not name.isascii() or not name.endswith(".cpp")
            or not name[:-4].isidentifier() or name.lower() in ("model.cpp", "support.cpp")):
        raise ValueError("invalid standard library unit")
    hashes = options.get("tree_sha256")
    if not isinstance(hashes, dict) or set(hashes) not in ({"include", "ucrt"}, {"include", "ucrt", "lib"}):
        raise ValueError("expected pinned include and ucrt trees, optionally lib")
    source = module_dir / name
    if source.is_symlink() or not source.is_file():
        raise ValueError("expected a regular C++ file")
    data = source.read_bytes()
    with (directory / name).open("xb") as out:
        out.write(data)
    trees = copy_input_trees(tools, directory, hashes)
    return dict(name=name, sha256=digest(data), trees=trees)


def prepare_link(directory, command):
    """Use an MSVC response file before Wine reaches the Windows command line limit."""
    # Do not count the Wine launcher. Leave room for Wine's path translation.
    windows = subprocess.list2cmdline(command[1:])
    if len(windows.encode("utf-16-le")) < 2 * 30000:
        return command, {}
    args = command[2:]
    if any(not arg or arg.startswith("@") or not arg.isprintable() or '"' in arg for arg in args):
        raise ValueError("invalid linker response file argument")
    lines = "".join(subprocess.list2cmdline([arg]) + "\r\n" for arg in args)
    data = b"\xff\xfe" + lines.encode("utf-16-le")
    name = "probe.rsp"
    with (directory / name).open("xb") as out:
        out.write(data)
    return [*command[:2], "@" + name], {
        "response": dict(name=name, arguments=args, sha256=digest(data))
    }


def read_link_response(directory, response):
    """Retain the exact file consumed by the linker and verify it after linking."""
    data = (directory / "probe.rsp").read_bytes()
    if digest(data) != response["sha256"]:
        raise ValueError("linker response file changed during build")
    return data


def compile_object(cl, wine, source, flags, ltcg=None, *, module_dir=MODULE, abi_header=None, headers=(),
                   include_sha256=None, ucrt_sha256=None):
    cl = cl.resolve(strict=True)
    wine = wine.resolve(strict=True)
    env = dict(os.environ, WINEPREFIX=str(WORK / "wine-v142"), WINEDEBUG="-all",
               WINEDLLOVERRIDES="winemenubuilder.exe,mscoree,mshtml=d",
               VSCMD_SKIP_SENDTELEMETRY="1")
    for key in ("DISPLAY", "WAYLAND_DISPLAY", "CL", "_CL_", "LINK", "_LINK_", "INCLUDE", "LIB", "LIBPATH"):
        env.pop(key, None)
    debug = "/ZI" in flags
    if debug:
        from jmcprobe import debug_directory
    with (debug_directory(WORK) if debug else tempfile.TemporaryDirectory()) as d:
        (Path(d) / "model.cpp").write_bytes(source)
        # Wine maps the temporary directory using its standard Z: drive.
        workdir = "Z:" + str(Path(d).resolve()).replace("/", "\\")
        cc = [str(wine), str(cl), *flags]
        if not debug:  # /ZI conflicts with /experimental:deterministic, required for /pathmap.
            cc.append(f"/pathmap:{workdir}=C:\\model")
        info = dict(compiler_sha256=digest(cl.read_bytes()), source_sha256=digest(source),
                    steps=[])
        if include_sha256 is not None:
            from link_avs import copy_input_trees
            trees = {"include": include_sha256}
            if ucrt_sha256 is not None:
                trees["ucrt"] = ucrt_sha256
            info["input_trees"] = copy_input_trees(cl.parent.parent, Path(d), trees)
            cc.extend(["/X", *("/I" + name for name in trees)])
        if headers:
            info["headers"] = copy_headers(module_dir, Path(d), headers)
        if abi_header is not None:
            (Path(d) / "avs_abi.hpp").write_bytes(abi_header)
            info["abi_sha256"] = digest(abi_header)
        commands = []
        if ltcg:
            if ltcg.get("headers"):
                info["headers"] = copy_headers(module_dir, Path(d), ltcg["headers"])
            # Only the model sources get /GL. The opaque support object resolves names
            # without letting the optimizer see or fold its placeholder bodies.
            linker = cl.with_name("link.exe").resolve(strict=True)
            linker_hash = digest(linker.read_bytes())
            if "linker_sha256" in ltcg and linker_hash != ltcg["linker_sha256"]:
                raise ValueError("wrong linker SHA-256")
            if ltcg.get("registered_roots"):
                support = ((module_dir / "support.cpp") if ltcg.get("module_support") else
                           (module_dir.parent / "avs_link_support.cpp")).read_bytes()
            else:
                support = (module_dir / ltcg["support"]).read_bytes()
                header = (module_dir / "interfaces.hpp").read_bytes()
                (Path(d) / "interfaces.hpp").write_bytes(header)
                info["interface_sha256"] = digest(header)
            (Path(d) / "support.cpp").write_bytes(support)
            commands.append([*cc, "/Fosupport.obj", "support.cpp"])
            commands.append([*cc, "/GL", "/Fomodel.obj", "model.cpp"])
            objects = ["support.obj", "model.obj"]
            if "standard_library_unit" in ltcg:
                unit = stage_standard_library_unit(module_dir, Path(d), cl.parent.parent, ltcg)
                info["standard_library_unit"] = unit
                commands.append([*cc, "/Iinclude", "/Iucrt", "/GL", "/Fostl.obj", unit["name"]])
                objects.append("stl.obj")
            aliases = ltcg.get("alternate_names", {})
            if "tls_sha256" in ltcg:
                from tlsprobe import stage_runtime
                objects.extend(stage_runtime(Path(d), cl.parent.parent, ltcg["tls_sha256"]))
                info["tls_sha256"] = ltcg["tls_sha256"]
            extra = ["/MAP:probe.map"] if aliases or "tls_sha256" in ltcg or ltcg.get("map_aliases") else []
            extra.extend(f"/ALTERNATENAME:{a}={t}" for a, t in aliases.items())
            commands.append([str(wine), str(linker), *ltcg["link_flags"], *extra,
                             "/OUT:probe.dll", "/LTCGOUT:model.iobj", *objects])
            info.update(linker_sha256=linker_hash, support_sha256=digest(support))
            obj = "model.iobj"
        else:
            commands.append([*cc, "/Fomodel.obj", "model.cpp"])
            obj = "model.obj"
        for args in commands:
            details = {}
            if ltcg and args[1] == str(linker):
                args, details = prepare_link(Path(d), args)
            proc = subprocess.run(args, cwd=d, env=env, capture_output=True, timeout=90)
            log = (proc.stdout + proc.stderr).decode(errors="replace").strip()
            if proc.returncode:
                raise ValueError(f"{Path(args[1]).name} exit {proc.returncode}: {log}")
            if "response" in details:
                info["_link_response"] = read_link_response(Path(d), details["response"])
            info["steps"].append(dict(command=args, log=log, **details))
        if ltcg and (aliases or "tls_sha256" in ltcg or ltcg.get("map_aliases")):
            info["_link_map"] = (Path(d) / "probe.map").read_bytes()
        if ltcg and aliases:
            link_map = info["_link_map"]
            info["alternate_addresses"] = verify_alternate_map(link_map, aliases)
            info["map_sha256"] = digest(link_map)
        return (Path(d) / obj).read_bytes(), info


def progress(stream, base, results):
    """Ghidra body counts may include disjoint ranges. Keep them separate from match lengths."""
    found = {}
    for line in stream:
        if not line.startswith("FN "):
            continue
        _, va, count, name = line.rstrip().split(maxsplit=3)
        rva = int(va, 16) - base
        if rva < 0 or rva in found:
            raise ValueError("invalid or duplicate Ghidra address")
        found[rva] = [name, int(count), "", "", "unverified"]
    if not found or min(found) != 0x1000:
        raise ValueError("expected the AVS function list starting at RVA 0x1000")
    for item in results:
        if item["kind"] not in CODE_KINDS:
            continue
        rva = int(item["rva"], 0)
        row = found.setdefault(rva, ["", "", "", "", ""])
        status = "matched-" + item["kind"] if item["identical"] else "different"
        if item["identical"] and "unverified_handlers" in item:
            status = "unverified"
        row[2:] = [item["name"], item["size"], status]
    return [[hex(rva), *found[rva]] for rva in sorted(found)]


def split_clang_units(config, rows):
    """Keep a single address map while assigning each complete function to one object."""
    units = config["clang_units"]
    if (config.get("driver") != "clang-cl" or not units or "debug_units" in config
            or config.get("ltcg") or config.get("pending_exception_sections")):
        raise ValueError("invalid clang units")
    owners = {}
    for name, unit in units.items():
        if not name.isidentifier() or name.lower() == "model" or not unit["functions"]:
            raise ValueError("invalid clang unit name or empty function list")
        for symbol in unit["functions"]:
            if (symbol in owners or rows.get(symbol, {}).get("kind") != "plugin"
                    or symbol in config.get("folded_functions", {}).values()):
                raise ValueError("invalid or duplicate clang unit function")
            owners[symbol] = name
    return {
        name: {symbol: row if owners.get(symbol, "model") == name
               else dict(row, kind="external", size=0) for symbol, row in rows.items()}
        for name in ["model", *units]
    }


def compare_clang_units(args, config, module_dir, image, layouts, report, *, registered=None):
    from clang_eh import attach
    from clang_probe import compile_object as compile_clang
    from jmcprobe import merge_unit
    artifacts = {}
    report["clang_units"] = {}
    for name, layout in layouts.items():
        filename = name + ".obj"
        if args.object:
            path = args.object.with_name(filename)
            obj, build = path.read_bytes(), dict(prebuilt=str(path))
        else:
            source = (module_dir / (name + ".cpp")).read_bytes()
            flags = config["flags"] + config["clang_units"][name]["flags"]
            obj, build = compile_clang(args.cl, source, flags, config["compiler_sha256"],
                                       module_dir=module_dir, headers=config["clang_units"][name].get("headers", ()))
        private = config["clang_units"][name].get("static_functions", [])
        result = check(image, config["base"], layout, obj, include_static=bool(private))
        attach(image, config, registered or layout, layout, obj, name, result, report)
        merge_unit(report, result, name)
        report["clang_units"][name] = dict(build=build, object_sha256=digest(obj), passed=result["passed"])
        artifacts[filename] = obj
    return artifacts


def compare_debug_units(args, config, module_dir, image, main_obj, report):
    """Check each independent /ZI unit at its own layout, including local RTC data."""
    from jmcprobe import merge_unit, unit_targets, verify
    names = config["debug_units"]
    if (args.module != "fileparser_sq" or "/ZI" not in config["flags"]
            or len(set(names)) != len(names) or "model" in names):
        raise ValueError("invalid debug units")
    if (set(config.get("debug_headers", {})) | set(config.get("debug_include", {}))) - set(names):
        raise ValueError("headers for an unknown debug unit")
    if set(config.get("debug_ucrt", {})) - set(config.get("debug_include", {})):
        raise ValueError("UCRT unit without a compiler include tree")
    main = read_object(main_obj)[0]["__JustMyCode_Default"]
    artifacts = {}
    report["debug_units"] = {}
    targets = {int(key, 0): value for key, value in config["debug_thunks"].items()}
    used = set()
    for name in names:
        if not name.isidentifier():
            raise ValueError("invalid debug unit name")
        symbols = (module_dir / (name + ".csv")).read_bytes()
        rows = registry(symbols.decode().splitlines(), len(image))
        filename = name + ".obj"
        if args.object:
            path = args.object.with_name(filename)
            obj = path.read_bytes()
            build = dict(prebuilt=str(path))
        else:
            source = (module_dir / (name + ".cpp")).read_bytes()
            obj, build = compile_object(args.cl, args.wine, source, list(config["flags"]),
                                        module_dir=module_dir,
                                        headers=config.get("debug_headers", {}).get(name, []),
                                        include_sha256=config.get("debug_include", {}).get(name),
                                        ucrt_sha256=config.get("debug_ucrt", {}).get(name))
        artifacts[filename] = obj
        if read_object(obj)[0].get("__JustMyCode_Default") != main:
            raise ValueError("different /JMC default implementation")
        thunks = unit_targets(rows, targets, used)
        layout, build["jmc"] = verify(image, obj, rows, thunks, exports=False,
                                      exception_header=name == "allocate")
        result = check(image, config["base"], layout, obj)
        merge_unit(report, result, name)
        report["debug_units"][name] = dict(build=build, symbols_sha256=digest(symbols),
                                             object_sha256=digest(obj), passed=result["passed"])
        if name == "allocate":
            from jmcprobe import verify_runtime
            # Keep direct function definitions and references through the ILT
            # in separate layouts, all checked against the same COFF object.
            definitions, calls = {}, dict(thunks)
            runtime = report["debug_units"][name]["runtime"] = {}
            for group in ("exception", "bad_alloc", "deleting"):
                symbols = (module_dir / (group + ".csv")).read_bytes()
                rows = registry(symbols.decode().splitlines(), len(image))
                thunks = unit_targets(rows, targets, used)
                layout, flag = verify_runtime(image, obj, rows, thunks)
                for key, target in thunks.items():
                    if calls.setdefault(key, target) != target:
                        raise ValueError("inconsistent exception thunk destination")
                definitions.update({k: r["rva"] for k, r in rows.items() if r["kind"] == "crt"})
                result = check(image, config["base"], layout, obj)
                merge_unit(report, result, name)
                runtime[group] = dict(symbols_sha256=digest(symbols), flag=flag,
                                      destinations=thunks, passed=result["passed"])
                report["debug_units"][name]["passed"] &= result["passed"]
            if any(calls[key] != definitions[key] for key in calls.keys() & definitions.keys()):
                raise ValueError("exception thunk and implementation disagree")
    if used != set(targets):
        raise ValueError("unused incremental-link destination")
    return artifacts


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    modules = ("random", "gameobject", "tilemap", "liquid", "input", "vspace", "regex", "lang_cgs", "plang", "system",
                   "transcoder_icu", "font_ft", "composition", "graphics_dx11", "audio_xa2", "lang_squirrel3.1", "fileparser_sq")
    parser.add_argument("--module", choices=modules, default="random")
    scope = parser.add_mutually_exclusive_group()
    scope.add_argument("--include-pending", action="store_true", help="also require experimental functions to match")
    scope.add_argument("--crt-only", action="store_true", help="previous CRT-only build, without LTCG")
    parser.add_argument("--object", type=Path, help="check an existing object without building")
    parser.add_argument("--cl", type=Path)
    parser.add_argument("--wine", type=Path, default=WINE)
    parser.add_argument("--out", type=Path, help="new directory for the report and object")
    parser.add_argument("--ghidra", type=Path, help="Funcs.java listing for a local progress CSV")
    args = parser.parse_args()
    if args.ghidra and not args.out:
        parser.error("--ghidra requires --out")
    module_dir = ROOT / "matching" / args.module
    config_bytes = (module_dir / "module.toml").read_bytes()
    config = tomllib.loads(config_bytes.decode())
    driver = config.get("driver", "msvc")
    if driver not in ("msvc", "clang-cl"):
        raise ValueError("unsupported compiler driver")
    if driver != "clang-cl" and "clang_headers" in config:
        raise ValueError("clang_headers requires the clang-cl driver")
    if driver == "clang-cl":
        from clang_probe import default_compiler, validate_clang_headers
        validate_clang_headers(config)
        if config.get("ltcg") or config.get("shared_abi"):
            raise ValueError("clang-cl requires a standalone translation unit")
        if args.cl is None:
            args.cl = default_compiler(config["compiler_sha256"])
    elif args.cl is None:
        compiler = "msvc-v142-x86/cl.exe" if args.module == "random" else "random-link-tools/bin/cl.exe"
        args.cl = WORK / compiler
    image = (ROOT / config["snapshot"]).read_bytes()
    if digest(image) != config["sha256"]:
        raise ValueError("wrong snapshot SHA-256")
    meta = inspect(image)
    pe, = unpack_from("<I", image, 60)
    base, = unpack_from("<I", image, pe + 24 + 28)
    if base != config["base"] or any(s["offset"] != s["rva"] for s in meta["sections"] if s["size"]):
        raise ValueError("expected the specified mapped image layout")
    symbols = (module_dir / "symbols.csv").read_bytes()
    rows = registry(symbols.decode().splitlines(), len(image))
    if args.crt_only and "support" not in config.get("ltcg", {}):
        parser.error("no CRT-only probe for this module")
    options = config.get("ltcg", {})
    ltcg = None if args.crt_only else options or None
    private_initializers = ltcg.get("private_initializers", ()) if ltcg else ()
    private_names = {symbol for pair in private_initializer_pairs(private_initializers) for symbol in pair}
    aliases = ltcg.get("alternate_names", {}) if ltcg else {}
    for alias, target in aliases.items():
        if (not alias or "=" in alias or alias in rows
                or rows.get(target, {}).get("kind") not in CODE_KINDS):
            raise ValueError(f"invalid alternate function: {alias}")
    if ltcg and ltcg.get("registered_roots"):
        # Keep the same compilation roots for both reports. Only the set
        # checked below depends on --include-pending. No RVA enters the link.
        # Callees and literals can be verified without forcing them into
        # the link as separately reachable entries (which changes LTCG).
        via_references = ltcg.get("via_references", [])
        if any(not rows.get(key, {}).get("size") for key in via_references):
            raise ValueError("unknown or external via_references entry")
        roots = ["/INCLUDE:" + key for key, row in rows.items() if row["size"] and key not in via_references and key not in private_names]
        ltcg = dict(ltcg, link_flags=[*ltcg["link_flags"], *roots])
    pending = options.get("pending", config.get("pending", []))
    pending_crt = config.get("pending_crt", [])
    mapped = ltcg.get("map_aliases", {}) if ltcg else {}
    rows = register_mapped_aliases(rows, mapped)
    entries = select_exception_sections(config, rows, args.include_pending)
    registered = rows
    selected = select_functions(rows, pending, args.crt_only, args.include_pending,
                                options.get("additional_crt", []), pending_crt=pending_crt)
    excluded = [] if args.include_pending else [rows[k]["name"] for k in (*pending, *pending_crt)]
    rows = selected
    if driver == "msvc" and entries:
        from exception_sections import register_shared_handlers
        rows = register_shared_handlers(rows, entries)
    if args.object:
        obj = args.object.read_bytes()
        build = {"prebuilt": str(args.object)}
    else:
        names = [config["source"]]
        flags = list(config["flags"])
        if ltcg:
            names.extend(ltcg.get("sources", []))
            flags.extend(ltcg["flags"])
        # One translation unit preserves the original cross-method inlining.
        sources = {name: (module_dir / name).read_bytes() for name in names}
        if driver == "clang-cl":
            from clang_probe import compile_object as compile_clang
            obj, build = compile_clang(args.cl, sources[config["source"]], flags, config["compiler_sha256"],
                                       module_dir=module_dir, headers=config.get("clang_headers", ()))
        else:
            if "compiler_sha256" in config and digest(args.cl.read_bytes()) != config["compiler_sha256"]:
                raise ValueError("wrong compiler SHA-256")
            abi = (module_dir.parent / "avs_abi.hpp").read_bytes() if config.get("shared_abi") else None
            obj, build = compile_object(args.cl, args.wine, b"\n".join(sources.values()), flags, ltcg,
                                        module_dir=module_dir, abi_header=abi)
        build["sources"] = {name: digest(data) for name, data in sources.items()}
    link_response = build.pop("_link_response", None)
    tls = link_map = None
    # Prebuilt objects cannot establish /ALTERNATENAME link provenance.
    if ltcg and ("tls_sha256" in ltcg or mapped or (aliases and not args.object)):
        link_map = (args.object.with_name("probe.map").read_bytes() if args.object
                    else build.pop("_link_map"))
    if mapped:
        build.update(map_sha256=digest(link_map), mapped_addresses=verify_alternate_map(link_map, mapped))
        verify_mapped_bodies(obj, rows, mapped, entries)
    if ltcg and "tls_sha256" in ltcg:
        from tlsprobe import verify_map
        tls = verify_map(link_map, image, base, registered)
        build.update(map_sha256=digest(link_map), tls_layout=tls)
    if "jmc_thunks" in config:
        from jmcprobe import verify
        rows, build["jmc"] = verify(image, obj, rows, config["jmc_thunks"])
    layouts = {}
    if "clang_units" in config:
        layouts = split_clang_units(config, rows)
        rows = layouts.pop("model")
    scope_name = "crt-only" if args.crt_only else "crt-and-plugin"
    if not any(row["kind"] == "crt" for row in rows.values()):
        scope_name = "plugin-only"
    report = dict(kind="mapped-function-comparison", module=args.module, snapshot=config["snapshot"],
                  scope=scope_name,
                  selection=selection_mode(args.crt_only, args.include_pending),
                  excluded_pending=excluded, config_sha256=digest(config_bytes),
                  snapshot_sha256=digest(image), symbols_sha256=digest(symbols),
                  object_sha256=digest(obj), build=build,
                  **check(image, base, rows, obj, folded_functions=config.get("folded_functions"),
                          alternate_names=aliases, tls=tls, mapped_bodies=mapped,
                          exception_owners={entry["owner"] for entry in entries} if driver == "msvc" else None,
                          private_initializers=private_initializers))
    if driver == "clang-cl":
        from clang_eh import attach
        attach(image, config, registered, rows, obj, "model", report, report)
    elif entries:
        from exception_sections import check_exceptions
        # Include all registered extents in the handler overlap check, even when
        # the function body is excluded from the current score.
        eh = check_exceptions(image, base, registered, obj, entries,
                              config.get("folded_functions", {}), private_initializers=private_initializers)
        report["exception_sections"] = eh
        report["passed"] = report["passed"] and eh["passed"]
    extra_objects = {}
    if layouts:
        extra_objects = compare_clang_units(args, config, module_dir, image, layouts, report, registered=registered)
    if driver == "clang-cl" and len(report.get("exception_sections", {}).get("results", [])) != 2 * len(entries):
        raise ValueError("incomplete clang EH ownership")
    if "debug_units" in config:
        extra_objects = compare_debug_units(args, config, module_dir, image, obj, report)
    if args.ghidra:
        listing = args.ghidra.read_bytes()
        table = progress(listing.decode().splitlines(), base, report["results"])
        report["progress"] = dict(listing_sha256=digest(listing), entries=len(table),
                                  ghidra_entries=sum(bool(row[1]) for row in table))
    output = json.dumps(report, indent=2, ensure_ascii=False)
    if args.out:
        args.out.mkdir(parents=True, exist_ok=False)
        if args.ghidra:
            with (args.out / "progress.csv").open("x", newline="") as fh:
                writer = csv.writer(fh)
                writer.writerow(["rva", "ghidra_name", "body_count", "model", "length", "status"])
                writer.writerows(table)
        (args.out / ("model.iobj" if ltcg else "model.obj")).write_bytes(obj)
        for filename, data in extra_objects.items():
            (args.out / filename).write_bytes(data)
        if link_map is not None:
            (args.out / "probe.map").write_bytes(link_map)
        if link_response is not None:
            (args.out / "probe.rsp").write_bytes(link_response)
        (args.out / "report.json").write_text(output + "\n")
    print(output)
    return 0 if report["passed"] else 1


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, KeyError, subprocess.SubprocessError) as error:
        print(f"function comparison failed: {error}", file=sys.stderr)
        sys.exit(2)
