"""Compare single-function i386 COFF COMDATs at a specified link layout."""
import re
from struct import pack_into, unpack_from
from typing import NamedTuple


class LocalSymbol(NamedTuple):
    """An actual COFF label inside its owning complete COMDAT."""
    owner: str
    offset: int


def span(data, start, size):
    if start < 0 or size < 0 or start + size > len(data):
        raise ValueError("truncated COFF data")
    return data[start:start + size]


def objects(data):
    return read_object(data)[0]


def private_initializer_pairs(entries):
    """Expand explicitly admitted MSVC variable names into their generated pair."""
    if not isinstance(entries, (tuple, list)) or any(
            not isinstance(name, str) or not re.fullmatch(r"(?:[A-Za-z_][A-Za-z_0-9]*@)+@", name)
            for name in entries):
        raise ValueError("invalid private_initializers list")
    if len(set(entries)) != len(entries):
        raise ValueError("duplicate private initializer variable")
    return [(f"??__E{name}YAXXZ", f"??__F{name}YAXXZ") for name in entries]


def verify_private_initializers(data, pairs, symbols, records, symptr, strings_end, nsec):
    """Require real, disjoint CRT registration and code COMDATs for the whole pair."""
    indices = {name: [] for names in pairs for name in names}
    indices["_atexit"] = []
    for index, name in symbols.items():
        if name in indices:
            indices[name].append(index)
    if any(len(matches) != 1 for matches in indices.values()):
        raise ValueError("missing or ambiguous private initializer symbol")
    indices = {name: matches[0] for name, matches in indices.items()}
    atexit = indices["_atexit"]
    if records[atexit] != (0, 0, 0x20, 2, 0):
        raise ValueError("invalid external _atexit for private initialization")

    headers_end = 20 + 40 * nsec
    auxiliary = {}
    for i, (value, sec, typ, storage, count) in records.items():
        if 0 < sec <= nsec and not value and not typ and storage == 3:
            header = 20 + 40 * (sec - 1)
            if symbols[i].encode() == data[header:header + 8].rstrip(b"\0"):
                auxiliary.setdefault(sec, []).append((i, count))

    def section(sec, expected, *, code):
        if not 0 < sec <= nsec:
            raise ValueError("invalid private initializer section number")
        header = 20 + 40 * (sec - 1)
        size, pos, rel, line, nrel, nline, flags = unpack_from("<IIIIHHI", data, header + 16)
        required = 0x60001020 if code else 0x40000040
        forbidden = 0x81000ac0 if code else 0xa1001aa0
        if (data[header:header + 8].rstrip(b"\0") != expected or not size
                or flags & required != required or flags & forbidden or line or nline):
            raise ValueError(f"invalid private initializer section: {expected.decode()}")
        records_for_section = auxiliary.get(sec, ())
        if len(records_for_section) != 1 or records_for_section[0][1] != 1:
            raise ValueError("missing or ambiguous private initializer section definition")
        aux = symptr + 18 * (records_for_section[0][0] + 1)
        if unpack_from("<IHH", data, aux) != (size, nrel, 0):
            raise ValueError("private initializer auxiliary section extent mismatch")
        selection = data[aux + 14]
        if selection not in ((1, 2) if code else (0,)):
            raise ValueError("invalid private initializer section selection")

        ranges = {}
        for key, offset, length in (("raw", pos, size), ("relocations", rel, 10 * nrel)):
            if not length:
                continue
            end = offset + length
            if (offset < headers_end or end > len(data) or (offset < strings_end and end > symptr)):
                raise ValueError(f"invalid private initializer {key} extent")
            ranges[sec, key] = (offset, end)
        return (span(data, pos, size),
                [unpack_from("<IIH", data, rel + 10 * j) for j in range(nrel)], ranges)

    registrations = {}
    private_ranges = {}
    for sec in range(1, nsec + 1):
        header = 20 + 40 * (sec - 1)
        if data[header:header + 8] != b".CRT$XCU":
            continue
        raw, refs, ranges = section(sec, b".CRT$XCU", code=False)
        if (any(raw) or len(raw) % 4 or any(target not in records for _, target, _ in refs)
                or sorted((offset, kind) for offset, _, kind in refs)
                != [(offset, 6) for offset in range(0, len(raw), 4)]):
            raise ValueError("invalid .CRT$XCU registration")
        private_ranges.update(ranges)
        for _, target, _ in refs:
            registrations[target] = registrations.get(target, 0) + 1

    selected = {}
    owned = set()
    for init, fini in pairs:
        bodies = []
        for name, expected in ((init, b".text$di"), (fini, b".text$yd")):
            index = indices[name]
            value, sec, typ, storage, aux = records[index]
            if (value, typ, storage, aux) != (0, 0x20, 3, 0) or sec in owned or any(
                    i != index and record[1] == sec and record[2] & 0x20
                    for i, record in records.items()):
                raise ValueError(f"invalid private initializer function definition: {name}")
            owned.add(sec)
            selected[name] = (sec, value, typ)
            body, refs, ranges = section(sec, expected, code=True)
            bodies.append((body, refs))
            private_ranges.update(ranges)
        if registrations.get(indices[init]) != 1 or indices[fini] in registrations:
            raise ValueError(f"missing or ambiguous .CRT$XCU registration: {init}")

        raw, refs = bodies[0]

        def operand(target, kind, opcode):
            matches = [(offset, actual) for offset, index, actual in refs if index == target]
            if len(matches) != 1:
                raise ValueError(f"missing or ambiguous private initializer operand: {init}")
            offset, actual = matches[0]
            if (actual != kind or not 0 < offset <= len(raw) - 4
                    or raw[offset - 1] != opcode or any(raw[offset:offset + 4])):
                raise ValueError(f"invalid private initializer operand: {init}")
            return offset

        pushed = operand(indices[fini], 6, 0x68)  # PUSH imm32 of the complete destructor.
        called = operand(atexit, 20, 0xe8)  # CALL rel32 _atexit.
        if pushed + 4 >= called:
            raise ValueError(f"private initializer registers its destructor after the call: {init}")
    # Some debug and unused private sections are absent from the exported
    # section map. They still cannot share the selected physical payload.
    for sec in range(1, nsec + 1):
        header = 20 + 40 * (sec - 1)
        size, pos, rel, _, nrel = unpack_from("<IIIIH", data, header + 16)
        for key, start, length in (("raw", pos, size), ("relocations", rel, 10 * nrel)):
            if start and length and any(
                    (sec, key) != other and start < end and lo < start + length
                    for other, (lo, end) in private_ranges.items()):
                raise ValueError("overlapping private initializer payload")
    return selected, private_ranges


