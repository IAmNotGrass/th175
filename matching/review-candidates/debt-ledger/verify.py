#!/usr/bin/env python3
"""Read-only local marker-presence linter. It does not attest public Git state or completion."""
import argparse
from collections import Counter
import json
from pathlib import Path, PurePosixPath
import re
import sys

CATEGORIES = {
    "probe_provider_unresolved", "modeled_pending", "type_clarification",
    "abi_representation", "test_probe", "layout_unknown", "layout_clarification",
    "resource_placeholder", "third_party_provider", "source_organization",
    "external_abi", "build_boundary", "external_provider",
}
STATUSES = {"open", "pending", "verified_candidate", "boundary_documented", "closed"}
ID = re.compile(r"[a-z0-9]+(?:[.-][a-z0-9]+)+")
REF = re.compile(r"[0-9a-f]{40}")
FIELDS = ("anchors", "evidence", "closure_evidence")


def must(ok, message):
    if not ok:
        raise ValueError(message)


def nonempty(value):
    return isinstance(value, str) and bool(value.strip())


def read_json(path):
    return json.loads(path.read_text(encoding="utf-8"))


def entries(doc, *, ids_only=False):
    must(isinstance(doc, dict) and doc.get("schema_version") == 1, "invalid schema version")
    if not ids_only:
        must(nonempty(doc.get("scope")), "missing coverage qualification")
        stated_ref = doc.get("audited_public_ref")
        must(nonempty(stated_ref) and REF.fullmatch(stated_ref),
             "missing or malformed recorded audit ref (syntax only)")
    out = doc.get("items")
    must(isinstance(out, list) and out, "missing nonempty items")
    by_id = {}
    for item in out:
        must(isinstance(item, dict), "item must be an object")
        key = item.get("id")
        must(nonempty(key) and ID.fullmatch(key), f"invalid stable ID: {key!r}")
        must(key not in by_id, f"duplicate stable ID: {key}")
        if not ids_only:
            category, status = item.get("category"), item.get("status")
            must(nonempty(category) and category in CATEGORIES, f"{key}: unknown category")
            must(nonempty(status) and status in STATUSES, f"{key}: unknown status")
            for field in ("ownership", "summary", "closure"):
                must(nonempty(item.get(field)), f"{key}: missing {field}")
        by_id[key] = item
    return by_id


def marker_list(item, field, required):
    key = item["id"]
    records = item.get(field, [])
    must(isinstance(records, list), f"{key}: {field} must be a list")
    must(not required or bool(records), f"{key}: missing {field}")
    seen = set()
    for record in records:
        must(isinstance(record, dict) and nonempty(record.get("path"))
             and nonempty(record.get("contains")), f"{key}: malformed marker in {field}")
        marker = (record["path"], record["contains"])
        must(marker not in seen, f"{key}: duplicate marker in {field}: {marker[0]}")
        seen.add(marker)
    return seen


def read_referenced_file(root, path):
    rel = PurePosixPath(path)
    must(not rel.is_absolute() and rel.parts and rel.as_posix() == path
         and ".." not in rel.parts and rel.parts[0] != ".git",
         f"not a repository-relative path: {path}")
    full = (root / Path(*rel.parts)).resolve()
    try:
        full.relative_to(root)
    except ValueError:
        raise ValueError(f"path escapes repository: {path}") from None
    must(full.is_file(), f"missing referenced local file: {path}")
    return full.read_text(encoding="utf-8")


def verify(doc, root, previous=None):
    current = entries(doc)
    if previous is not None:
        before = entries(previous, ids_only=True)
        missing = sorted(before.keys() - current.keys())
        must(not missing, "stable IDs removed relative to supplied ledger: " + ", ".join(missing))
    cache = {}
    checks = 0
    for key, item in current.items():
        marker_sets = {}
        for field in FIELDS:
            required = field in ("anchors", "evidence") or item["status"] == "closed"
            marker_sets[field] = marker_list(item, field, required)
            for path, marker in sorted(marker_sets[field]):
                if path not in cache:
                    cache[path] = read_referenced_file(root, path)
                must(marker in cache[path], f"{key}: {field} marker missing in {path}")
                checks += 1
        if item["status"] == "closed":
            closure = marker_sets["closure_evidence"]
            must(bool(closure - marker_sets["anchors"]),
                 f"{key}: closed status needs a separate evidence marker")
    counts = Counter(item["status"] for item in current.values())
    return len(current), checks, len(cache), counts


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--root", type=Path, default=Path.cwd(), help="local checkout or file tree to lint")
    p.add_argument("--ledger", type=Path, default=Path(__file__).with_name("ledger.json"))
    p.add_argument("--previous", type=Path,
                   help="optional earlier ledger; missing-ID check is enabled only when supplied")
    args = p.parse_args()
    try:
        root = args.root.resolve()
        doc = read_json(args.ledger)
        previous = read_json(args.previous) if args.previous else None
        count, checks, files, statuses = verify(doc, root, previous)
    except (OSError, UnicodeError, ValueError) as exc:
        print(f"local marker-presence lint FAIL: {exc}", file=sys.stderr)
        return 1
    counts = " ".join(f"{key}={value}" for key,value in sorted(statuses.items()))
    print(f"local marker-presence lint PASS: {count} representative IDs; {checks} markers in {files} referenced local files")
    print(f"{counts}; previous-ID check: {'enabled' if previous is not None else 'disabled (optional)'}")
    print(f"Recorded audit ref: {doc['audited_public_ref']} (not independently verified by this linter).")
    print("Marker presence is not public-tree membership, closure proof, source approval or historical byte matching.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
