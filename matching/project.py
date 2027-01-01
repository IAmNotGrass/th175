#!/usr/bin/env python3
"""Read-only PE32 build diagnostics. No loading, rewriting or masking bytes."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import re
from struct import unpack_from
import sys
import tomllib

ROOT = Path(__file__).resolve().parents[1]
CONFIG = Path(__file__).with_name("project.toml")


def inspect(data):
    """Report physical PE extents, including bytes after the last section."""
    if len(data) < 64 or data[:2] != b"MZ":
        raise ValueError("missing DOS header")
    pe, = unpack_from("<I", data, 60)
    opt = pe + 24
    if pe < 64 or opt > len(data) or data[pe:pe + 4] != b"PE\0\0":
        raise ValueError("invalid PE header")
    machine, count = unpack_from("<HH", data, pe + 4)
    opt_size, = unpack_from("<H", data, pe + 20)
    table = opt + opt_size
    table_end = table + count * 40
    if machine != 0x14c or not 1 <= count <= 96:
        raise ValueError("expected i386 PE with 1..96 sections")
    if opt_size < 96 or table_end > len(data) or data[opt:opt + 2] != b"\x0b\x01":
        raise ValueError("invalid PE32 optional header or section table")
    headers, = unpack_from("<I", data, opt + 60)
    if not table_end <= headers <= len(data):
        raise ValueError("invalid header size")
    sections = []
    for pos in range(table, table_end, 40):
        name = data[pos:pos + 8].split(b"\0")[0].decode("ascii", "backslashreplace")
        virtual, rva, size, offset = unpack_from("<IIII", data, pos + 8)
        flags, = unpack_from("<I", data, pos + 36)
        if size and (offset < headers or offset + size > len(data)):
            raise ValueError(f"invalid raw section extent: {name!r}")
        sections.append(dict(name=name, offset=offset, size=size, rva=rva,
                             virtual_size=virtual, executable=bool(flags & 0x20000000)))
    end = headers
    for sec in sorted(sections, key=lambda s: s["offset"]):
        if not sec["size"]:
            continue
        if sec["offset"] < end:
            raise ValueError("overlapping PE sections")
        end = sec["offset"] + sec["size"]
    return dict(size=len(data), sha256=sha256(data).hexdigest(),
                linker=f"{data[opt+2]}.{data[opt+3]}", header_size=headers,
                sections=sections, trailing_offset=end, trailing_size=len(data) - end)


def describe(path):
    data = path.read_bytes()
    try:
        return data, inspect(data)
    except ValueError as error:
        raise ValueError(f"{path}: {error}") from error


def reference(path, spec):
    data, info = describe(path)
    if info["size"] != spec["size"] or info["sha256"] != spec["sha256"]:
        raise ValueError(f"reference differs from pinned build {spec['steam_build']}: {path}")
    return data, info


def inventory(directory, names):
    """Account for missing and ambiguous snapshots without counting either as work."""
    if not names or len(names) != len(set(names)):
        raise ValueError("snapshot names must be nonempty and unique")
    found = {}
    for path in sorted(directory.iterdir()):
        match = re.fullmatch(r"[0-9a-fA-F]{8}_(.+\.(?:exe|avs))", path.name)
        if not match or not path.is_file():
            continue
        name = match[1]
        if name in found:
            raise ValueError(f"ambiguous snapshot: {name}")
        _, info = describe(path)
        found[name] = dict(file=path.name, **info)
    missing = sorted(set(names) - found.keys())
    extra = sorted(found.keys() - set(names))
    return dict(kind="mapped-diagnostics", complete=not missing and not extra,
                missing=missing, extra=extra, images=found)


def snapshot_comparison(directory, prior, names):
    """Group whole-file differences without treating a header change as equality."""
    current, previous = (inventory(d, names) for d in (directory, prior))
    left, right = current["images"], previous["images"]
    same, headers_only, changed = [], {}, []
    for name in sorted(left.keys() & right.keys()):
        a, b = left[name], right[name]
        if a["sha256"] == b["sha256"]:
            same.append(name)
            continue
        x = (directory / a["file"]).read_bytes()
        y = (prior / b["file"]).read_bytes()
        if sha256(x).hexdigest() != a["sha256"] or sha256(y).hexdigest() != b["sha256"]:
            raise ValueError(f"snapshot changed during comparison: {name}")
        n = a["header_size"]
        if n == b["header_size"] and x[n:] == y[n:]:
            headers_only[name] = sum(i != j for i, j in zip(x[:n], y[:n]))
        else:
            changed.append(name)
    equal = current["complete"] and previous["complete"] and len(same) == len(names)
    return dict(kind="snapshot-comparison", identical=equal, same=same,
                header_only_bytes=headers_only, other_changes=changed,
                current_missing=current["missing"], prior_missing=previous["missing"],
                current_extra=current["extra"], prior_extra=previous["extra"])


def location(info, offset):
    if offset >= info["size"]:
        return "EOF"
    if offset < info["header_size"]:
        return "headers"
    for sec in info["sections"]:
        delta = offset - sec["offset"]
        if 0 <= delta < sec["size"]:
            return f"{sec['name']}+0x{delta:x}"
    return "trailing" if offset >= info["trailing_offset"] else "gap"


def difference(a, b):
    if a == b:
        return None
    return next((i for i, (x, y) in enumerate(zip(a, b)) if x != y), min(len(a), len(b)))


def compare(a, b):
    """Whole-file equality is independent of section diagnostics."""
    left, right = inspect(a), inspect(b)
    first = difference(a, b)
    result = dict(identical=first is None, first_offset=first,
                  reference_sha256=left["sha256"], candidate_sha256=right["sha256"],
                  reference_size=len(a), candidate_size=len(b))
    if first is not None:
        result.update(reference_region=location(left, first), candidate_region=location(right, first))
    sections = []
    for index, sec in enumerate(left["sections"]):
        other = right["sections"][index] if index < len(right["sections"]) else None
        row = dict(index=index, name=sec["name"])
        if not other or other["name"] != sec["name"]:
            row["status"] = "missing-or-reordered"
        else:
            x, y = sec["offset"], other["offset"]
            d = difference(a[x:x + sec["size"]], b[y:y + other["size"]])
            row.update(status="same-raw" if d is None else "different-raw",
                       first_relative_offset=d, same_layout=sec == other)
        sections.append(row)
    result["sections"] = sections
    result["candidate_section_count"] = len(right["sections"])
    return result


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="cmd", required=True)
    for action in ("verify", "check-exe"):
        part = sub.add_parser(action)
        part.add_argument("--original", type=Path)
        if action == "check-exe":
            part.add_argument("candidate", type=Path)
    part = sub.add_parser("inventory")
    part.add_argument("--directory", type=Path)
    part.add_argument("--prior", type=Path, help="compare a second snapshot directory")
    part = sub.add_parser("compare")
    part.add_argument("left", type=Path)
    part.add_argument("right", type=Path)
    args = parser.parse_args(argv)
    if args.cmd != "compare":
        with CONFIG.open("rb") as fh:
            config = tomllib.load(fh)
        spec = config["reference"]
    if args.cmd == "inventory":
        if args.directory is None:
            args.directory = ROOT / config["snapshots"]["directory"]
        names = config["snapshots"]["names"]
        if args.prior is None:
            result = inventory(args.directory, names)
            passed = result["complete"]
        else:
            result = snapshot_comparison(args.directory, args.prior, names)
            passed = result["identical"]
    elif args.cmd == "compare":
        result = dict(kind="unverified-pair", **compare(args.left.read_bytes(), args.right.read_bytes()))
        passed = result["identical"]
    else:
        if args.original is None:
            args.original = Path(spec["path"]).expanduser()
        data, info = reference(args.original, spec)
        if args.cmd == "verify":
            result = dict(kind="reference", steam_build=spec["steam_build"], **info)
            passed = True
        else:
            if args.original.samefile(args.candidate):
                raise ValueError("candidate and reference must be distinct files")
            result = dict(kind="whole-file", **compare(data, args.candidate.read_bytes()))
            passed = result["identical"]
    print(json.dumps(result, indent=2))
    return 0 if passed else 1


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError) as error:
        print(f"invalid input: {error}", file=sys.stderr)
        sys.exit(2)
