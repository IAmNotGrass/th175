#!/usr/bin/env python3
"""Fetch pinned upstream GIFLIB source into work/vendor, with no system installation."""
import argparse
import hashlib
from pathlib import Path
import tarfile
import urllib.request

VERSION = '6.1.3'
SHA256 = 'b65b66b99f0424b93525f987386f22fc5efb9da2bfc92ad4a532249aaffbab0e'
URL = f'https://downloads.sourceforge.net/project/giflib/giflib-6.x/giflib-{VERSION}.tar.gz'


def prepare(vendor):
    """The GIFLIB source in `vendor`, fetched and checked against the pinned archive if it is not there."""
    vendor = vendor.resolve(); vendor.mkdir(parents=True, exist_ok=True)
    archive = vendor / f'giflib-{VERSION}.tar.gz'
    if not archive.exists():
        temporary = archive.with_suffix('.partial')
        with urllib.request.urlopen(URL, timeout=45) as response, temporary.open('wb') as output:
            while block := response.read(1024*1024): output.write(block)
        temporary.replace(archive)
    if hashlib.sha256(archive.read_bytes()).hexdigest() != SHA256:
        raise ValueError('GIFLIB archive checksum mismatch')
    destination = vendor / f'giflib-{VERSION}'
    if not destination.exists():
        with tarfile.open(archive, 'r:gz') as source:
            source.extractall(vendor, filter='data')
    if not (destination / 'gif_lib.h').is_file():
        raise ValueError('GIFLIB source tree is incomplete')
    return destination


def main():
    project = Path(__file__).resolve().parent.parent
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--vendor', type=Path, default=project / 'work/vendor')
    args = parser.parse_args()
    destination = prepare(args.vendor)
    print(f'GIFLIB archive verified: {SHA256}; source ready: {destination}')


if __name__ == '__main__': main()
