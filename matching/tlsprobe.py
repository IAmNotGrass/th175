"""Verify the x86 CRT TLS layout for function-local static initialization."""
from hashlib import sha256
from struct import unpack_from


def stage_runtime(directory, tools, hashes):
    from library import open_archive, read_member
    members = ("tlssup.obj", "atlssup.obj", "thread_safe_statics.obj", "guard_support.obj")
    if set(hashes) != {*members, "libcmt.lib", "kernel32.lib"}:
        raise ValueError("expected pinned x86 CRT TLS inputs")
    archive, names = open_archive(tools / "lib", "libcmt.lib", hashes["libcmt.lib"])
    for name in members:
        data = read_member(archive, names, dict(member=name, member_sha256=hashes[name]))
        with (directory / name).open("xb") as out:
            out.write(data)
    kernel = (tools / "lib/kernel32.lib").read_bytes()
    if sha256(kernel).hexdigest() != hashes["kernel32.lib"]:
        raise ValueError("wrong kernel32.lib SHA-256")
    with (directory / "kernel32.lib").open("xb") as out:
        out.write(kernel)
    return [*members, "kernel32.lib", "/INCLUDE:__tls_used"]


def verify_map(data, image, base, rows):
    """MSVC x86 SECREL uses the start of the TLS template, even in merged .rdata."""
    wanted = {
        "__tls_array": "<absolute>",
        "__tls_start": "tlssup.obj",
        "__tls_end": "tlssup.obj",
        "__tls_index": "tlssup.obj",
        "__Init_thread_epoch": "thread_safe_statics.obj",
        "__Init_thread_header": "thread_safe_statics.obj",
        "__Init_thread_footer": "thread_safe_statics.obj",
    }
    values = {}
    for line in data.decode("ascii", errors="replace").splitlines():
        parts = line.split()
        if len(parts) < 4 or parts[1] not in wanted:
            continue
        name = parts[1]
        if name in values or parts[-1] != wanted[name]:
            raise ValueError(f"ambiguous or unexpected TLS symbol: {name}")
        segment, offset = (int(x, 16) for x in parts[0].split(":"))
        values[name] = (segment, offset, int(parts[2], 16))
    if values.keys() != wanted.keys() or values["__tls_array"] != (0, 44, 44):
        raise ValueError("missing or invalid absolute x86 TLS symbol")
    section, offset, va = values["__tls_start"]
    if (not section or not values["__tls_index"][0]
            or values["__Init_thread_epoch"] != (section, offset + 4, va + 4)
            or values["__tls_end"] != (section, offset + 8, va + 8)):
        raise ValueError("unexpected thread epoch in link map")
    for name in ("__Init_thread_header", "__Init_thread_footer"):
        if not values[name][0] or name not in rows:
            raise ValueError(f"unresolved TLS helper: {name}")
    if (values["__Init_thread_header"][2] - values["__Init_thread_footer"][2]
            != rows["__Init_thread_header"]["rva"] - rows["__Init_thread_footer"]["rva"]):
        raise ValueError("unexpected relative positions of CRT TLS helpers")

    pe, = unpack_from("<I", image, 60)
    directory, size = unpack_from("<II", image, pe + 24 + 96 + 9 * 8)
    if size != 24 or not 0 < directory <= len(image) - size:
        raise ValueError("missing x86 TLS directory")
    start, end, index = unpack_from("<III", image, directory)
    if (not base <= start < end <= base + len(image) or end - start != 8
            or rows.get("__tls_index", {}).get("rva") != index - base
            or unpack_from("<II", image, start - base) != (0, 0x80000000)):
        raise ValueError("mapped x86 TLS template differs from CRT layout")
    return {"__tls_array": values["__tls_array"][2],
            "__Init_thread_epoch": values["__Init_thread_epoch"][2] - va}
