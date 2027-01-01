#!/usr/bin/env python3
"""Check the version declared by a selected native SDL3 development header."""
import argparse
from pathlib import Path
import re
import sys

if __name__ == '__main__':
    sys.path.insert(0, str(Path(__file__).resolve().parent))

from prepare_sdl3 import SDL_VERSION, SDL_VERSION_TEXT

VERSION_DEFINE = re.compile(r'^[ \t]*#[ \t]*define[ \t]+SDL_(MAJOR|MINOR|MICRO)_VERSION\b[ \t]*(.*)$')
VERSION_VALUE = re.compile(r'([0-9]+)(?:[ \t]*(?://.*|/\*.*\*/))?')


def check_header(header):
    values = {}
    for line in header.read_text(encoding='utf-8').splitlines():
        match = VERSION_DEFINE.fullmatch(line)
        if not match:
            continue
        name, value = match.groups()
        number = VERSION_VALUE.fullmatch(value.strip())
        if name in values or not number:
            raise ValueError(f'Ambiguous SDL_{name}_VERSION in {header}')
        values[name] = int(number.group(1))
    names = ('MAJOR', 'MINOR', 'MICRO')
    if any(name not in values for name in names):
        raise ValueError(f'Incomplete SDL version declaration in {header}')
    actual = tuple(values[name] for name in names)
    if actual != SDL_VERSION:
        found = '.'.join(str(part) for part in actual)
        raise ValueError(f'SDL development header is {found}; expected {SDL_VERSION_TEXT}')
    return actual


def check_include_root(include_root):
    if not include_root.is_dir():
        raise ValueError(f'SDL development include root is not a directory: {include_root}')
    for name in ('SDL3/SDL.h', 'SDL3/SDL_version.h'):
        if not (include_root / name).is_file():
            raise ValueError(f'SDL development include root lacks {name}: {include_root}')
    return check_header(include_root / 'SDL3/SDL_version.h')


def path_argument(value):
    if not value.strip():
        raise argparse.ArgumentTypeError('path must not be blank')
    return Path(value)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    inputs = parser.add_mutually_exclusive_group(required=True)
    inputs.add_argument('header', nargs='?', type=path_argument,
                        help='Exact SDL3/SDL_version.h selected for native development')
    inputs.add_argument('--include-root', type=path_argument,
                        help='Directory containing SDL3/SDL.h and SDL3/SDL_version.h')
    args = parser.parse_args()
    try:
        if args.include_root is not None:
            check_include_root(args.include_root)
        else:
            check_header(args.header)
    except (OSError, ValueError) as error:
        parser.exit(1, f'{error}\n')
    print(f'SDL development header version verified: {SDL_VERSION_TEXT}')
    if args.include_root is not None:
        print(f'SDL development include root: {args.include_root.resolve()}')


if __name__ == '__main__':
    main()
