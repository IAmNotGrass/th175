"""Compile an independent i386 PE twice, then change one source constant."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
from project import compare


def commands(source, value):
    return [
        ["clang", "--target=i686-pc-windows-msvc", "-O2", "-ffreestanding",
         "-fno-stack-protector", "-mno-incremental-linker-compatible",
         f"-DVALUE={value}", "-c", str(source), "-o", "fixture.obj"],
        ["ld", "-m", "i386pe", "--no-insert-timestamp", "--entry", "_entry",
         "--subsystem", "console", "-o", "fixture.exe", "fixture.obj"],
    ]


def build(directory, value):
    directory.mkdir()
    source = Path(__file__).with_name("fixture.c").resolve()
    for args in commands(source, value):
        subprocess.run(args, cwd=directory, check=True, timeout=60)
    return (directory / "fixture.exe").read_bytes()


def main():
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        first = build(root / "one", 17)
        repeat = compare(first, build(root / "two", 17))
        changed = compare(first, build(root / "three", 18))
    text = [s for s in changed["sections"] if s["name"] == ".text"]
    if not repeat["identical"] or changed["identical"] or not any(
            s["status"] == "different-raw" for s in text):
        sys.exit("unexpected result from independent fixture builds")
    print(json.dumps(dict(kind="synthetic-only", repeated_sha256=repeat["reference_sha256"],
                          changed_sha256=changed["candidate_sha256"], text=text), indent=2))


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
