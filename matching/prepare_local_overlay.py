"""Prepare a verified, source-only matching overlay in a new local directory."""
import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import shutil
import stat

SOURCE_SUFFIXES = {".cpp", ".hpp", ".c", ".py"}
SHA1 = re.compile(r"[0-9a-f]{40}")
DEFAULT_COUNT = None


def git_blob_sha1(data):
    return hashlib.sha1(b"blob " + str(len(data)).encode("ascii") + b"\x00" + data).hexdigest()


def _unique_object(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError("duplicate manifest key")
        result[key] = value
    return result


def checked_path(path, kind, missing_ok=False):
    # Never resolve a symlink into a seemingly ordinary path.
    path = Path(os.path.abspath(path))
    for parent in reversed(path.parents):
        try:
            mode = parent.lstat().st_mode
        except FileNotFoundError:
            if missing_ok:
                return None
            raise
        if not stat.S_ISDIR(mode):
            raise ValueError("non-directory or symlink in path")
    try:
        mode = path.lstat().st_mode
    except FileNotFoundError:
        if missing_ok:
            return None
        raise
    if not kind(mode):
        raise ValueError("unexpected filesystem object type or symlink")
    return path


def load_manifest(manifest_path, expected_count=DEFAULT_COUNT):
    manifest_path = checked_path(manifest_path, stat.S_ISREG)
    with manifest_path.open("r", encoding="utf-8") as stream:
        raw = json.load(stream, object_pairs_hook=_unique_object)
    if (not isinstance(raw, dict) or set(raw) != {
        "base_public_commit", "files", "random_registration_header"
    } or not isinstance(raw["base_public_commit"], str) or
        not SHA1.fullmatch(raw["base_public_commit"]) or
        type(raw["random_registration_header"]) is not bool or
        not isinstance(raw["files"], list) or not raw["files"]):
        raise ValueError("invalid manifest structure or metadata")
    rows = raw["files"]
    if expected_count is not None and (expected_count <= 0 or len(rows) != expected_count):
        raise ValueError("unexpected manifest entry count")
    result = {}
    folded = set()
    for row in rows:
        if not isinstance(row, dict) or set(row) != {"path", "blob"}:
            raise ValueError("invalid manifest row")
        name, digest = row["path"], row["blob"]
        if not isinstance(name, str) or not isinstance(digest, str) or not SHA1.fullmatch(digest):
            raise ValueError("invalid manifest entry or digest")
        parts = name.split("/")
        p = PurePosixPath(name)
        if (len(parts) < 2 or parts[0] != "matching" or
                any(not re.fullmatch(r"[A-Za-z0-9_][A-Za-z0-9_.-]*", part) for part in parts) or
                p.suffix not in SOURCE_SUFFIXES):
            raise ValueError("manifest path is not allowed")
        if name.casefold() in folded:
            raise ValueError("duplicate or case-colliding manifest path")
        folded.add(name.casefold())
        result[name] = digest
    for name in result:
        parent = PurePosixPath(name).parent
        while parent != PurePosixPath("."):
            if str(parent).casefold() in folded:
                raise ValueError("manifest file is also a parent directory")
            parent = parent.parent
    return result


def _candidate(root, name):
    path = checked_path(root.joinpath(*name.split("/")), stat.S_ISREG, missing_ok=True)
    if path is None:
        return None
    # Refuse symlinks again when opening the final component. The source roots
    # must be stationary/read-only during one invocation.
    fd = os.open(path, os.O_RDONLY | getattr(os, "O_NOFOLLOW", 0) | getattr(os, "O_NONBLOCK", 0))
    try:
        if not stat.S_ISREG(os.fstat(fd).st_mode):
            raise ValueError("source changed to non-regular file")
        with os.fdopen(fd, "rb") as stream:
            fd = None
            return stream.read()
    finally:
        if fd is not None:
            os.close(fd)


def prepare_overlay(local_root, public_root, manifest_path, destination, expected_count=DEFAULT_COUNT):
    local_root = checked_path(local_root, stat.S_ISDIR)
    public_root = checked_path(public_root, stat.S_ISDIR)
    destination = Path(os.path.abspath(destination))
    checked_path(destination.parent, stat.S_ISDIR)
    if (local_root == public_root or local_root in public_root.parents or
        public_root in local_root.parents) or any(
        root == destination or root in destination.parents or
        destination in root.parents for root in (local_root, public_root)
    ):
        raise ValueError("destination must be outside both source roots")
    if os.path.lexists(destination):
        raise FileExistsError("destination already exists")
    manifest = load_manifest(manifest_path, expected_count)
    data = {}
    fallback_count = 0
    for name, digest in sorted(manifest.items()):
        chosen = _candidate(local_root, name)
        if chosen is None or git_blob_sha1(chosen) != digest:
            chosen = _candidate(public_root, name)
            if chosen is None or git_blob_sha1(chosen) != digest:
                raise ValueError("no verified bytes for a manifest entry")
            fallback_count += 1
        data[name] = chosen
    # Establish path ownership exclusively, then remove only our own new tree
    # if an I/O error occurs. All input bytes are validated before any output.
    destination.mkdir(mode=0o700)
    try:
        for name, content in data.items():
            path = destination.joinpath(*name.split("/"))
            path.parent.mkdir(parents=True, exist_ok=True, mode=0o700)
            with path.open("xb") as stream:
                stream.write(content)
        for name, digest in manifest.items():
            actual = _candidate(destination, name)
            if actual is None or git_blob_sha1(actual) != digest:
                raise ValueError("destination verification failed")
    except BaseException:
        shutil.rmtree(destination)
        raise
    return {"verified": len(data), "from_public": fallback_count,
            "from_local": len(data) - fallback_count}


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--local-root", required=True)
    parser.add_argument("--public-root", required=True)
    parser.add_argument("--manifest", required=True)
    parser.add_argument("--destination", required=True)
    parser.add_argument("--expected-count", type=int, default=DEFAULT_COUNT)
    args = parser.parse_args(argv)
    try:
        result = prepare_overlay(args.local_root, args.public_root, args.manifest,
                                 args.destination, args.expected_count)
    except (OSError, ValueError) as error:
        parser.exit(1, "source overlay failed: " + type(error).__name__ + "\n")
    print(json.dumps(result, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
