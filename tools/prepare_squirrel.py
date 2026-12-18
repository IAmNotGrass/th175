#!/usr/bin/env python3
"""Check the Squirrel 3.1 source in the vendor directory against the tree every build so far used.

The build does not fetch Squirrel: the tree in work/vendor/squirrel-3.1 (files dated 2016-03-27,
the 3.1 stable release) was put there by hand, and no archive of it with a known checksum is
pinned yet (PLAN.md G, CI). What is pinned is its content: the SHA-256 of every header and source
the builds compile, and the licence, after run_entry_probe.squirrel_as_original has made the
table behave as the original's (sqtable.cpp). Any other tree, a different 3.1 snapshot included,
is refused, since the replays match only on this one (notes/22).

  python3 -I tools/prepare_squirrel.py [--vendor DIR]   # prints the tree's hash and checks it
"""
import argparse
import hashlib
from pathlib import Path

TREE_SHA256 = 'aff0e0ef9ada5275764fb68e0f40eaefd919a1317564b45270e7da9135180586'  # 47 files


def files(root):
    picked = [root / 'COPYRIGHT']
    for folder, patterns in (('include', ('*.h',)), ('squirrel', ('*.cpp', '*.h')), ('sqstdlib', ('*.cpp', '*.h'))):
        for pattern in patterns: picked += (root / folder).glob(pattern)
    return sorted(picked, key=lambda path: path.relative_to(root).as_posix())


def tree_hash(root):
    digest = hashlib.sha256()
    for path in files(root):
        digest.update(path.relative_to(root).as_posix().encode() + b'\0')
        digest.update(hashlib.sha256(path.read_bytes()).hexdigest().encode() + b'\n')
    return digest.hexdigest()


def verify(root):
    """`root` (VENDOR/squirrel-3.1, already through squirrel_as_original) is the pinned tree."""
    if not (root / 'include/squirrel.h').is_file():
        raise ValueError(f'Squirrel 3.1 source not found in {root}: the build does not fetch it yet (PLAN.md G); '
                         'put the 3.1 stable release there')
    found = tree_hash(root)
    if found != TREE_SHA256:
        raise ValueError(f'Squirrel source in {root} is not the pinned tree (SHA-256 {found}, expected {TREE_SHA256})')
    return root


def main():
    project = Path(__file__).resolve().parent.parent
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--vendor', type=Path, default=project / 'work/vendor')
    args = parser.parse_args()
    import sys
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    from run_entry_probe import squirrel_as_original
    root = (args.vendor / 'squirrel-3.1').resolve()
    squirrel_as_original(root)
    print(f'Squirrel tree {tree_hash(root)}')
    verify(root)
    print('Squirrel tree verified')


if __name__ == '__main__': main()
