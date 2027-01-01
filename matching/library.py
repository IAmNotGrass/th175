"""Cross-check selected static CRT library members independently of the C++ model."""
import argparse
import json
from pathlib import Path, PureWindowsPath
import subprocess
import sys
import tomllib

sys.path.insert(0, str(Path(__file__).resolve().parent))
from functions import MODULE, ROOT, WORK, check, digest, registry


def unique_member(listing, name):
    matches = [line for line in listing.splitlines() if PureWindowsPath(line).name == name]
    if len(matches) != 1:
        raise ValueError(f"expected one archive member named {name}, got {len(matches)}")
    return matches[0]


def open_archive(directory, name, expected):
    path = (directory / name).resolve(strict=True)
    if digest(path.read_bytes()) != expected:
        raise ValueError(f"wrong library SHA-256: {path}")
    listing = subprocess.check_output(["llvm-ar", "t", path], text=True, timeout=30)
    return path, listing


def read_member(path, listing, spec):
    member = unique_member(listing, spec["member"])
    data = subprocess.check_output(["llvm-ar", "p", path, member], timeout=30)
    if digest(data) != spec["member_sha256"]:
        raise ValueError(f"wrong member SHA-256: {member}")
    return data


def library_layout(rows, objects, addresses, extent):
    layout = dict(rows)
    for name, address in addresses.items():
        if not name or name in rows or not 0 <= address < extent:
            raise ValueError(f"invalid library address: {name}")
        layout[name] = dict(name=name, rva=address, size=0, kind="external")
    seen = set()
    for spec in objects:
        if not spec["functions"]:
            raise ValueError("empty member selection")
        for name, size in spec["functions"].items():
            row = layout[name]
            if (name in seen or row["kind"] not in {"external", "crt"}
                    or size <= 0 or row["size"] not in (0, size)):
                raise ValueError(f"invalid library function: {name}")
            layout[name] = dict(row, kind="crt", size=size)
            seen.add(name)
    end = 0
    for row in sorted(layout.values(), key=lambda r: r["rva"]):
        start = row["rva"]
        if start < end or start + row["size"] > extent:
            raise ValueError(f"invalid or overlapping library range: {row['name']}")
        end = start + max(row["size"], 1)
    return layout


def select_member(layout, functions):
    return {name: row if name in functions else dict(row, size=0, kind="external")
            for name, row in layout.items()}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--lib-dir", type=Path, default=WORK / "random-mt-checks")
    args = parser.parse_args()
    config = tomllib.loads((MODULE / "module.toml").read_text())
    image = (ROOT / config["snapshot"]).read_bytes()
    if digest(image) != config["sha256"]:
        raise ValueError("wrong snapshot SHA-256")
    symbols = (MODULE / "symbols.csv").read_bytes()
    rows = registry(symbols.decode().splitlines(), len(image))
    manifest = (MODULE / "libraries.toml").read_bytes()
    libraries = tomllib.loads(manifest.decode())
    layout = library_layout(rows, libraries["objects"], libraries["addresses"], len(image))
    archives = {name: open_archive(args.lib_dir, name, sha)
                for name, sha in libraries["libraries"].items()}
    reports = []
    for spec in libraries["objects"]:
        member = read_member(*archives[spec["library"]], spec)
        selected = select_member(layout, spec["functions"])
        comparison = check(image, config["base"], selected, member, include_static=True)
        reports.append(dict(library=spec["library"], library_sha256=libraries["libraries"][spec["library"]],
                            member=spec["member"], member_sha256=digest(member),
                            passed=comparison["passed"], results=comparison["results"]))
    passed = bool(reports) and all(r["passed"] for r in reports)
    matches = [r for obj in reports for r in obj["results"] if r["identical"]]
    print(json.dumps(dict(functions=len(matches), matched_bytes=sum(r["size"] for r in matches),
                          relocations=sum(len(r["relocations"]) for r in matches),
                          kind="static-library-comparison", passed=passed,
                          symbols_sha256=digest(symbols), manifest_sha256=digest(manifest),
                          snapshot_sha256=digest(image), objects=reports), indent=2))
    return 0 if passed else 1


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, KeyError, subprocess.SubprocessError) as error:
        print(f"library comparison failed: {error}", file=sys.stderr)
        sys.exit(2)
