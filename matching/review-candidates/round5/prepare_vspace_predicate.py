"""Recreate the three exact public VSpace natural predicate candidates."""
import argparse
from pathlib import Path
from test_vspace_contact_predicate import (BASE_SHA256, CANDIDATES, LOOP, NEW_LOOP,
                                           checked_text)
from hashlib import sha256

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("directory", type=Path)
    args = parser.parse_args()
    source = checked_text(args.baseline, BASE_SHA256)
    assert source.count(LOOP) == 2
    prefix, middle, suffix = source.split(LOOP)
    versions = {
        "nexti": prefix + NEW_LOOP + middle + LOOP + suffix,
        "get": prefix + LOOP + middle + NEW_LOOP + suffix,
        "both": prefix + NEW_LOOP + middle + NEW_LOOP + suffix,
    }
    for name, digest in CANDIDATES:
        assert sha256(versions[name].encode()).hexdigest() == digest
    args.directory.mkdir(exist_ok=False)
    for name, data in versions.items():
        (args.directory / (name + ".hpp")).write_text(data, encoding="utf-8")

if __name__ == "__main__":
    main()
