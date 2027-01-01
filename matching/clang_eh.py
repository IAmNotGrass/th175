"""Strict i686 clang-cl EH3: one cleanup, optionally with a terminal noexcept action, no catch, sharing or weak aliases."""
from hashlib import sha256
import re
from struct import unpack_from

from coff import LocalSymbol, read_object, relocate, span
from project import inspect


def require(condition, message):
    if not condition:
        raise ValueError("clang EH: " + message)


def handler_name(owner):
    return "___ehhandler$" + owner.removeprefix("_")


def check_layout(image, base, registered, entries, *, handlers=None, private=None):
    """Check all TUs against a single mapped image and a single interval set."""
    meta = inspect(image)
    opt = unpack_from("<I", image, 60)[0] + 24
    size = unpack_from("<H", image, opt - 4)[0]
    count = unpack_from("<I", image, opt + 92)[0]
    require(not unpack_from("<H", image, opt + 70)[0] & 0x400, "image opts out of SEH")
    require(10 < count <= (size - 96) // 8 and unpack_from("<I", image, opt + 28)[0] == base
            and base + len(image) <= 2**32, "PE32 layout")

    permissions = [unpack_from("<I", image, opt + size + 40*i + 36)[0]
                   for i in range(len(meta["sections"]))]

    def contains(rva, length, executable):
        matches = [s for s in meta["sections"] if s["rva"] <= rva and
                   rva + length <= s["rva"] + s["virtual_size"]]
        return (0 < rva < rva + length <= len(image) and len(matches) == 1 and
                matches[0]["executable"] == executable and matches[0]["rva"] == matches[0]["offset"] and
                permissions[meta["sections"].index(matches[0])] & 0xc0000000 == 0x40000000)

    load, length = unpack_from("<II", image, opt + 96 + 10 * 8)
    require(contains(load, 72, False), "load configuration")
    declared = unpack_from("<I", image, load)[0]
    # The x86 linker advertises the original 64-byte directory even for a 72-byte structure.
    require(declared >= 72 and declared % 4 == 0 and length in (64, declared) and contains(load, declared, False), "load size")
    address, n = unpack_from("<II", image, load + 64)
    table = address - base
    require(contains(table, n * 4, False) and table % 4 == 0, "SafeSEH table")
    values = list(unpack_from(f"<{n}I", image, table))
    require(values == sorted(set(values)) and all(contains(x, 1, True) for x in values), "SafeSEH entries")
    if handlers is not None:
        handlers.update(values)
    occupied = [(load, load + declared), (table, table + 4 * n)]
    if private is not None:
        private.extend(occupied)
    listed = {item["start"] for item in entries}
    for name, row in registered.items():
        if name not in listed:
            occupied.append((row["rva"], row["rva"] + max(1, row["size"])))
    # Unrelated registrations may exist, but they must be disjoint from this evidence.
    claimed = {item["code"] for item in entries}
    occupied.extend((rva, rva + 1) for rva in values if rva not in claimed)
    sites = {}
    for item in entries:
        keys = {"owner", "start", "code", "code_size", "data", "data_size"}
        if "terminate_stack" in item:
            keys.add("terminate_stack")
            require(type(item["terminate_stack"]) is int and item["terminate_stack"] == 8 and
                    item.get("data_size") == 52, "unsupported terminate stack")
        require(set(item) == keys, "unsupported handler options")
        owner = item["owner"]
        handler = handler_name(owner)
        row = registered[owner]
        require(owner not in sites and row["kind"] in ("plugin", "crt") and
                contains(row["rva"], row["size"], True), "invalid owner")
        require(handler == item["start"] and handler in registered and
                registered[handler]["kind"] == "external" and not registered[handler]["size"] and
                registered[handler]["rva"] == item["code"] and item["code"] in values, "handler RVA")
        sites[owner] = table + 4 * values.index(item["code"])
        for key in ("code", "data"):
            start, length = item[key], item[key + "_size"]
            require(contains(start, length, key == "code"), "section outside image")
            occupied.append((start, start + length))
            if private is not None:
                private.append((start, start + length))
    runtime = {"___CxxFrameHandler3"} if entries else set()
    if any(e["data_size"] == 52 for e in entries):
        runtime.add("___std_terminate")
    for name in runtime:
        row = registered.get(name)
        require(row and ((row["kind"] == "external" and row["size"] == 0) or
                         (row["kind"] in ("plugin", "crt") and row["size"] > 0)) and
                contains(row["rva"], max(row["size"], 1), True) and row["rva"] not in values,
                "invalid runtime address")
    ordered = sorted(occupied)
    require(all(a[1] <= b[0] for a, b in zip(ordered, ordered[1:])), "overlapping ranges")
    return sites