def read_object(data, *, include_static=False, eh_labels=None, jmc_flags=None, jmc_size=1,
                section_numbers=None, catch_owners=(), private_initializers=(), coff_index=None):
    """Read ordinary MSVC /Gy objects. Never infer function length from the reference."""
    pairs = private_initializer_pairs(private_initializers)
    if pairs and include_static:
        raise ValueError("private initialization requires selective static symbol handling")
    machine, nsec, _, symptr, count, opt, _ = unpack_from("<HHIIIHH", span(data, 0, 20))
    if machine != 0x14c or opt or not nsec:
        raise ValueError("expected a normal i386 COFF object, not LTCG or PE")
    headers_end = 20 + nsec * 40
    span(data, 20, nsec * 40)
    if symptr < headers_end:
        raise ValueError("invalid COFF symbol table")
    strings = symptr + count * 18
    length, = unpack_from("<I", span(data, strings, 4))
    if length < 4:
        raise ValueError("invalid COFF string table")
    table = span(data, strings, length)
    strings_end = strings + length
    if jmc_flags is not None:
        headers = [20 + 40 * index for index in range(nsec)]
        if sum(data[h:h + 8] == b".msvcjmc" for h in headers) != 1:
            raise ValueError("expected a single /JMC section")
    symbols, definitions, symbol_records = {}, {}, {}
    strong, weak = {}, {}
    eh_indices = {}
    # A catch label can refer to an interior address in its own function.
    # Only expose such labels for explicitly selected EH owners.
    if catch_owners and eh_labels is None:
        raise ValueError("catch labels require EH parsing")
    private = {}
    source = {}
    for owner in catch_owners:
        handler = "__ehhandler$" + owner
        frame = "__ehfuncinfo$" + owner
        source.update({handler: owner, frame: handler, "__unwindtable$" + owner: frame,
                       "__tryblocktable$" + owner: frame})
        for prefix in ("__ehhandler$", "__ehfuncinfo$", "__unwindtable$", "__tryblocktable$"):
            private[prefix + owner] = 0x20 if prefix == "__ehhandler$" else 0
    seen = set()
    i = 0
    while i < count:
        raw, value, sec, typ, storage, aux = unpack_from(
            "<8sIhHBB", span(data, symptr + 18*i, 18))
        if raw.startswith(b"\0" * 4):
            offset, = unpack_from("<I", raw, 4)
            end = table.find(b"\0", offset)
            if offset < 4 or end < 0:
                raise ValueError("invalid COFF name offset")
            raw = table[offset:end]
        name = raw.split(b"\0")[0].decode("ascii")
        if jmc_flags is not None and storage == 3 and 0 < sec <= nsec and not aux:
            header = 20 + 40 * (sec - 1)
            if data[header:header + 8] == b".msvcjmc":
                size, pos, reloc, lines, nrel, nlines, flags = unpack_from("<IIIIHHI", data, header + 16)
                if (jmc_size not in (1, 2) or value != len(jmc_flags) or value >= size or typ
                        or size != jmc_size or pos < 20 + nsec * 40 or pos + size > symptr
                        or reloc or lines or nrel or nlines or flags != 0xc0100040
                        or data[pos + value] != 1):
                    raise ValueError("invalid local /JMC flag")
                jmc_flags.append(name)
        symbols[i] = name
        symbol_records[i] = (value, sec, typ, storage, aux)
        # Archive members may contain private /Gy functions. Section symbols and
        # local labels are not whole function definitions or weak fallback targets.
        static_fn = include_static and storage == 3 and typ == 0x20 and value == 0
        # A private EH label can name an interior offset without defining
        # a separate body. Only offset-zero COMDATs enter the result below.
        eh = (eh_labels is not None and storage == 3 and sec > 0 and name.startswith(
            ("__unwindfunclet$", "__ehhandler$", "__ehfuncinfo$", "__unwindtable$")))
        if catch_owners:
            prefix, _, parent = name.partition("$")
            if prefix in ("__catch", "__catchsym") and parent.rpartition("$")[0] in catch_owners:
                if not parent.rpartition("$")[2].isdigit():
                    raise ValueError("invalid catch label suffix")
                private[name] = 0x20 if prefix == "__catch" else 0
                source[name] = "__ehfuncinfo$" + parent.rpartition("$")[0]
            if name in private or name in catch_owners:
                if (name in seen or aux or not 0 < sec <= nsec or
                        (name in private and (storage != 3 or typ != private[name])) or
                        (name in catch_owners and (storage != 2 or typ != 0x20 or value))):
                    raise ValueError(f"ambiguous or invalid catch symbol: {name}")
                seen.add(name)
                eh = name in private
        if eh:
            if sec > nsec or name in eh_labels:
                raise ValueError(f"ambiguous or invalid EH label: {name}")
            eh_labels[name] = (sec, value)
            eh_indices[name] = i
        if (storage == 2 or static_fn or (eh and not value)) and sec > 0:
            if sec > nsec or name in definitions:
                raise ValueError(f"ambiguous or invalid definition: {name}")
            definitions[name] = sec, value, typ
            if storage == 2:
                strong[i] = name
        elif storage == 105:  # IMAGE_SYM_CLASS_WEAK_EXTERNAL
            if sec or value or aux != 1 or name in weak or i + 1 >= count:
                raise ValueError(f"invalid weak external: {name}")
            tag, search = unpack_from("<II", data, symptr + 18*(i + 1))
            if search != 1:  # Only SEARCH_NOLIBRARY, within this object.
                raise ValueError(f"unsupported weak search: {name}")
            weak[name] = tag
        i += 1 + aux
    if i != count:
        raise ValueError("bad COFF auxiliary count")

    if catch_owners:
        if not set(private).union(catch_owners) <= seen:
            raise ValueError("missing catch owner or EH record")
        # Check inbound references even from non-COMDAT or private sections
        # which do not produce entries in the comparison dictionary.
        for section in range(1, nsec + 1):
            header = 20 + (section - 1) * 40
            rel, _, nrel, _, flags = unpack_from("<IIHHI", data, header + 24)
            end = rel + nrel * 10
            if (flags & 0x01000000 or (nrel and (
                    rel < headers_end or end > len(data) or (rel < strings_end and end > symptr)))):
                raise ValueError("invalid catch COFF relocation extent")
            for j in range(nrel):
                _, idx, kind = unpack_from("<IIH", data, rel + j * 10)
                if idx not in symbols:
                    raise ValueError("invalid catch COFF relocation symbol")
                name = symbols[idx]
                if name in source:
                    origin = source[name]
                    if origin not in definitions or definitions[origin][0] != section or kind != 6:
                        raise ValueError("unexpected reference to a private catch symbol")

    result = {}
    payload = {}
    if pairs:
        selected, payload = verify_private_initializers(data, pairs, symbols, symbol_records,
                                                        symptr, strings_end, nsec)
        definitions.update(selected)
    for name, (sec, value, typ) in definitions.items():
        size, pos, rel, _, nrel, _, flags = unpack_from("<IIIIHHI", data, 20 + 40*(sec-1) + 16)
        if value or not flags & 0x1000:  # Only whole COMDATs starting at offset zero.
            continue
        code = bool(flags & 0x20)
        if code and (not typ & 0x20 or not flags & 0x20000000):
            continue
        # Zero-initialized /Gw data has a virtual size but no bytes to compare.
        # It remains a named relocation target, never a candidate section.
        if flags & 0x80 and not flags & 0x60 and size and not (pos or nrel or rel):
            continue
        if not size or not pos or flags & 0x01000000 or (nrel and not rel):
            raise ValueError(f"unsupported section: {name}")
        for region, start, region_size in (("raw", pos, size), ("relocations", rel, nrel * 10)):
            if not region_size:
                continue
            end = start + region_size
            if (start < headers_end or end > len(data)
                    or (start < strings_end and end > symptr)):
                raise ValueError(f"invalid COFF {region} range: {name}")
            payload[sec, region] = (start, end)
        refs = []
        for j in range(nrel):
            at, idx, kind = unpack_from("<IIH", span(data, rel + 10*j, 10))
            if idx not in symbols:
                raise ValueError("relocation references invalid symbol")
            target = symbols[idx]
            if target in eh_indices:
                if idx != eh_indices[target]:
                    raise ValueError(f"relocation does not target the defined EH symbol: {target}")
                target_sec, offset = eh_labels[target]
                target_size, = unpack_from("<I", data, 20 + 40 * (target_sec - 1) + 16)
                if kind not in (6, 20) or at + 4 > size:
                    raise ValueError(f"invalid EH relocation operand: {target}")
                addend, = unpack_from("<i", data, pos + at)
                if not 0 <= offset < target_size or not 0 <= offset + addend < target_size:
                    raise ValueError(f"EH relocation outside its target section: {target}")
            if target.startswith(("$LN", "$LL")):
                offset, target_sec, target_type, target_storage, target_aux = symbol_records[idx]
                if (not code or target_sec != sec or target_type != 0 or
                        target_storage not in (3, 6) or target_aux != 0 or not 0 <= offset < size):
                    raise ValueError("invalid section-local COFF label")
                target = LocalSymbol(name, offset)
            refs.append((at, target, kind))
        result[name] = span(data, pos, size), refs, code
        if section_numbers is not None:
            section_numbers[name] = sec
    previous_end = headers_end
    for start, end in sorted(payload.values()):
        if start < previous_end:
            raise ValueError("overlapping COFF section payloads")
        previous_end = end
    fallbacks = {}
    for name, tag in weak.items():
        if name in definitions or tag not in strong or strong[tag] not in result:
            raise ValueError(f"invalid weak fallback: {name}")
        fallbacks[name] = strong[tag]
    if coff_index is not None:
        # Section names can repeat. Preserve raw symbol indices for associated COMDATs.
        coff_index.update(symbols=symbols, records=symbol_records, strings=table,
                          symptr=symptr, nsec=nsec)
    return result, fallbacks


