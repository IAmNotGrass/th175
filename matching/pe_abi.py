"""Inspect exports and imports of a mapped PE32 image without loading it."""
import struct


def abi(image):
    def get(fmt, off):
        size = struct.calcsize(fmt)
        if off < 0 or off + size > len(image):
            raise ValueError('PE extent outside image')
        return struct.unpack_from(fmt, image, off)

    def string(off):
        if off <= 0 or off >= len(image):
            raise ValueError('invalid string RVA')
        end = image.find(b'\0', off)
        if end < 0:
            raise ValueError('unterminated PE string')
        return image[off:end].decode('ascii', 'backslashreplace')

    if len(image) < 64 or image[:2] != b'MZ':
        raise ValueError('invalid DOS header')
    pe, = get('<I', 60)
    if pe < 64 or image[pe:pe + 4] != b'PE\0\0':
        raise ValueError('invalid PE header')
    machine, = get('<H', pe + 4)
    size, = get('<H', pe + 20)
    opt = pe + 24
    if machine != 0x14c or size < 96 or opt + size > len(image) or get('<H', opt)[0] != 0x10b:
        raise ValueError('expected i386 PE32')
    subsystem, flags = get('<HH', opt + 68)
    count, = get('<I', opt + 92)
    if count > (size - 96) // 8:
        raise ValueError('invalid data directory count')
    def directory(index):
        return get('<II', opt + 96 + 8 * index) if index < count else (0, 0)
    er, es = directory(0)
    ir, ins = directory(1)
    def extent(rva, size):
        if not rva or size < 0 or rva + size > len(image):
            raise ValueError('invalid directory or table extent')
    exports = []
    module = None
    nf = 0
    if er or es:
        extent(er, es)
        if es < 40:
            raise ValueError('truncated export directory')
        name, base, nf, nn, functions, names, ordinals = get('<IIIIIII', er + 12)
        module = string(name)
        if nf:
            extent(functions, nf * 4)
        if nn:
            extent(names, nn * 4)
            extent(ordinals, nn * 2)
        for i in range(nn):
            nrva, = get('<I', names + i * 4)
            index, = get('<H', ordinals + i * 2)
            if index >= nf:
                raise ValueError('invalid export ordinal index')
            rva, = get('<I', functions + index * 4)
            exports.append(dict(name=string(nrva), ordinal=base + index, rva=rva))
    imports = []
    if ir or ins:
        extent(ir, ins)
        pos = ir
        while True:
            if pos + 20 > ir + ins:
                raise ValueError('unterminated import descriptors')
            oft, stamp, chain, name, ft = get('<IIIII', pos)
            pos += 20
            if not (oft or stamp or chain or name or ft):
                break
            if not oft:
                raise ValueError('missing OriginalFirstThunk')
            funcs = []
            for t in range(oft, len(image), 4):
                value, = get('<I', t)
                if value == 0:
                    break
                if value & 0x80000000:
                    if value & 0x7fff0000:
                        raise ValueError('invalid ordinal thunk')
                    funcs.append(dict(ordinal=value & 0xffff))
                else:
                    hint, = get('<H', value)
                    funcs.append(dict(name=string(value + 2), hint=hint))
            else:
                raise ValueError('unterminated import thunks')
            imports.append(dict(dll=string(name), functions=funcs))
    return dict(subsystem=subsystem, dll_characteristics=flags,
                export_module=module, export_slots=nf, exports=exports, imports=imports)
