#!/usr/bin/env python3
"""Fetch pinned upstream GIFLIB source into work/vendor, with no system installation."""
import argparse
import hashlib
import os
from pathlib import Path
import tarfile
import tempfile
import urllib.request

VERSION = '6.1.3'
SHA256 = 'b65b66b99f0424b93525f987386f22fc5efb9da2bfc92ad4a532249aaffbab0e'
URL = f'https://downloads.sourceforge.net/project/giflib/giflib-6.x/giflib-{VERSION}.tar.gz'


def tree_contents(directory):
    """Relative names and contents of an unpacked upstream source tree."""
    entries = {}
    for path in sorted(directory.rglob('*')):
        name = path.relative_to(directory).as_posix()
        if path.is_symlink():
            entries[name] = ('link', os.readlink(path))
        elif path.is_dir():
            entries[name] = ('directory', None)
        elif path.is_file():
            entries[name] = ('file', hashlib.sha256(path.read_bytes()).hexdigest())
        else:
            raise ValueError(f'Unexpected GIFLIB source entry: {name}')
    return entries


def prepare(vendor):
    """Return the verified upstream GIFLIB source in `vendor`, fetching the archive when absent."""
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
    with tempfile.TemporaryDirectory(prefix='giflib-reference-', dir=vendor) as temporary:
        reference = Path(temporary) / destination.name
        with tarfile.open(archive, 'r:gz') as source:
            source.extractall(temporary, filter='data')
        if not (reference / 'gif_lib.h').is_file():
            raise ValueError('GIFLIB source tree is incomplete')
        if destination.exists() or destination.is_symlink():
            if not destination.is_dir() or destination.is_symlink():
                raise ValueError('GIFLIB source tree differs from pinned archive; existing cache preserved')
            expected, actual = tree_contents(reference), tree_contents(destination)
            changes = sorted(name for name in expected.keys() | actual.keys()
                             if expected.get(name) != actual.get(name))
            if changes:
                raise ValueError(f'GIFLIB source tree differs from pinned archive: {", ".join(changes)}; existing cache preserved')
        else:
            reference.rename(destination)
    return destination


def main():
    project = Path(__file__).resolve().parent.parent
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--vendor', type=Path, default=project / 'work/vendor')
    args = parser.parse_args()
    destination = prepare(args.vendor)
    print(f'GIFLIB archive verified: {SHA256}; source ready: {destination}')


if __name__ == '__main__': main()
