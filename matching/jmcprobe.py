"""Validate the local MSVC /JMC flag and the mapped incremental-link thunks."""
from contextlib import contextmanager
from pathlib import Path
import re
from struct import unpack_from
from tempfile import TemporaryDirectory

from coff import read_object
from pe_abi import abi
from project import inspect


@contextmanager
def debug_directory(work):
    # /ZI embeds the source directory in debug records and the local flag name.
    # Refuse an occupied directory. Only clean up the directory we created.
    with TemporaryDirectory(dir=work) as staging:
        directory = work / "fileparser-sq-debug"
        directory.mkdir()
        try:
            yield directory
        finally:
            directory.rename(Path(staging) / "finished")


def destination(image, rva):
    if not 0 <= rva <= len(image) - 5 or image[rva] != 0xe9:
        raise ValueError("invalid incremental-link thunk")
    target = rva + 5 + unpack_from("<i", image, rva + 1)[0]
    if not 0 <= target < len(image):
        raise ValueError("invalid incremental-link destination")
    return target


def bind_flag(obj, rows, image, bounds, *, exception_header=False):
    flags = []
    if exception_header:
        sections, _ = read_object(obj, jmc_flags=flags, jmc_size=2)
        if len(flags) != 2 or not re.fullmatch(r"__[0-9A-F]{8}_vcruntime_exception@h", flags[0]):
            raise ValueError("wrong /JMC exception header flag")
        flags.pop(0)
    else:
        sections, _ = read_object(obj, jmc_flags=flags)
    if len(flags) != 1 or not re.fullmatch(r"__[0-9A-F]{8}_model@cpp", flags[0]):
        raise ValueError("expected one model.cpp /JMC flag")
    flag, = flags
    layout = rows.copy()
    marker = layout.pop("jmc_flag")
    rva = marker["rva"]
    if (marker["kind"] != "external" or flag in layout or not bounds[0] <= rva < bounds[1]
            or image[rva:rva + 1] != b"\x01"):
        raise ValueError("invalid mapped /JMC flag")
    layout[flag] = dict(marker, symbol=flag)
    for symbol, row in rows.items():
        if row["kind"] not in ("plugin", "crt") or symbol == "__JustMyCode_Default":
            continue
        refs = sections[symbol][1]
        if refs and refs[0][1:] == ("___security_cookie", 6):
            tail = [r[1:] for r in refs if isinstance(r[1], str)][-2:]
            if tail != [("@__security_check_cookie@4", 20), ("__RTC_CheckEsp", 20)]:
                raise ValueError("missing cookie check")
            refs = refs[1:]
        if [(name, kind) for _, name, kind in refs[:2]] != [
                (flag, 6), ("@__CheckForDebuggerJustMyCode@4", 20)]:
            raise ValueError("wrong /JMC flag or debugger call")
    return layout, flag


def verify(image, obj, rows, targets, *, exports=True, exception_header=False):
    sections = {s["name"]: s for s in inspect(image)["sections"]}
    start = sections[".msvcjmc"]["rva"]
    end = start + sections[".msvcjmc"]["virtual_size"]
    layout, flag = bind_flag(obj, rows, image, (start, end), exception_header=exception_header)
    exports = abi(image)["exports"] if exports else None
    plugins = {row["name"]: row["rva"] for row in rows.values() if row["kind"] == "plugin"}
    if exports is not None and (len(exports) != len(plugins)
            or {e["name"]: destination(image, e["rva"]) for e in exports} != plugins):
        raise ValueError("wrong export destination")
    verify_thunks(image, sections, rows, targets)
    return layout, dict(flag=flag, flag_rva=rows["jmc_flag"]["rva"], exports=exports,
                        destinations=targets)


def verify_thunks(image, sections, rows, targets):
    text = sections[".text"]
    required = {k for k, r in rows.items() if r["kind"] == "external" and
                text["rva"] <= r["rva"] < text["rva"] + text["virtual_size"]}
    if required != set(targets):
        raise ValueError("missing incremental-link destination")
    for key, target in targets.items():
        if (not text["rva"] <= target < text["rva"] + text["virtual_size"]
                or rows[key]["kind"] != "external"
                or destination(image, rows[key]["rva"]) != target):
            raise ValueError(f"wrong thunk destination: {key}")


# These four implicit members do not have a source-level debugger check.
IMPLICIT_MEMBERS = {
    "??0bad_alloc@std@@QAE@ABV01@@Z", "??1bad_alloc@std@@UAE@XZ",
    "??_Gbad_alloc@std@@UAEPAXI@Z", "??_Gexception@std@@UAEPAXI@Z",
}


def verify_runtime(image, obj, rows, targets):
    sections = {s["name"]: s for s in inspect(image)["sections"]}
    verify_thunks(image, sections, rows, targets)
    flags = []
    bodies, _ = read_object(obj, jmc_flags=flags, jmc_size=2)
    if (len(flags) != 2 or not re.fullmatch(r"__[0-9A-F]{8}_vcruntime_exception@h", flags[0])
            or not re.fullmatch(r"__[0-9A-F]{8}_model@cpp", flags[1])):
        raise ValueError("wrong exception unit debugger flags")
    flag = flags[0]
    layout = rows.copy()
    marker = layout.pop("exception_flag", None)
    need_flag = False
    for symbol, row in rows.items():
        if row["kind"] != "crt":
            continue
        refs = [(key, kind) for _, key, kind in bodies[symbol][1]]
        if not refs or refs[-1] != ("__RTC_CheckEsp", 20):
            raise ValueError("missing exception runtime stack check")
        if symbol in IMPLICIT_MEMBERS:
            if any(key in flags or key == "@__CheckForDebuggerJustMyCode@4" for key, _ in refs):
                raise ValueError("unexpected implicit member debugger check")
        else:
            need_flag = True
            if refs[:2] != [(flag, 6), ("@__CheckForDebuggerJustMyCode@4", 20)]:
                raise ValueError("wrong exception header debugger check")
    if need_flag != (marker is not None):
        raise ValueError("inconsistent exception flag registration")
    if marker is None:
        return layout, None
    section = sections[".msvcjmc"]
    rva = marker["rva"]
    if (marker["kind"] != "external" or flag in layout or image[rva:rva + 1] != b"\x01"
            or not section["rva"] <= rva < section["rva"] + section["virtual_size"]):
        raise ValueError("invalid mapped exception flag")
    layout[flag] = dict(marker, symbol=flag)
    return layout, dict(name=flag, rva=rva)


def unit_targets(rows, targets, used):
    result = {}
    for name, row in rows.items():
        if row["kind"] == "external" and row["rva"] in targets:
            result[name] = targets[row["rva"]]
            used.add(row["rva"])
    return result


def merge_unit(report, result, name):
    """Require disjoint complete contributions, even when a comparison fails."""
    if not any(r["kind"] in ("plugin", "crt") for r in result["results"]):
        raise ValueError("empty debug unit")
    combined = report["results"] + [dict(r, unit=name) for r in result["results"]]
    combined.sort(key=lambda r: int(r["rva"], 16))
    end = 0
    for row in combined:
        start = int(row["rva"], 16)
        if start < end:
            raise ValueError("overlapping debug units")
        end = start + row["size"]
    report["results"] = combined
    report["passed"] = report["passed"] and result["passed"]
    for key in ("literal_bytes", "vtable_bytes", "plugin_functions", "plugin_bytes",
                "crt_functions", "crt_bytes"):
        report[key] += result[key]