def check_cleanup_stack(body, first, last, stack):
    """Check both x86 funclet frames when Clang reserves space with sub esp, imm8."""
    require(stack == 8 and first % 16 == 0 and last == first + 48 and last + 12 == len(body),
            "extended cleanup boundaries")
    for start in (first, last):
        push, sub, esp, size, add, ebp, delta = unpack_from("<7B", body, start)
        require(push == 0x55 and sub == 0x83 and esp == 0xec and size == stack and
                add == 0x83 and ebp == 0xc5 and delta == 12, "cleanup frame setup")
    add, esp, size, pop, ret = unpack_from("<5B", body, first + 33)
    require(add == 0x83 and esp == 0xc4 and size == stack and pop == 0x5d and ret == 0xc3 and
            body[last + 7] == 0xe8, "cleanup frame exit or terminate call")


def check_unit(image, base, registered, layout, obj, entries, unit, folded, *, include_static=False):
    index = {}
    sections, weak = read_object(obj, include_static=include_static, coff_index=index)
    require(not weak, "unsupported weak aliases")
    symbols, records = index["symbols"], index["records"]
    table, symptr, count = index["strings"], index["symptr"], index["nsec"]
    headers = {}
    for sec in range(1, count + 1):
        name, size, pos, rel, line, nr, nl, flags = unpack_from("<8s8xIIIIHHI", obj, 20 + (sec - 1) * 40)
        name = name.rstrip(b"\0")
        if name.startswith(b"/"):
            offset = int(name[1:])
            require(4 <= offset < len(table), "section name")
            name = table[offset:table.index(b"\0", offset)]
        headers[sec] = name, size, pos, rel, line, nr, nl, flags
    markers = ("cppxdata", "stateUnwindMap", "ip2state", "__ehhandler", "__ehfuncinfo",
               "CxxFrameHandler", "except_handler", "__unwindfunclet", "$tryMap", "$handlerMap",
               "?dtor$", "?catch$", ".xdata", ".sxdata", ".pdata", ".eh_frame", ".gcc_except_table")
    special = {i for i, name in symbols.items() if any(x in name for x in markers)}
    eh_sections = {s for s, h in headers.items() if h[0].startswith(
        (b".xdata", b".sxdata", b".pdata", b".eh_frame", b".gcc_except_table"))}
    local = [e for e in entries if layout[e["owner"]]["size"]]
    if not local:
        require(not special and not eh_sections, "unregistered exception records")
    # An owner is defined in only its designated object. An undefined reference
    # to it in another TU is allowed, a second body or alias is not.
    for e in entries:
        if e not in local:
            require(all(records[i] == (0, 0, 0, 2, 0) for i, name in symbols.items()
                        if name == e["owner"]), "duplicate owner in another unit")
    # The decorated name is not authority for a SafeSEH pointer. Even an object
    # with no local EH labels can name a handler as an ordinary external.
    pointers = [(name, raw, pos, sym, kind) for name, (raw, links, _) in sections.items()
                if name in layout and layout[name]["size"] for pos, sym, kind in links]
    handlers, private = set(), []
    sites = (check_layout(image, base, registered, entries, handlers=handlers, private=private)
             if entries or pointers else {})
    for owner, raw, pos, sym, kind in pointers:
        addend = unpack_from("<i", span(raw, pos, 4))[0]
        if isinstance(sym, LocalSymbol):
            rva = registered[sym.owner]["rva"] + sym.offset
        else:
            target = folded.get(sym, sym)
            require(target in registered, "unmapped absolute target")
            rva = registered[target]["rva"]
        effective = (rva + addend) & 0xffffffff
        if effective in handlers or any(lo <= effective < hi for lo, hi in private):
            require(kind == 6 and not addend and
                    any(e["owner"] == owner and e["start"] == sym and e["code"] == effective for e in local),
                    "unregistered SafeSEH pointer")
    if not local:
        return []
    refs = {}
    extents = []
    for sec, (_, size, pos, rel, line, nr, nl, flags) in headers.items():
        require(not flags & 0x01000000 and not line and not nl, "unsupported relocation or line table")
        for start, length in ((pos, 0 if flags & 0x80 and not pos else size), (rel, nr * 10)):
            if not length:
                continue
            require(20 + 40 * count <= start < start + length <= symptr, "physical section extent")
            extents.append((start, start + length))
        refs[sec] = [unpack_from("<IIH", obj, rel + i * 10) for i in range(nr)]
        require(all(idx in symbols for _, idx, _ in refs[sec]), "relocation symbol")
    extents.sort()
    require(all(a[1] <= b[0] for a, b in zip(extents, extents[1:])), "physical overlap")
    seen = set()

    def one(name, sec=None):
        found = [i for i, n in symbols.items() if n == name and (sec is None or records[i][1] == sec)]
        require(len(found) == 1, "missing or ambiguous " + name)
        return found[0]

    def section(sec, label, flags, association, selection):
        require(sec in headers and sec not in seen, "invalid or shared section")
        seen.add(sec)
        name, size, pos, _, _, nr, _, actual = headers[sec]
        require(name == label.encode() and size and pos and actual == flags, label + " header")
        i = one(label, sec)
        require(records[i] == (0, sec, 0, 3, 1), label + " section symbol")
        aux = symptr + 18 * (i + 1)
        require(unpack_from("<IHH", obj, aux) == (size, nr, 0) and
                unpack_from("<HBBH", obj, aux + 12) == (association, selection, 0, 0), label + " auxiliary")
        return i, span(obj, pos, size)

    require(records[one("@feat.00")] == (1, -1, 0, 3, 0), "expected SafeSEH object")
    sx = [s for s, h in headers.items() if h[0] == b".sxdata"]
    require(len(sx) == 1 and not refs[sx[0]], "missing or ambiguous .sxdata")
    sx_index, sx_blob = section(sx[0], ".sxdata", 0x00300200, sx[0], 0)
    expected = {sx_index}
    runtime = one("___CxxFrameHandler3")
    require(records[runtime] == (0, 0, 0, 2, 0) and symbols[runtime] in registered,
            "runtime target")
    expected.add(runtime)
    handlers = []
    runtime_callers = set()
    origins = {}
    forbidden = set()
    results = []
    for entry in local:
        owner = entry["owner"]
        require(owner not in folded.values() and owner not in folded, "folded EH owner")
        suffix = owner.removeprefix("_")
        handler = handler_name(owner)
        parent, target = one(owner), one(handler)
        owner_sec, handler_sec = records[parent][1], records[target][1]
        require(records[parent] == (0, owner_sec, 32, 2, 0) and
                records[target] == (0, handler_sec, 32, 3, 0), "owner or handler definition")
        handlers.append(target)
        runtime_callers.add(handler_sec)
        origins[target] = owner_sec
        body_label, body = section(owner_sec, ".text", 0x60501020, owner_sec, 1)
        code_label, code = section(handler_sec, ".text", 0x60501020, handler_sec, 1)
        forbidden.update((body_label, code_label))
        require(len(body) == registered[owner]["size"] and sections[owner][0] == body and
                len(code) == entry["code_size"] == 10, "whole owner or handler size")
        links = [(pos, kind) for pos, idx, kind in refs[owner_sec] if idx == target]
        require(len(links) == 1 and links[0][1] == 6 and
                span(body, links[0][0], 4) == bytes(4), "owner handler pointer")
        require(len(refs[handler_sec]) == 2, "handler reference count")
        frame = refs[handler_sec][0][1]
        frame_sec = records[frame][1]
        aux, raw = section(frame_sec, ".xdata", 0x40301040, owner_sec, 5)
        require(frame == aux and refs[handler_sec] == [(1, frame, 6), (6, runtime, 20)] and
                code[1:5] == code[6:10] == bytes(4), "handler targets or addends")
        require(len(raw) == entry["data_size"] and len(raw) in (44, 52), "EH3 frame size")
        states = (len(raw) - 36) // 8
        require(unpack_from("<9I", raw) == (0x19930522, states, 0, 0, 0, 0, 0, 0, 1) and
                all(unpack_from("<II", raw, 36 + 8*i) == (0xffffffff, 0) for i in range(states)),
                "unsupported EH3 frame")
        unwind = one("$stateUnwindMap$" + suffix)
        require(records[unwind] == (36, frame_sec, 0, 3, 0), "unwind label")
        actions = refs[frame_sec][1:]
        require(len(actions) == states and refs[frame_sec][0] == (8, unwind, 6), "unwind references")
        offsets = []
        addresses = {symbols[frame]: base + entry["data"], symbols[unwind]: base + entry["data"] + 36}
        for i, (pos, dtor, kind) in enumerate(actions):
            offset = records[dtor][0]
            require(pos == 40 + 8*i and kind == 6 and
                    re.fullmatch(r"\?dtor\$[0-9]+@\?0\?" + re.escape(suffix) + "@4HA", symbols[dtor]) and
                    one(symbols[dtor]) == dtor and records[dtor] == (offset, owner_sec, 32, 3, 0) and
                    links[0][0] + 4 <= offset < len(body) and
                    not any(pos <= offset < pos + 4 for pos, _, _ in refs[owner_sec]), "cleanup label")
            offsets.append(offset)
            addresses[symbols[dtor]] = base + registered[owner]["rva"] + offset
            origins[dtor] = frame_sec
        # The two independent -1 states occur when the inlined noexcept destructor
        # can itself throw. The final funclet calls terminate on that path.
        detail = {}
        if states == 2:
            last, first = offsets
            stop = one("___std_terminate")
            if "terminate_stack" in entry:
                check_cleanup_stack(body, first, last, entry["terminate_stack"])
                require(all(at + 4 <= first or at == last + 8 for at, _, _ in refs[owner_sec]),
                        "unexpected extended cleanup relocation")
                call = last + 8
            else:
                require(first < last == len(body) - 10, "terminate cleanup or target")
                call = last + 6
            require(records[stop] == (0, 0, 0, 2, 0) and
                    symbols[stop] in registered and
                    [(at, idx, kind) for at, idx, kind in refs[owner_sec] if at >= last or idx == stop]
                    == [(call, stop, 20)] and body[call:] == bytes(4),
                    "terminate cleanup or target")
            detail["terminate_offset"] = last
        dtors = {idx for _, idx, _ in actions}
        expected.update({target, frame, unwind} | dtors)
        origins.update({frame: handler_sec, unwind: frame_sec})
        for sec, allowed in ((owner_sec, {parent} | dtors), (handler_sec, {target}), (frame_sec, {unwind})):
            require(all(i in allowed or (rec[3] == 3 and rec[4] == 1 and not rec[2] and
                        symbols[i] == headers[sec][0].decode()) for i, rec in records.items() if rec[1] == sec),
                    "unexpected symbol inside EH contribution")
        require(not addresses.keys() & registered.keys(), "registered private label")
        addresses[symbols[runtime]] = base + registered[symbols[runtime]]["rva"]
        for region, sec, buf, label in (("code", handler_sec, code, handler), ("data", frame_sec, raw, ".xdata")):
            rva = entry[region]
            links = [(p, symbols[i], k) for p, i, k in refs[sec]]
            candidate = relocate(buf, links, base + rva, addresses)
            original = span(image, rva, len(buf))
            require(candidate == original, "different " + region + " for " + owner)
            results.append(dict(owner=registered[owner]["name"], symbol=label, unit=unit,
                                region=region, rva=hex(rva), size=len(buf), section=sec,
                                handler_offset=0, cleanup_offset=offsets[-1], **detail, sx_index=target,
                                sx_rva=hex(sites[owner]), identical=True, difference_offsets=[],
                                relocations=links, candidate_sha256=sha256(candidate).hexdigest(),
                                reference_sha256=sha256(original).hexdigest()))
    require(special == expected and eh_sections == {s for s in seen if headers[s][0] != b".text"},
            "extra or unregistered EH metadata")
    require(all(i == sx_index or r[1] != sx[0] for i, r in records.items()),
            "unexpected symbol inside .sxdata")
    require(len(sx_blob) == 4 * len(handlers) and sorted(unpack_from(f"<{len(handlers)}I", sx_blob))
            == sorted(handlers), "COFF .sxdata registrations")
    for sec, links in refs.items():
        for _, idx, _ in links:
            require(idx not in forbidden, "reference through a private section symbol")
            if idx == runtime:
                require(sec in runtime_callers, "unexpected EH runtime caller")
            elif idx in expected:
                require(origins.get(idx) == sec, "unexpected reference to EH record")
    return results


def attach(image, config, registered, layout, obj, unit, result, report):
    """Contribute only after the complete graph and every byte have been checked."""
    entries = config.get("exception_sections", [])
    pending = set(config.get("pending", [])) | set(config.get("pending_crt", []))
    require(not config.get("pending_exception_sections") and not any(e["owner"] in pending for e in entries),
            "pending EH owners are unsupported")
    private = False
    if any("static_functions" in spec for spec in config.get("clang_units", {}).values()):
        from clang_static import static_owners, verify_static
        owners = static_owners(config, registered)
        verify_static(obj, unit, owners)
        private = unit in owners.values()
    rows = check_unit(image, config["base"], registered, layout, obj, entries, unit,
                      config.get("folded_functions", {}), include_static=private)
    if not rows:
        return
    accepted = {int(row["rva"], 0) for row in result["results"] if row["identical"]}
    require(all(registered[e["owner"]]["rva"] in accepted for e in entries if layout[e["owner"]]["size"]),
            "owner mismatch including cleanup")
    eh = report.setdefault("exception_sections", dict(passed=True, results=[], code_bytes=0, data_bytes=0))
    eh["results"].extend(rows)
    for row in rows:
        eh[row["region"] + "_bytes"] += row["size"]