def relocate(raw, refs, address, layout, *, tls=None):
    """Apply link arithmetic only to COFF operands. Takes no target bytes."""
    result = bytearray(raw)
    previous = -4
    for pos, name, kind in sorted(refs, key=lambda ref: ref[0]):
        if pos < previous + 4 or pos + 4 > len(raw):
            raise ValueError("overlapping or out-of-bounds relocation")
        addend, = unpack_from("<I", raw, pos)
        if tls and name in ("__tls_array", "__Init_thread_epoch"):
            # Absolute TEB offset and TLS-template offset, never image VAs.
            expected = {"__tls_array": (6, 44), "__Init_thread_epoch": (11, 4)}
            if name in layout or (kind, tls.get(name)) != expected[name] or addend:
                raise ValueError(f"invalid x86 TLS relocation: {name}")
            pack_into("<I", result, pos, tls[name])
            continue
        if isinstance(name, LocalSymbol):
            if (name.owner not in layout or layout[name.owner] != address or
                    type(name.offset) is not int or not 0 <= name.offset < len(raw)):
                raise ValueError(f"invalid or unresolved local COFF symbol: {name}")
            # Local labels may carry ordinary signed COFF pointer addends, but
            # their effective target must remain inside this complete COMDAT.
            signed_addend, = unpack_from("<i", raw, pos)
            offset = name.offset + signed_addend
            if not 0 <= offset < len(raw):
                raise ValueError(f"local COFF addend outside owning section: {name}")
            value = address + offset
        else:
            if name not in layout:
                raise ValueError(f"unresolved COFF symbol: {name}")
            value = layout[name] + addend
        if kind == 0x14:  # IMAGE_REL_I386_REL32
            value -= address + pos + 4
        elif kind != 6:  # IMAGE_REL_I386_DIR32
            raise ValueError(f"unsupported i386 relocation {kind}")
        pack_into("<I", result, pos, value & 0xffffffff)
        previous = pos
    return bytes(result)
