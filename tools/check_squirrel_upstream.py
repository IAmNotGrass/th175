#!/usr/bin/env python3
"""Verify the named official Squirrel 3.1 source archive, not the prepared vendor tree."""
import argparse
import hashlib
from pathlib import Path

UPSTREAM_ARCHIVE = 'squirrel_3_1_stable.tar.gz'
UPSTREAM_SHA256 = '4845a7fb82e4740bde01b0854112e3bb92a0816ad959c5758236e73f4409d0cb'


def verify_archive(archive):
    digest = hashlib.sha256()
    with archive.open('rb') as stream:
        while block := stream.read(1024 * 1024):
            digest.update(block)
    found = digest.hexdigest()
    if found != UPSTREAM_SHA256:
        raise ValueError(f'{UPSTREAM_ARCHIVE} SHA-256 mismatch: expected {UPSTREAM_SHA256}, got {found}')
    return found


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archive', type=Path, help='Path to the official named release archive')
    args = parser.parse_args()
    try:
        digest = verify_archive(args.archive)
    except (OSError, ValueError) as error:
        parser.exit(1, f'{error}\n')
    print(f'Squirrel 3.1 clean upstream archive verified: {digest}')


if __name__ == '__main__':
    main()
