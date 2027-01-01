"""Check complete MSVC x86 exception code and frame data outside function totals."""
from hashlib import sha256
from struct import unpack_from

from coff import read_object, relocate


def register_shared_handlers(rows, entries):
    """Build the ordinary function comparison's handler layout."""
    handlers, _ = resolve_sharing(rows, entries)
    return handlers


def resolve_sharing(rows, entries):
    """Resolve each region to a previously registered, unshared owner."""
    handlers = dict(rows)
    unique_code = {}
    unique_data = {}
    sharing = {}
    for entry in entries:
        owner = entry["owner"]
        if owner not in rows or owner in sharing:
            raise ValueError(f"missing or duplicate exception owner: {owner}")
        for key in ("shared_with", "shared_data_with"):
            if key in entry and (not isinstance(entry[key], str) or not entry[key]):
                raise ValueError(f"invalid shared owner: {owner}")
        shared_code = entry.get("shared_with")
        shared_data = entry.get("shared_data_with")
        if shared_code is not None:
            symbol = "__ehhandler$" + owner
            original = "__ehhandler$" + shared_code
            if (shared_data is not None or shared_code not in unique_code
                    or unique_code[shared_code].get("catch_all")
                    or original not in rows or rows[original]["size"] or symbol in handlers
                    or any(entry[k] != unique_code[shared_code][k] for k in ("code", "code_size"))):
                raise ValueError(f"invalid shared exception handler: {owner}")
            handlers[symbol] = dict(rows[original], name=symbol, symbol=symbol)
            # The code owner already has a unique frame owner. Use that
            # original directly, even when the code owner shares its frame.
            shared_data = sharing[shared_code]["data"] or shared_code
        else:
            unique_code[owner] = entry
        if shared_data is not None:
            if (shared_data not in unique_data or unique_data[shared_data].get("catch_all")
                    or any(entry[k] != unique_data[shared_data][k] for k in ("data", "data_size"))):
                raise ValueError(f"invalid shared frame: {owner}")
        else:
            unique_data[owner] = entry
        sharing[owner] = {"code": shared_code, "data": shared_data}
    return handlers, sharing


def section_identity(raw, refs, labels, code, data):
    """Local symbols may have different owners. Preserve their region and exact offset."""
    def target(name):
        section, value = labels.get(name, (None, None))
        if section in (code, data):
            return ("code" if section == code else "data", value)
        return name

    return raw, [(pos, target(name), kind) for pos, name, kind in refs]


def has_entry_reference(section, target):
    raw, refs, _ = section
    # A pending owner may not go through the ordinary relocation pass.
    # Check its direct pointer to the handler even when the body is unscored.
    sites = [(pos, kind) for pos, name, kind in refs if name == target]
    if not sites:
        return False
    for pos, kind in sites:
        if kind != 6 or not 0 <= pos <= len(raw) - 4 or raw[pos:pos + 4] != bytes(4):
            return False
        if sum(abs(other - pos) < 4 for other, _, _ in refs) != 1:
            return False
    return True


def register_catch_all(entry, rows, layout, labels, sections, numbers, base, image):
    """MSVC EH3, one catch(...) in the owner, no cleanup funclets or typed catches."""
    owner = entry["owner"]
    handler = "__ehhandler$" + owner
    frame = "__ehfuncinfo$" + owner
    unwind = "__unwindtable$" + owner
    block = "__tryblocktable$" + owner
    body, refs, code = sections[owner]
    raw, frame_refs, _ = sections[frame]
    text_id, code_id, data_id = (numbers[name] for name in (owner, handler, frame))
    for rva, size in ((rows[owner]["rva"], len(body)), (entry["code"], entry["code_size"]),
                      (entry["data"], entry["data_size"])):
        if (not 0 <= base < 2**32 or not 0 <= rva < rva + size <= len(image)
                or base + rva + size > 2**32):
            raise ValueError("catch extent outside the x86 image")
    if (not code or len(body) != rows[owner]["size"] or entry["start"] != handler
            or "shared_with" in entry or "shared_data_with" in entry
            or len({text_id, code_id, data_id}) != 3
            or sum(name == handler for _, name, _ in refs) != 1
            or sum(name == frame for _, name, _ in sections[handler][1]) != 1):
        raise ValueError("invalid catch owner or handler")
    # FuncInfo, two UnwindMapEntry records, one TryBlockMapEntry and
    # one x86 HandlerType must consume the entire frame data COMDAT.
    if (len(raw) != 36 + 2 * 8 + 20 + 16 or
            unpack_from("<9I", raw) != (0x19930522, 2, 0, 1, 0, 0, 0, 0, 1) or
            unpack_from("<iIiI", raw, 36) != (-1, 0, -1, 0) or
            unpack_from("<5I", raw, 52) != (0, 0, 1, 1, 0) or
            unpack_from("<4I", raw, 72) != (0x40, 0, 0, 0)):
        raise ValueError("unsupported catch frame layout")

    def single(prefix):
        found = [name for name in labels if name.startswith(prefix + owner + "$")]
        if len(found) != 1:
            raise ValueError("missing or ambiguous catch label")
        return found[0]

    clause, target = single("__catchsym$"), single("__catch$")
    if (labels.get(unwind) != (data_id, 36) or labels.get(block) != (data_id, 52)
            or labels[clause] != (data_id, 72) or labels[target][0] != text_id
            or not 0 < labels[target][1] < len(body)
            or any(offset <= labels[target][1] < offset + 4 for offset, _, _ in refs)
            or any(name in layout for name in (block, unwind, clause, target))):
        raise ValueError("catch label outside its owner or already mapped")
    if sorted(frame_refs) != [(8, unwind, 6), (16, block, 6), (68, clause, 6), (84, target, 6)]:
        raise ValueError("invalid catch frame relocations")
    layout[target] = layout[owner] + labels[target][1]


