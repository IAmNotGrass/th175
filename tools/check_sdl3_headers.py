#!/usr/bin/env python3
"""Check the version declared by a selected native SDL3 development header."""
import argparse
from pathlib import Path
import re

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


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('header', type=Path, help='Exact SDL3/SDL_version.h selected for native development')
    args = parser.parse_args()
    try:
        check_header(args.header)
    except (OSError, ValueError) as error:
        parser.exit(1, f'{error}\n')
    print(f'SDL development header version verified: {SDL_VERSION_TEXT}')


if __name__ == '__main__':
    main()
