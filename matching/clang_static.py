"""Opt-in private functions for dedicated clang-cl translation units."""
from struct import unpack_from

from coff import read_object


def static_owners(config, registered):
    owners = {}
    folded = config.get("folded_functions", {})
    for name, unit in config.get("clang_units", {}).items():
        if "static_functions" not in unit:
            continue
        requested = unit["static_functions"]
        if (config.get("driver") != "clang-cl" or not name.isidentifier() or name.lower() == "model"
                or not isinstance(requested, list) or not requested):
            raise ValueError("invalid clang static unit")
        for symbol in requested:
            if (not isinstance(symbol, str) or not symbol or symbol in owners
                    or not isinstance(unit.get("functions"), list) or unit["functions"].count(symbol) != 1 or symbol in folded or symbol in folded.values()
                    or registered.get(symbol, {}).get("kind") != "plugin" or not registered[symbol]["size"]):
                raise ValueError("invalid clang static function")
            start = registered[symbol]["rva"]
            if any(k != symbol and r["rva"] == start for k, r in registered.items()):
                raise ValueError("shared clang static address")
            owners[symbol] = name
    return owners


def verify_static(obj, unit, owners):
    """Require a unique strong COMDAT section and precise local function storage."""
    if not owners:
        return
    local = {key for key, owner in owners.items() if owner == unit}
    index, numbers = {}, {}
    sections, weak = read_object(obj, include_static=bool(local), coff_index=index, section_numbers=numbers)
    symbols, records = index["symbols"], index["records"]
    if weak or (set(symbols.values()) & set(owners)) != local:
        raise ValueError("weak or cross-unit clang static symbol")
    if not local:
        return
    actual = {s for i, s in symbols.items() if records[i][2:4] == (32, 3)}
    if actual != local:
        raise ValueError("undeclared or absent private function")
    for symbol in local:
        sec = numbers.get(symbol)
        matches = [records[i] for i, s in symbols.items() if s == symbol]
        if not sec or matches != [(0, sec, 32, 3, 0)] or not sections[symbol][2]:
            raise ValueError("invalid private definition")
        indices = [i for i, record in records.items() if record[1] == sec]
        labels = [i for i in indices if symbols[i] == ".text" and records[i] == (0, sec, 0, 3, 1)]
        if len(indices) != 2 or len(labels) != 1:
            raise ValueError("private section aliases or labels")
        raw, refs, _ = sections[symbol]
        head = 20 + 40 * (sec - 1)
        aux = index["symptr"] + 18 * (labels[0] + 1)
        if (obj[head:head+8] != b".text\0\0\0" or unpack_from("<I", obj, head+36)[0] != 0x60501020
                or unpack_from("<IHH", obj, aux) != (len(raw), len(refs), 0)
                or unpack_from("<HBBH", obj, aux+12) != (sec, 1, 0, 0)):
            raise ValueError("invalid private COMDAT header")
        for i, (value, other, typ, storage, count) in records.items():
            if other > 0 and other != sec and (value, typ, storage, count) == (0, 0, 3, 1):
                definition = index["symptr"] + 18 * (i + 1)
                parent, selection = unpack_from("<HB", obj, definition+12)
                if selection == 5 and parent == sec:
                    raise ValueError("unregistered clang static associative section")
    verify_payloads(obj, index["symptr"], index["nsec"])


def verify_payloads(obj, symptr, nsec):
    """An ignored contribution may not overlap private code or its relocation table."""
    ranges = []
    headers_end = 20 + 40 * nsec
    for sec in range(nsec):
        size, raw, reloc, lines, nref, nlines, flags = unpack_from(
            "<IIIIHHI", obj, 20 + 40 * sec + 16)
        if lines or nlines or flags & 0x01000000:
            raise ValueError("unsupported clang static COFF line table or relocation overflow")
        file_size = 0 if not raw and flags & 0xe0 == 0x80 else size
        for lo, length in ((raw, file_size), (reloc, 10 * nref)):
            if length:
                if not headers_end <= lo < lo + length <= symptr:
                    raise ValueError("invalid clang static COFF payload extent")
                ranges.append((lo, lo + length))
    ranges.sort()
    if any(left[1] > right[0] for left, right in zip(ranges, ranges[1:])):
        raise ValueError("overlapping clang static COFF payload")