def check_exceptions(image, base, rows, obj, entries, folded, *, private_initializers=()):
    rows, sharing = resolve_sharing(rows, entries)
    originals = {}
    labels = {}
    numbers = {}
    catch_owners = {entry["owner"] for entry in entries if entry.get("catch_all") is True}
    options = dict(section_numbers=numbers, catch_owners=catch_owners) if catch_owners else {}
    if private_initializers:
        options["private_initializers"] = private_initializers
    sections, _ = read_object(obj, eh_labels=labels, **options)
    layout = {name: base + row["rva"] for name, row in rows.items()}
    for alias, owner in folded.items():
        if alias not in sections or sections[alias] != sections[owner]:
            raise ValueError(f"different cleanup alias: {alias}")
        layout[alias] = layout[owner]

    # A handler may start inside a COMDAT after one or more cleanup routines.
    # Tie it to the symbol referenced by the owner, keeping the entire section.
    results = []
    occupied = [(row["rva"], row["rva"] + row["size"]) for row in rows.values() if row["size"]]
    for entry in entries:
        owner = entry["owner"]
        handler = "__ehhandler$" + owner
        frame = "__ehfuncinfo$" + owner
        if not has_entry_reference(sections[owner], handler):
            raise ValueError(f"missing handler reference: {owner}")
        code_section, offset = labels[handler]
        data_section, start = labels[frame]
        if start or code_section == data_section or layout[handler] != base + entry["code"] + offset:
            raise ValueError(f"wrong handler or frame offset: {owner}")
        if not has_entry_reference(sections[entry["start"]], frame):
            raise ValueError(f"missing frame reference: {owner}")
        if "catch_all" in entry:
            if entry["catch_all"] is not True:
                raise ValueError("invalid catch_all option")
            register_catch_all(entry, rows, layout, labels, sections, numbers, base, image)
        # Use only the object's own label offsets for the unwind table and local calls.
        for name, (section, value) in labels.items():
            if section in (code_section, data_section):
                region = "code" if section == code_section else "data"
                if not 0 <= value < entry[region + "_size"]:
                    raise ValueError(f"exception label out of bounds: {name}")
                addr = base + entry[region] + value
                if layout.setdefault(name, addr) != addr:
                    raise ValueError(f"conflicting exception label: {name}")

        for region, symbol, section in (("code", entry["start"], code_section),
                                        ("data", frame, data_section)):
            rva, size = entry[region], entry[region + "_size"]
            raw, refs, code = sections[symbol]
            if labels[symbol] != (section, 0) or code != (region == "code") or len(raw) != size:
                raise ValueError(f"invalid whole exception COMDAT: {symbol}")
            identity = section_identity(raw, refs, labels, code_section, data_section)
            shared = sharing[owner][region]
            if shared is not None:
                if originals[shared, region] != identity:
                    raise ValueError(f"different shared exception section: {symbol}")
            else:
                if not 0 <= rva < rva + size <= len(image) or any(
                        lo < rva + size and rva < hi for lo, hi in occupied):
                    raise ValueError(f"overlapping or invalid exception range: {symbol}")
                occupied.append((rva, rva + size))
                originals[owner, region] = identity
            candidate = relocate(raw, refs, base + rva, layout)
            expected = image[rva:rva + size]
            diff = [i for i, (x, y) in enumerate(zip(candidate, expected)) if x != y]
            results.append(dict(owner=rows[owner]["name"], symbol=symbol, region=region,
                                rva=hex(rva), size=size, handler_offset=offset,
                                identical=not diff, difference_offsets=diff, relocations=refs,
                                candidate_sha256=sha256(candidate).hexdigest(),
                                reference_sha256=sha256(expected).hexdigest()))
            if shared is not None:
                results[-1]["shared_with"] = shared
    return dict(passed=all(r["identical"] for r in results), results=results,
                **{kind + "_bytes": sum(r["size"] for r in results
                                        if r["region"] == kind and r["identical"] and "shared_with" not in r)
                   for kind in ("code", "data")})
