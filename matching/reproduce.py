"""Two clean builds per control, compared without executing any produced file."""
import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import tempfile
import tomllib

sys.path.insert(0, str(Path(__file__).resolve().parent))
from project import ROOT, compare, difference
from smoke import commands as pe_commands

CONTROLS = Path(__file__).with_name("controls.toml")
ENV = {"PATH": os.defpath, "LC_ALL": "C", "TZ": "UTC"}


def digest(data):
    return sha256(data).hexdigest()


def query(*args):
    return subprocess.check_output(args, text=True, env=ENV, timeout=30).strip()


def describe_tool(name):
    path = shutil.which(name, path=ENV["PATH"])
    if not path:
        raise ValueError(f"missing build tool: {name}")
    return dict(path=path, version=query(path, "--version").splitlines()[0],
                sha256=digest(Path(path).read_bytes()))


def verdict(a, b, expected, ref=None):
    first = difference(a, b)
    pinned = digest(a) == expected
    original = None if ref is None else difference(ref, a)
    return dict(passed=first is None and pinned and original is None,
                repeated=first is None, matches_pin=pinned, repeat_offset=first,
                reference_offset=original, reference_checked=ref is not None,
                outputs=[dict(size=len(x), sha256=digest(x)) for x in (a, b)])


def build_once(folder, source, content, commands, output):
    folder.mkdir()
    (folder / source).write_bytes(content)
    for args in commands:
        subprocess.run(args, cwd=folder, env=ENV, check=True, timeout=60,
                       stdout=sys.stderr)
    return (folder / output).read_bytes()


def build_control(name, spec, references):
    source = Path(spec["path"])
    content = (ROOT / source).read_bytes()
    ref = None
    if spec["format"] == "pe":
        commands = pe_commands(source.name, 17)
        output = "fixture.exe"
        tools = ["clang", "ld"]
        dependencies = {"runtime": "freestanding"}
    elif spec["format"] == "elf":
        ref = (references / name).read_bytes()
        if digest(ref) != spec["sha256"]:
            raise ValueError(f"{name}: historical reference digest changed")
        flags = shlex.split(query("pkg-config", "--cflags", "--libs", "libpng"))
        output = name
        commands = [["cc", "-O2", "-o", output, source.name, *flags]]
        tools = ["cc", "ld", "pkg-config"]
        dependencies = {"libpng": query("pkg-config", "--modversion", "libpng"),
                        "target": query("cc", "-dumpmachine")}
    else:
        raise ValueError("unrecognized control type")
    record = dict(source=source.as_posix(), source_sha256=digest(content),
                  expected_sha256=spec["sha256"], commands=commands,
                  tools={tool: describe_tool(tool) for tool in tools},
                  dependencies=dependencies)
    with tempfile.TemporaryDirectory() as temp:
        a, b = [build_once(Path(temp) / run, source.name, content, commands, output)
                for run in ("first", "second")]
    record.update(verdict(a, b, spec["sha256"], ref))
    if spec["format"] == "pe":
        record["pe_repeat"] = compare(a, b)
    return record


def run(controls, references):
    if not controls:
        raise ValueError("empty control list")
    results = {}
    for name, spec in controls.items():
        try:
            results[name] = build_control(name, spec, references)
        except (OSError, ValueError, subprocess.SubprocessError) as error:
            results[name] = dict(passed=False, error=str(error))
    return dict(kind="build-controls-only", environment=ENV,
                passed=all(item["passed"] for item in results.values()), results=results)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--controls", type=Path, default=CONTROLS,
                        help="control configuration (supply a local synthetic fixture for offline use)")
    parser.add_argument("--only", help="select one name from the control configuration")
    parser.add_argument("--references", type=Path, default=ROOT / "work")
    args = parser.parse_args(argv)
    try:
        with args.controls.open("rb") as fh:
            controls = tomllib.load(fh)
    except (OSError, tomllib.TOMLDecodeError) as error:
        parser.error(f"cannot read control configuration: {error}")
    if args.only:
        if args.only not in controls:
            parser.error(f"unknown control: {args.only}")
        controls = {args.only: controls[args.only]}
    report = run(controls, args.references)
    print(json.dumps(report, indent=2))
    return 0 if report["passed"] else 1


if __name__ == "__main__":
    sys.exit(main())
