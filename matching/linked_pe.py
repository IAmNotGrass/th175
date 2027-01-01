"""Read-only PE32 virtual-image comparison; no input is modified."""
from struct import unpack_from, pack_into
from hashlib import sha256
from project import inspect


def _metadata(data):
    info = inspect(data)
    pe = unpack_from('<I', data, 60)[0]
    opt = pe + 24
    opt_size = unpack_from('<H', data, pe + 20)[0]
    base = unpack_from('<I', data, opt + 28)[0]
    entry = unpack_from('<I', data, opt + 16)[0]
    image_size = unpack_from('<I', data, opt + 56)[0]
    if not info['header_size'] <= image_size <= 0x20000000:
        raise ValueError('invalid image size')
    count = unpack_from('<I', data, opt + 92)[0]
    if count > (opt_size - 96) // 8:
        raise ValueError('invalid data directory count')
    reloc = unpack_from('<II', data, opt + 96 + 5 * 8) if count > 5 else (0, 0)
    ranges = []
    for s in info['sections']:
        start, end = s['rva'], s['rva'] + s['virtual_size']
        if start < info['header_size'] or end > image_size:
            raise ValueError('section outside image')
        if end > start:
            ranges.append((start, end))
    ranges.sort()
    if any(a[1] > b[0] for a, b in zip(ranges, ranges[1:])):
        raise ValueError('overlapping virtual sections')
    return info, base, entry, image_size, reloc


def mapped(data, base=None):
    """Map headers and section bytes into a fresh image; optionally apply HIGHLOW relocations."""
    info, preferred, _, size, (rrva, rsize) = _metadata(data)
    image = bytearray(size)
    image[:info['header_size']] = data[:info['header_size']]
    for s in info['sections']:
        n = min(s['size'], s['virtual_size'])
        image[s['rva']:s['rva'] + n] = data[s['offset']:s['offset'] + n]
    if base is not None and base != preferred:
        if not 0 <= base <= (1 << 32) - size:
            raise ValueError('base outside PE32 address space')
        if not rrva or not rsize or rrva + rsize > size:
            raise ValueError('missing or invalid relocation directory')
        delta = base - preferred
        pos, end = rrva, rrva + rsize
        targets = set()
        records = bytes(image[pos:end])
        while pos < end:
            if end - pos < 8:
                raise ValueError('truncated relocation block')
            page, block = unpack_from('<II', records, pos - rrva)
            if page % 0x1000 or page >= size or block < 8 or block % 2 or pos + block > end:
                raise ValueError('invalid relocation block')
            for at in range(pos + 8, pos + block, 2):
                item = unpack_from('<H', records, at - rrva)[0]
                kind, offset = item >> 12, item & 0xfff
                if kind == 0:
                    continue
                if kind != 3 or page + offset + 4 > size:
                    raise ValueError('unsupported or invalid PE32 relocation')
                target = page + offset
                if offset > 0xffc or any(i in targets for i in range(target, target + 4)):
                    raise ValueError('overlapping or cross-page relocation')
                targets.update(range(target, target + 4))
                val = unpack_from('<I', image, target)[0]
                pack_into('<I', image, target, (val + delta) & 0xffffffff)
            pos += block
    return bytes(image)


def _diff(a, b):
    n = max(len(a), len(b))
    same = sum(x == y for x, y in zip(a, b))
    first = next((i for i, (x, y) in enumerate(zip(a, b)) if x != y), None)
    if first is None and len(a) != len(b):
        first = min(len(a), len(b))
    return dict(reference_size=len(a), candidate_size=len(b), compared_size=n,
                equal_bytes=same, first_difference=first,
                reference_sha256=sha256(a).hexdigest(), candidate_sha256=sha256(b).hexdigest())


def compare(reference, candidate):
    ri, rb, re, _, _ = _metadata(reference)
    ci, cb, ce, _, _ = _metadata(candidate)
    rm, cm = mapped(reference), mapped(candidate)
    loaded = mapped(candidate, rb) if cb != rb else cm
    def section_bytes(image, section):
        return image[section['rva']:section['rva'] + section['virtual_size']]
    def unique(sections):
        result = {}
        for sec in sections:
            if sec['name'] in result:
                raise ValueError('duplicate section name')
            result[sec['name']] = sec
        return result
    left, right = unique(ri['sections']), unique(ci['sections'])
    rows = []
    for name in dict.fromkeys([*left, *right]):
        a, b = left.get(name), right.get(name)
        row = dict(name=name,
                   reference=None if a is None else dict(rva=a['rva'], virtual_size=a['virtual_size']),
                   candidate=None if b is None else dict(rva=b['rva'], virtual_size=b['virtual_size']))
        if a is not None and b is not None:
            row['raw_comparison'] = _diff(section_bytes(rm, a), section_bytes(cm, b))
            row['loaded_comparison'] = _diff(section_bytes(rm, a), section_bytes(loaded, b))
        rows.append(row)
    result = dict(reference_base=rb, candidate_base=cb, reference_entry=re,
                  candidate_entry=ce, sections=rows, relocated_text=None)
    if cb != rb and '.text' in left and '.text' in right:
        result['relocated_text'] = next(r['loaded_comparison'] for r in rows if r['name'] == '.text')
    return result
