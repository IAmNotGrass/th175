#!/usr/bin/env python3
"""Fetch checksum-pinned Arch Linux 32-bit SDL3 runtime into work/, without installation.

Requires matching SDL3 3.4.16 development headers and the 32-bit C++ toolchain.
Hashes were checked against the locally configured official multilib database.
"""
import argparse
import hashlib
from pathlib import Path
import subprocess
import urllib.request

SDL_VERSION = (3, 4, 16)
SDL_VERSION_TEXT = '.'.join(str(part) for part in SDL_VERSION)
PACKAGES = (
    (f'lib32-sdl3-{SDL_VERSION_TEXT}-1-x86_64.pkg.tar.zst', '3f4cb22fe2d2693de83fd496069c51aad9baa30cab7b2f487d814d93994c59df'),
    ('lib32-libxrender-0.9.12-1-x86_64.pkg.tar.zst', 'db8706a60b15e2ec72fbb78ca5680f23e37cf22d0a398e72e42b741c5798718a'),
    ('lib32-libxcursor-1.2.3-1-x86_64.pkg.tar.zst', '098f97c077c70deb90e24e03a2d01d841f055bab1f813983a759868ebdb5acb7'),
    ('lib32-libusb-1.0.30-1-x86_64.pkg.tar.zst', 'c65621bff636002fa60d135f32e9d253d9d01db51569c2267cb55e9fc57b4e38'),
)


def main():
    project = Path(__file__).resolve().parent.parent
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root', type=Path, default=project / 'work/vendor/sdl3-32')
    parser.add_argument('--package-cache', type=Path, default=project / 'work/vendor/sdl3-packages')
    args = parser.parse_args()
    root, cache = args.root.resolve(), args.package_cache.resolve()
    cache.mkdir(parents=True, exist_ok=True)
    archives = []
    for filename, expected in PACKAGES:
        archive = cache / filename
        if not archive.exists():
            package = filename.split('-')[0] + '-' + filename.split('-')[1]
            url = f'https://archive.archlinux.org/packages/l/{package}/{filename}'
            temporary = archive.with_suffix('.partial')
            with urllib.request.urlopen(url, timeout=60) as response, temporary.open('wb') as output:
                while block := response.read(1024 * 1024):
                    output.write(block)
            temporary.replace(archive)
        actual = hashlib.sha256(archive.read_bytes()).hexdigest()
        if actual != expected:
            raise ValueError(f'checksum mismatch: {archive}')
        archives.append(archive)
        print(f'VERIFIED {filename} {actual}', flush=True)
    root.mkdir(parents=True, exist_ok=True)
    for archive in archives:
        subprocess.run(['bsdtar', '-xf', str(archive), '-C', str(root)], check=True)
    print(f'Project-local SDL3 runtime ready: {root}')


if __name__ == '__main__': main()
