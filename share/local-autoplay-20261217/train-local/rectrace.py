#!/usr/bin/env python3
"""Decode, summarise and compare th175rec traces (work/oracle/runs/*/trace.bin).

Format: "TH175REC" + u32 version, then records of u8 tag + payload (little endian).
  1 FRAME        u32 frame
  2 MODULE       u8 idx, u32 base, u32 size, str name
  3 NATIVE_DEF   u16 id, u8 module, u32 rva, str name
  4 EXPORT       u16 export
  5 EXPORT_DEF   u16 export, u8 module, str name
  6 NCALL        u16 native, u8 depth, u8 nargs, value*nargs
  7 NRET         u16 native, i32 result, [value if result == 1]
  8 SET          u8 kind (0 set, 1 rawset, 2 newslot, 3 arrayappend), u8 depth,
                 value target, [value key unless arrayappend], value
  9 CALL         u8 depth, value closure, u8 nparams, value*nparams
 10 CALLRET      i32 result, u8 has_value, [value]
 11 WAKE         u8 resumed, [value]
 12 WAKERET      i32 result
 13 TIME         u8 func, u8 thread, u8 module, u64 value
 14 INPUT        u8 func, u8 thread, u8 module, u32 arg, u32 result
 15 THREAD       u32 tid, u8 module, u32 start, u8 caller module
 16 NOTE         str
 17 BLOB         u8 func, u16 len, bytes
 18 THREAD_INDEX u8 index, u32 tid (first time a thread reads the environment)
str = u16 length + bytes. value = u8 kind + payload:
  0 null | 1 int i32 | 2 float u32 bits | 3 bool u8 | 4 string str | 5 ref u32 type, u32 id | 6 other u32 type

Script-visible records (natives, writes, closure calls, wakeups, frames) form
the comparison stream; TIME/INPUT/THREAD are environment and are reported
separately.

Replay files (.th175r, notes/25-replay-mod.md): replay-info checks and
describes one, replay-from-trace makes one from a trace, replay-input turns
one into an input script, replay-diff compares two."""
import argparse
import collections
import hashlib
import json
import mmap
import struct
import sys
from pathlib import Path

FUNCS = ['QPC', 'QPF', 'GetTickCount', 'GetTickCount64', 'GetSystemTimeAsFileTime',
         'GetSystemTimePreciseAsFileTime', 'GetLocalTime', 'GetSystemTime', 'timeGetTime',
         'GetAsyncKeyState', 'GetKeyState', 'GetForegroundWindow', 'GetCursorPos',
         'GetCursorInfo', 'XInputGetState', 'CreateThread']
SET_KINDS = ['set', 'rawset', 'newslot', 'append']
REF_TYPES = {0x20: 'table', 0x40: 'array', 0x80: 'userdata', 0x100: 'closure', 0x200: 'native',
             0x400: 'generator', 0x800: 'userpointer', 0x1000: 'thread', 0x2000: 'funcproto',
             0x4000: 'class', 0x8000: 'instance', 0x10000: 'weakref', 0x20000: 'outer'}


class Reader:
    def __init__(self, data, raw=False):
        self.d, self.p = data, 0
        # raw: values as (kind, a, b) tuples with string bytes, as the recorder
        # hashes them (replay conversion); otherwise friendly Python values.
        self.raw = raw

    def take(self, fmt):
        v = struct.unpack_from(fmt, self.d, self.p)
        self.p += struct.calcsize(fmt)
        return v if len(v) > 1 else v[0]

    def s(self):
        n = self.take('<H')
        b = self.d[self.p:self.p + n]
        self.p += n
        return b.decode('utf-8', 'replace')

    def value(self):
        k = self.take('<B')
        if self.raw:
            if k in (1, 2, 6):
                return (k, self.take('<I'))
            if k == 3:
                return (3, self.take('<B'))
            if k == 4:
                n = self.take('<H')
                b = self.d[self.p:self.p + n]
                self.p += n
                return (4, b)
            if k == 5:
                return (5,) + self.take('<II')
            return (0,)
        if k == 0:
            return None
        if k == 1:
            return self.take('<i')
        if k == 2:
            bits = self.take('<I')
            return {'f': struct.unpack('<f', struct.pack('<I', bits))[0], 'bits': bits}
        if k == 3:
            return bool(self.take('<B'))
        if k == 4:
            return self.s()
        if k == 5:
            ty, oid = self.take('<II')
            return {'ref': REF_TYPES.get(ty, hex(ty)), 'id': oid}
        return {'other': hex(self.take('<I'))}


def records(path, raw=False):
    """Decode a trace. raw=True (replay conversion) keeps native ids and
    returns values as (kind, ...) tuples with string bytes."""
    # Long recordings give traces of several GB: map the file instead of reading it.
    with open(path, 'rb') as f:
        data = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) if f.seek(0, 2) else b''
    if data[:8] != b'TH175REC':
        raise SystemExit(f'{path}: not a th175rec trace')
    r = Reader(data, raw)
    r.p = 12
    modules, natives, exports = {}, {}, {}
    frame = 0
    while r.p < len(data):
        start = r.p
        try:
            tag = r.take('<B')
            if tag == 1:
                frame = r.take('<I')
                yield {'t': 'frame', 'frame': frame}
            elif tag == 2:
                idx, base, size = r.take('<BII')
                modules[idx] = r.s()
                yield {'t': 'module', 'idx': idx, 'name': modules[idx], 'size': size}
            elif tag == 3:
                nid, mod, rva = r.take('<HBI')
                name = r.s()
                natives[nid] = f'{name or "?"}@{modules.get(mod, mod)}+{rva:#x}'
                yield {'t': 'native_def', 'id': nid, 'name': natives[nid]}
            elif tag == 4:
                e = r.take('<H')
                yield {'t': 'export', 'frame': frame, 'name': exports.get(e, e)}
            elif tag == 5:
                e, mod = r.take('<HB')
                exports[e] = f'{modules.get(mod, mod)}:{r.s()}'
                yield {'t': 'export_def', 'id': e, 'name': exports[e]}
            elif tag == 6:
                nid, dep, n = r.take('<HBB')
                rec = {'t': 'ncall', 'frame': frame, 'native': natives.get(nid, nid), 'depth': dep,
                       'args': [r.value() for _ in range(min(n, 32))]}
                if raw:
                    rec['nid'] = nid
                yield rec
            elif tag == 7:
                nid, res = r.take('<Hi')
                rec = {'t': 'nret', 'frame': frame, 'native': natives.get(nid, nid), 'r': res,
                       'value': r.value() if res == 1 else None}
                if raw:
                    rec['nid'] = nid
                yield rec
            elif tag == 8:
                kind, dep = r.take('<BB')
                target = r.value()
                key = r.value() if kind != 3 else None
                yield {'t': 'set', 'frame': frame, 'kind': SET_KINDS[kind], 'depth': dep,
                       'target': target, 'key': key, 'value': r.value()}
            elif tag == 9:
                dep = r.take('<B')
                clo = r.value()
                n = r.take('<B')
                yield {'t': 'call', 'frame': frame, 'depth': dep, 'closure': clo,
                       'args': [r.value() for _ in range(min(n, 32))]}
            elif tag == 10:
                res, has = r.take('<iB')
                yield {'t': 'callret', 'frame': frame, 'r': res, 'value': r.value() if has else None}
            elif tag == 11:
                resumed = r.take('<B')
                yield {'t': 'wake', 'frame': frame, 'value': r.value() if resumed else None}
            elif tag == 12:
                yield {'t': 'wakeret', 'frame': frame, 'r': r.take('<i')}
            elif tag == 13:
                f, th, mod, v = r.take('<BBBQ')
                yield {'t': 'time', 'frame': frame, 'func': FUNCS[f], 'thread': th,
                       'module': modules.get(mod, mod), 'value': v}
            elif tag == 14:
                f, th, mod, arg, res = r.take('<BBBII')
                yield {'t': 'input', 'frame': frame, 'func': FUNCS[f], 'thread': th,
                       'module': modules.get(mod, mod), 'arg': arg, 'result': res}
            elif tag == 15:
                tid, mod, fn, caller = r.take('<IBIB')
                yield {'t': 'thread', 'frame': frame, 'tid': tid, 'module': modules.get(mod, mod),
                       'start': fn, 'caller': modules.get(caller, caller)}
            elif tag == 16:
                yield {'t': 'note', 'frame': frame, 'text': r.s()}
            elif tag == 17:
                f, n = r.take('<BH')
                b = r.d[r.p:r.p + n]
                r.p += n
                yield {'t': 'blob', 'frame': frame, 'func': FUNCS[f], 'hex': b.hex()}
            elif tag == 18:
                idx, tid = r.take('<BI')
                yield {'t': 'thread_index', 'frame': frame, 'index': idx, 'tid': tid}
            else:
                raise ValueError(f'unknown tag {tag}')
        except (struct.error, ValueError, IndexError) as exc:
            yield {'t': 'truncated', 'offset': start, 'error': str(exc)}
            return


SCRIPT = {'frame', 'ncall', 'nret', 'set', 'call', 'callret', 'wake', 'wakeret'}


def summary(path):
    counts = collections.Counter()
    native_calls = collections.Counter()
    env = collections.Counter()
    frames = 0
    for rec in records(path):
        counts[rec['t']] += 1
        if rec['t'] == 'frame':
            frames = rec['frame']
        elif rec['t'] == 'ncall':
            native_calls[rec['native']] += 1
        elif rec['t'] in ('time', 'input'):
            env[(rec['func'], rec['module'], rec['thread'])] += 1
    print(f'{path}: {frames} frames')
    for k, v in counts.most_common():
        print(f'  {k:12s} {v}')
    print('top natives:')
    for k, v in native_calls.most_common(25):
        print(f'  {v:8d} {k}')
    print('environment reads (func, module, thread):')
    for k, v in env.most_common(30):
        print(f'  {v:8d} {k}')


# Natives whose integer result is a heap pointer used as an opaque handle.
HANDLE_NATIVES = {'_vspace_regist'}


class Canon:
    """Rename object ids and pointer handles by first appearance, so streams
    from different processes (or the port) compare by structure."""

    def __init__(self, port=False, resolver_lifetimes=True):
        self.refs, self.handles = {}, {}
        self.next_ref = self.next_handle = 0
        # Port mode: natives are matched by name (the original's names carry
        # @module+rva, the host's do not) and native closures in values are
        # named by the slot they were registered under.
        self.port = port
        self.resolver_lifetimes = resolver_lifetimes
        self.native_names = {}

    def learn(self, rec):
        v, k = rec.get('value'), rec.get('key')
        if rec['t'] == 'set' and isinstance(v, dict) and v.get('ref') == 'native' and isinstance(k, str):
            self.native_names[v['id']] = k

    def fresh_ref(self, raw):
        self.next_ref += 1
        self.refs[raw] = self.next_ref

    def value(self, v):
        if isinstance(v, dict) and 'ref' in v:
            if self.port and v['ref'] == 'native' and v['id'] in self.native_names:
                return {'native': self.native_names[v['id']]}
            if v['id'] not in self.refs:
                self.fresh_ref(v['id'])
            return {'ref': v['ref'], 'id': self.refs[v['id']]}
        if isinstance(v, int) and not isinstance(v, bool) and v in self.handles:
            return {'handle': self.handles[v]}
        return v

    def record(self, rec):
        rec = dict(rec)
        self.learn(rec)
        if self.port and 'native' in rec:
            rec['native'] = str(rec['native']).split('@')[0]
        # Returning 0 and returning 1 with null are the same to the script.
        if self.port and rec['t'] == 'nret' and rec['r'] == 1 and rec['value'] is None:
            rec['r'] = 0
        native = str(rec['native']).partition('@')[0] if rec['t'] == 'nret' else None
        if native in HANDLE_NATIVES and isinstance(rec['value'], int):
            self.next_handle += 1
            self.handles[rec['value']] = self.next_handle  # a new lifetime even if the value repeats
        # Native objects behind userpointers are freed by the kernel allocator,
        # which the recorder cannot see. The CGS factory always allocates a resolver.
        v = rec.get('value')
        new_object = (self.resolver_lifetimes and native == '_cgs_create_resolver') or (
            rec['t'] == 'set' and rec['kind'] == 'newslot')
        if new_object and isinstance(v, dict) and v.get('ref') == 'userpointer':
            self.fresh_ref(v['id'])
        for key in ('value', 'target', 'key', 'closure'):
            if key in rec:
                rec[key] = self.value(rec[key])
        if 'args' in rec:
            rec['args'] = [self.value(a) for a in rec['args']]
        return rec


def comparable_records(path, until, port, canon):
    started = not port
    for rec in records(path):
        if rec['t'] not in SCRIPT:
            continue
        if until is not None and rec.get('frame', 0) > until:
            return
        if not started:
            if rec['t'] == 'call' and rec['depth'] == 0:
                started = True
            else:
                canon.learn(rec)
                continue
        # Registering natives and declaring class members is setup, not
        # behaviour: the host may build classes lazily where the original
        # plugins built them at init.
        if port and rec['t'] == 'set' and ((isinstance(rec.get('value'), dict) and rec['value'].get('ref') == 'native')
                                            or (isinstance(rec.get('target'), dict) and rec['target'].get('ref') == 'class')):
            canon.learn(rec)
            continue
        yield rec


def take_removal_run(first, source):
    """Buffer adjacent removes at the same frame and depth in their original order."""
    frame, depth, native = first['frame'], first['depth'], first['native']
    run, row = [], first
    while (row is not None and row['t'] == 'ncall' and row['native'] == native
           and row['frame'] == frame and row['depth'] == depth):
        body, nesting = [row], 1
        row = next(source, None)
        while row is not None and row['frame'] == frame:
            body.append(row)
            nesting += (row['t'] == 'ncall') - (row['t'] == 'nret')
            row = next(source, None)
            if nesting == 0:
                break
        run.append(body)
    return run, row


def reserve_destructor_ids(run, canon):
    """Name first-seen closures by their known owners before comparing permutations.

    Only consider batches with a single successful callback per remove and no
    traced side effects. Keep shared closure identities and existing ids.
    """
    by_owner = {}
    for body in run:
        if len(body) != 4:
            return
        remove, call, returned, done = body
        if (call['t'] != 'call' or call['depth'] != remove['depth'] + 1
                or returned['t'] != 'callret' or returned['r'] != 0 or returned['value'] is not None
                or done['t'] != 'nret' or done['native'] != remove['native']
                or done['r'] != 0 or len(remove['args']) != 2 or len(call['args']) != 1):
            return
        root, handle = remove['args']
        owner, = call['args']
        if not all(isinstance(v, dict) and v.get('ref') == kind and v['id'] in canon.refs
                   for v, kind in ((root, 'table'), (handle, 'userpointer'), (owner, 'table'))):
            return
        closure = call['closure']
        owner_id = canon.refs[owner['id']]
        if not isinstance(closure, dict) or closure.get('ref') != 'closure' or owner_id in by_owner:
            return
        by_owner[owner_id] = closure['id']
    for owner_id in sorted(by_owner):
        raw_id = by_owner[owner_id]
        if raw_id not in canon.refs:
            canon.fresh_ref(raw_id)


def script_stream(path, until=None, port=False, *, resolver_lifetimes=True):
    """Canonical script records. Port comparison starts at the boot script."""
    canon = Canon(port, resolver_lifetimes)
    source = comparable_records(path, until, port, canon)
    if not port:
        yield from map(canon.record, source)
        return
    row = next(source, None)
    while row is not None:
        if row['t'] == 'ncall' and row['native'].partition('@')[0] == '_gameobject_remove':
            run, row = take_removal_run(row, source)
            if len(run) > 1:
                reserve_destructor_ids(run, canon)
            for body in run:
                yield from map(canon.record, body)
        else:
            yield canon.record(row)
            row = next(source, None)


def take_call_run(first, it):
    """Consume a run of consecutive calls to first's native (each ncall up to its
    nret at the same depth). Returns (sorted call texts, next record)."""
    native, depth, run, cur = first['native'], first['depth'], [], first
    while cur is not None and cur['t'] == 'ncall' and cur['native'] == native and cur['depth'] == depth:
        call = [json.dumps(cur, sort_keys=True)]
        while True:
            nxt = next(it, None)
            if nxt is None:
                break
            call.append(json.dumps(nxt, sort_keys=True))
            if nxt['t'] == 'nret' and nxt['native'] == native and len(call) and nxt.get('frame') == cur.get('frame'):
                break
        run.append('\n'.join(call))
        cur = next(it, None)
    return sorted(run), cur


def close(x, y, ulps, misses):
    """Structural equality, allowing floats `ulps` apart (counted in misses)."""
    if isinstance(x, dict) and isinstance(y, dict):
        if 'bits' in x and 'bits' in y:
            if x['bits'] == y['bits']:
                return True
            bx, by = x['bits'], y['bits']
            if ulps and (bx ^ by) >> 31 == 0 and abs(bx - by) <= ulps:
                misses[0] += 1
                return True
            return False
        return x.keys() == y.keys() and all(close(x[k], y[k], ulps, misses) for k in x)
    if isinstance(x, list) and isinstance(y, list):
        return len(x) == len(y) and all(close(i, j, ulps, misses) for i, j in zip(x, y))
    return x == y


def compare(a, b, until=None, context=6, port=False, ulps=0, allow_reorder=False):
    sa, sb = script_stream(a, until, port), script_stream(b, until, port)
    history = collections.deque(maxlen=context)
    n = reordered = 0
    misses = [0]
    reordered_by = collections.Counter()
    ra, rb = next(sa, None), next(sb, None)
    while ra is not None and rb is not None:
        # With --allow-reorder, a run of calls to one native that differs only in
        # order is accepted (counted). Off by default since the host's tables start
        # at 32 nodes like the original's (notes/22 round 13): every recording now
        # matches without it, so a reordering is a real difference again.
        if ra != rb and close(ra, rb, ulps, misses):
            ra = rb
        if port and allow_reorder and ra != rb and ra['t'] == rb['t'] == 'ncall' and ra['native'] == rb['native']:
            run_a, next_a = take_call_run(ra, sa)
            run_b, next_b = take_call_run(rb, sb)
            if run_a == run_b:
                reordered += 1
                reordered_by[ra['native']] += 1
                n += 2 * len(run_a)
                ra, rb = next_a, next_b
                continue
            print(f'calls to {ra["native"]} differ beyond order at script record {n} (frame {ra.get("frame")})')
            for x, y in zip(run_a, run_b):
                if x != y:
                    print(' A:', x[:600]); print(' B:', y[:600]); break
            else:
                print(f' run lengths {len(run_a)} vs {len(run_b)}')
            return 1
        if ra != rb:
            print(f'first divergence at script record {n} (frame {ra.get("frame")} vs {rb.get("frame")})')
            for h in history:
                print('   ', json.dumps(h, ensure_ascii=False))
            print(' A:', json.dumps(ra, ensure_ascii=False))
            print(' B:', json.dumps(rb, ensure_ascii=False))
            if reordered or misses[0]:
                print(f'({reordered} call runs matched only after reordering, {misses[0]} floats within {ulps} ulp)')
            if reordered_by:
                print('reordered runs by native:', dict(reordered_by.most_common()))
            return 1
        history.append(ra)
        n += 1
        ra, rb = next(sa, None), next(sb, None)
    note = f' ({reordered} call runs matched only after reordering, {misses[0]} floats within {ulps} ulp)' if reordered or misses[0] else ''
    if ra is not None or rb is not None:
        print(f'streams agree for {n} records{note}, then one ends: A={ra} B={rb}')
        return 1
    print(f'identical: {n} script records{note}')
    return 0


# Natives whose recorded results a replay feeds back: the audio clock and liquid
# queries. A port-only entry is possible too (the recorder ignores stream names
# it does not know); the port then counts disagreements ("SHADOW" lines).
STREAM_NATIVES = {'_audio_get_position', '_audio_get_freqamount', '_audio_get_looptimes', '_system_get_systemmetrics',
                  '_liquid_hitcount', '_liquid_hittest', '_liquid_get_dynamiccount', '_liquid_get_staticcount',
                  '_liquid_kill'}


def runs(frames):
    """Consecutive frame runs as (start, length)."""
    out, start, prev = [], None, None
    for f in sorted(frames):
        if prev is not None and f == prev + 1:
            prev = f
            continue
        if start is not None:
            out.append((start, prev - start + 1))
        start = prev = f
    if start is not None:
        out.append((start, prev - start + 1))
    return out


RAW_CHANNELS = {'GetAsyncKeyState': 0, 'GetKeyState': 256, 'GetForegroundWindow': 512}
MAX_RAW_CHANGES = 1 << 20


class RawKeys:
    def __init__(self):
        self.frame = None
        self.counts = {}
        self.previous = {}
        self.changes = None

    def feed(self, record):
        if record['module'] != 'input.avs' or record['func'] not in RAW_CHANNELS:
            return
        frame, value = record['frame'], record['result']
        if self.changes is None:
            self.changes = []
        if frame != self.frame:
            self.counts.clear()
            self.frame = frame
        channel = RAW_CHANNELS[record['func']] + (record['arg'] & 0xff)
        ordinal = self.counts[channel] = self.counts.get(channel, 0) + 1
        if value != self.previous.get(channel, 0):
            self.changes.append((frame, channel, ordinal, value))
            self.previous[channel] = value


def raw_key_lines(changes):
    if changes is not None:
        yield 'K'
        for frame, channel, ordinal, value in changes:
            yield f'K {frame} {channel} {ordinal} {value}'


def plang_event(native):
    return native.startswith('getevent@plang.avs+')


def input_script(path):
    """Turn the environment reads of a recorded run into a synthetic input
    script for run_recorder.py --input: keyboard runs and the controller states
    (PAD for slot 0, PAD1-PAD3), the first read of each slot in each frame."""
    held = collections.defaultdict(set)   # vk -> frames held
    pads = {}
    last_xinput = None
    unfocused = set()   # frames where input.avs saw another foreground window
    stream = []         # recorded native results in call order
    raw_keys = RawKeys()
    for rec in records(path):
        if rec['t'] == 'nret' and rec['r'] == 1:
            native = str(rec['native'])
            name = native.partition('@')[0]
            if name not in STREAM_NATIVES and not plang_event(native):
                continue
            v = rec['value']
            if isinstance(v, dict) and 'bits' in v:
                stream.append(f"S {name} f {v['bits']:08x}")
            elif isinstance(v, bool):
                stream.append(f'S {name} b {int(v)}')
            elif isinstance(v, int):
                stream.append(f'S {name} i {v}')
        elif rec['t'] == 'input':
            raw_keys.feed(rec)
            if rec['func'] == 'GetForegroundWindow' and rec['module'] == 'input.avs' and not rec['result']:
                unfocused.add(rec['frame'])
            if rec['func'] in ('GetAsyncKeyState', 'GetKeyState') and rec['result'] & 0x8000 and rec['frame'] not in unfocused:
                held[rec['arg'] & 0xFF].add(rec['frame'])
            last_xinput = rec if rec['func'] == 'XInputGetState' else None
        elif rec['t'] == 'blob' and rec['func'] == 'XInputGetState' and last_xinput and last_xinput['arg'] < 4:
            pads.setdefault((last_xinput['frame'], last_xinput['arg']), rec['hex'])
    events = [(f, f'0x{vk:02x}', n) for vk, frames in held.items() for f, n in runs(frames)]
    events += [(f, 'UNFOCUS', n) for f, n in runs(unfocused)]
    lines = [f'# from {path}'] + [f'{f} {key} {n}' for f, key, n in sorted(events)]
    lines += [f'{f} PAD{slot or ""} {pads[f, slot]}' for f, slot in sorted(pads)]
    lines += raw_key_lines(raw_keys.changes)
    lines += stream
    return '\n'.join(lines) + '\n'


# ---------------------------------------------------------------- replay files
# Format: tools/recorder/replay.h and notes/25-replay-mod.md. A replay holds
# what rectrace.py input extracts from a trace (keys, controllers, window focus,
# result streams) plus a header: game version, starting save, determinism pins.

REPLAY_MAGIC = b'TH175RPL'
REPLAY_FORMAT = 2          # written with a VBND chunk; format 1 (no VBND) is still read
VBND_WORDS = 6             # frame, vspace constructor argument, bounds [0x19..0x1c]
SYNC_INTERVAL = 60
SAVE_ABSENT = 0xFFFFFFFF
PIN_NAMES = ['loads', 'clock', 'fps', 'random', 'globals', 'cursor', 'nodinput', 'audio']
PIN_DEFAULT = 0xFF
FLAG_NAMES = ['converted', 'steam', 'scripted', 'partial', 'liquid-sync']
GAME_FILES = ('game.exe', 'data.cga', 'data.cgb')
SAVE_FILES = ('save.dat', 'system.dat')
STEAM_GAME = Path.home() / '.local/share/Steam/steamapps/common/th175'
# Natives the replay player feeds back (recorder.c stream_natives); a superset
# of STREAM_NATIVES, which the port host's input scripts use.
REPLAY_STREAMS = ('_audio_get_position', '_audio_get_freqamount', '_audio_get_looptimes',
                  '_liquid_hitcount', '_liquid_kill', '_liquid_hittest', '_liquid_get_dynamiccount',
                  '_liquid_get_staticcount', '_audio_is_playing', 'is_playing', '_system_get_systemmetrics',
                  '_system_is_fullscreen', '_system_get_fileattributes', '_system_get_fileattributesraw',
                  '_system_get_env', '_input_get_char', '_input_get_devicename', '_keybuffer_getchar',
                  '_keybuffer_getevent')
CODE_UNFOCUS = 0x100


class ReplayError(Exception):
    pass


def crc32(data):
    import zlib
    return zlib.crc32(data) & 0xFFFFFFFF


def _var(b, v):
    while v >= 0x80:
        b.append((v & 0x7F) | 0x80)
        v >>= 7
    b.append(v)


class _Rd:
    def __init__(self, d):
        self.d, self.p = d, 0

    def take(self, n):
        if self.p + n > len(self.d):
            raise ReplayError('truncated chunk')
        b = self.d[self.p:self.p + n]
        self.p += n
        return b

    def u(self, fmt):
        v = struct.unpack_from(fmt, self.take(struct.calcsize(fmt)))
        return v if len(v) > 1 else v[0]

    def var(self):
        v = shift = 0
        while True:
            c = self.take(1)[0]
            v |= (c & 0x7F) << shift
            if not c & 0x80:
                return v
            shift += 7
            if shift > 28:
                raise ReplayError('bad varint')

    def s(self):
        return self.take(self.u('<H'))


def zigzag(v):
    return ((v << 1) ^ (v >> 31)) & 0xFFFFFFFF


def unzigzag(z):
    v = (z >> 1) ^ -(z & 1)
    return v - (1 << 32) if v >= 1 << 31 else v


def lz4_decompress(src, size):
    """An LZ4 block (no frame) of `size` bytes."""
    out, i, n = bytearray(), 0, len(src)
    while i < n:
        t = src[i]; i += 1
        lit = t >> 4
        if lit == 15:
            while True:
                if i >= n:
                    raise ReplayError('truncated LZ4 block')
                c = src[i]; i += 1; lit += c
                if c != 255:
                    break
        if lit > n - i or len(out) + lit > size:
            raise ReplayError('bad LZ4 literals')
        out += src[i:i + lit]; i += lit
        if i == n:
            break
        if n - i < 2:
            raise ReplayError('truncated LZ4 block')
        off = src[i] | src[i + 1] << 8; i += 2
        ml = t & 15
        if ml == 15:
            while True:
                if i >= n:
                    raise ReplayError('truncated LZ4 block')
                c = src[i]; i += 1; ml += c
                if c != 255:
                    break
        ml += 4
        if not off or off > len(out) or len(out) + ml > size:
            raise ReplayError('bad LZ4 match')
        for _ in range(ml):
            out.append(out[-off])
    if len(out) != size:
        raise ReplayError('LZ4 block has the wrong size')
    return bytes(out)


def lz4_compress(src):
    """A valid LZ4 block for `src` (greedy, one probe per position)."""
    n, out, table, anchor, i = len(src), bytearray(), {}, 0, 0

    def length(v):
        while v >= 255:
            out.append(255); v -= 255
        out.append(v)
    if n >= 13:
        limit, end = n - 12, n - 5
        while i < limit:
            word = src[i:i + 4]
            ref = table.get(word)
            table[word] = i
            if ref is not None and i - ref <= 65535:
                ln = 4
                while i + ln < end and src[ref + ln] == src[i + ln]:
                    ln += 1
                lit, ml = i - anchor, ln - 4
                out.append(min(lit, 15) << 4 | min(ml, 15))
                if lit >= 15:
                    length(lit - 15)
                out += src[anchor:i]
                out += struct.pack('<H', i - ref)
                if ml >= 15:
                    length(ml - 15)
                i += ln; anchor = i
            else:
                i += 1
    lit = n - anchor
    out.append(min(lit, 15) << 4)
    if lit >= 15:
        length(lit - 15)
    out += src[anchor:]
    return bytes(out)


def decode_vbnd(body, legacy_extent=False):
    """VBND chunk → [(frame, argument, left, right, top, bottom)] (tools/recorder/replay.h)."""
    ver, n, raw_n, method = struct.unpack_from('<4I', body)
    if ver != 1 or method not in (0, 1) or n > 1 << 24 or raw_n != n * VBND_WORDS * 4:
        raise ReplayError('unsupported VBND chunk')
    raw = lz4_decompress(body[16:], raw_n) if method else body[16:]
    if len(raw) != raw_n:
        raise ReplayError('wrong VBND raw size')
    prev, out = [0] * VBND_WORDS, []
    for i in range(n):
        rec = []
        for w in range(VBND_WORDS):
            z = 0
            for k in range(4):
                z |= raw[(w * 4 + k) * n + i] << (8 * k)
            prev[w] = (prev[w] + ((z >> 1) ^ -(z & 1))) & 0xFFFFFFFF
            rec.append(prev[w])
        if legacy_extent:
            rec[3] = (rec[3] + rec[2]) & 0xffffffff
            rec[5] = (rec[5] + rec[4]) & 0xffffffff
        out.append(tuple(rec))
    return out


def encode_vbnd(records):
    n = len(records)
    raw = bytearray(n * VBND_WORDS * 4)
    prev = [0] * VBND_WORDS
    for i, rec in enumerate(records):
        for w in range(VBND_WORDS):
            d = (rec[w] - prev[w]) & 0xFFFFFFFF
            prev[w] = rec[w]
            z = ((d << 1) ^ (0xFFFFFFFF if d >> 31 else 0)) & 0xFFFFFFFF
            for k in range(4):
                raw[(w * 4 + k) * n + i] = (z >> (8 * k)) & 0xFF
    return struct.pack('<4I', 1, n, len(raw), 1) + lz4_compress(bytes(raw))


def read_replay(path):
    """Decode and check a replay file. Raises ReplayError if it is not sound."""
    d = Path(path).read_bytes()
    if d[:8] != REPLAY_MAGIC:
        raise ReplayError('not a th175 replay file')
    fmt_ver = struct.unpack_from('<I', d, 8)[0]
    if fmt_ver not in (1, REPLAY_FORMAT):
        raise ReplayError(f'unsupported format version {fmt_ver}')
    out = {'format': fmt_ver, 'bytes': len(d), 'chunks': [], 'keys': [], 'raw_keys': None, 'pads': [], 'streams': {},
           'sync': [], 'game': [], 'saves': [], 'info': None, 'vbnd': None, 'dinput': None}
    p, ended = 12, False
    while p < len(d):
        if p + 8 > len(d):
            raise ReplayError('truncated chunk header')
        tag, n = d[p:p + 4].decode('latin-1'), struct.unpack_from('<I', d, p + 4)[0]
        if p + 8 + n > len(d):
            raise ReplayError(f'truncated {tag} chunk')
        body = d[p + 8:p + 8 + n]
        out['chunks'].append((tag, n))
        r = _Rd(body)
        if tag == 'END ':
            if n != 4 or struct.unpack('<I', body)[0] != crc32(d[:p]):
                raise ReplayError('checksum mismatch (damaged file)')
            if p + 12 != len(d):
                raise ReplayError('data after END')
            ended = True
            break
        if tag == 'INFO':
            ver, pins, frames, flags = r.u('<IIII')
            t = r.u('<6H')
            out['info'] = {'recorder': ver, 'pins': pins, 'frames': frames, 'flags': flags,
                           'time': '%04d-%02d-%02d %02d:%02d:%02d' % t}
        elif tag == 'GAME':
            for _ in range(r.u('<I')):
                name = r.s().decode('utf-8', 'replace')
                size = r.u('<Q')
                out['game'].append({'name': name, 'size': size, 'sha256': r.take(32).hex()})
        elif tag == 'SAVE':
            for _ in range(r.u('<I')):
                name = r.s().decode('utf-8', 'replace')
                size = r.u('<I')
                sha = r.take(32).hex()
                embedded = r.u('<B')
                data = r.take(size) if embedded and size != SAVE_ABSENT else None
                if data is not None and hashlib.sha256(data).hexdigest() != sha:
                    raise ReplayError(f'embedded {name} does not match its hash')
                out['saves'].append({'name': name, 'size': None if size == SAVE_ABSENT else size,
                                     'sha256': None if size == SAVE_ABSENT else sha, 'data': data})
        elif tag == 'KEYS':
            start = 0
            for _ in range(r.u('<I')):
                start += r.var()
                out['keys'].append((start, r.var(), r.var()))
        elif tag == 'KRAW':
            count = r.u('<I')
            if out['raw_keys'] is not None or count > MAX_RAW_CHANGES:
                raise ReplayError('invalid KRAW chunk')
            out['raw_keys'] = []
            frame, previous = 0, {}
            for _ in range(count):
                frame += r.var()
                channel, packed = r.var(), r.u('<B')
                if packed == 0x80:
                    ordinal, value = r.var(), r.var()
                elif packed < 0x40:
                    ordinal, value = (packed >> 2) + 1, packed & 3
                else:
                    raise ReplayError('invalid KRAW sample')
                if (frame > 0xffffffff or channel >= 513 or not ordinal or value > 0xffff
                        or (channel == 512 and value not in (0, 2))
                        or (frame, ordinal) <= previous.get(channel, (-1, 0))):
                    raise ReplayError('invalid or out-of-order KRAW sample')
                previous[channel] = (frame, ordinal)
                out['raw_keys'].append((frame, channel, ordinal, (value >> 1) | ((value & 1) << 15)))
            if r.p != len(body):
                raise ReplayError('unexpected data in KRAW chunk')
        elif tag == 'PADS':
            at = 0
            for _ in range(r.u('<I')):
                at += r.var()
                sl = r.u('<B')
                out['pads'].append((at, sl & 0x7F, r.take(16).hex() if sl & 0x80 else None))
        elif tag == 'STRM':
            name = r.s().decode('utf-8', 'replace')
            calls, nruns = r.u('<II')
            vals = []
            for _ in range(nruns):
                rep, ty = r.var(), chr(r.u('<B'))
                if ty == 'i':
                    v = unzigzag(r.var())
                elif ty == 'f':
                    v = r.u('<I')
                elif ty == 'b':
                    v = r.u('<B')
                elif ty == 's':
                    v = r.s()
                elif ty in 'nk':
                    v = None
                else:
                    raise ReplayError(f'unknown stream value type {ty!r}')
                vals.extend([(ty, v)] * rep)
            if len(vals) != calls:
                raise ReplayError(f'stream {name}: {len(vals)} values, header says {calls}')
            out['streams'][name] = vals
        elif tag == 'VBND':
            if out['info'] is None or out['vbnd'] is not None:
                raise ReplayError('VBND before INFO or duplicate VBND')
            # Windows width/height VBND preceded SYNC. Upstream absolute
            # bounds followed it. New recorder builds explicitly mark 0x20.
            legacy = not (out['info']['flags'] & 0x20) and not any(t == 'SYNC' for t, _ in out['chunks'])
            out['vbnd'] = decode_vbnd(body, legacy_extent=legacy)
            # Preserve the autoplay API without writing a duplicate STRM.
            values = []
            for row in out['vbnd']:
                for v in (row[0], 0, *row[1:]):
                    values.append(('i', v - (1 << 32) if v >> 31 else v))
            out['streams']['_vspace_initial_bounds'] = values
        elif tag == 'DINP':
            # DirectInput controllers (recorder dinput_replay.h): devices' DIDEVICEINSTANCEW,
            # then results that changed, per device and method, keyed by call number.
            if r.u('<I') != 1:
                raise ReplayError('unknown DINP version')
            devices, raw = [], []
            for _ in range(r.u('<I')):
                inst = r.take(r.u('<I'))
                # DIDEVICEINSTANCEA is 580 bytes (input.avs uses IDirectInput8A), the W one 1,100.
                name = inst[40:40 + 520].decode('utf-16-le', 'replace').split('\0')[0] if len(inst) >= 1100 else inst[40:300].split(b'\0')[0].decode('latin-1')
                devices.append(name)
                raw.append(bytes(inst))
            results = collections.Counter()
            entries, last = [], collections.defaultdict(int)
            for _ in range(r.u('<I')):
                dev, method = r.u('<BB')
                call = last[dev, method] + r.var()
                last[dev, method] = call
                hr = r.u('<I')
                data = bytes(r.take(r.var()))
                entries.append((dev, method, call, hr, data))
                results[method] += 1
            out['dinput'] = {'devices': devices, 'raw': raw, 'entries': entries, 'results': dict(results)}
        elif tag == 'SYNC':
            interval, n_sync = r.u('<II')
            out['sync_interval'] = interval
            out['sync'] = [r.u('<I') for _ in range(n_sync)]
        p += 8 + n
    if not ended:
        raise ReplayError('no END chunk (incomplete file)')
    if out['info'] is None:
        raise ReplayError('no INFO chunk')
    return out


def encode_replay(info, game, saves, keys, pads, streams, sync, raw_keys=None, vbnd=None):
    """Bytes of a replay file; same layout as recorder.c write_replay (format 2
    with VBND when `vbnd` holds the entity bounds, else format 1)."""
    initial = streams.get('_vspace_initial_bounds')
    if vbnd is None and initial:
        if len(initial) % 7 or len(initial) // 7 > 1 << 20 or any(t != 'i' for t, _ in initial):
            raise ReplayError('invalid vspace initial-state stream')
        vbnd = [tuple(initial[i+k][1] & 0xffffffff for k in (0, 2, 3, 4, 5, 6))
                for i in range(0, len(initial), 7)]
    out = bytearray(REPLAY_MAGIC + struct.pack('<I', REPLAY_FORMAT if vbnd is not None else 1))

    def chunk(tag, body):
        out.extend(tag.encode() + struct.pack('<I', len(body)) + bytes(body))

    t = info.get('time_tuple', (0, 0, 0, 0, 0, 0))
    chunk('INFO', struct.pack('<IIII6H', info.get('recorder', 0), info['pins'], info['frames'], info['flags'], *t))
    b = bytearray(struct.pack('<I', len(game)))
    for g in game:
        b += struct.pack('<H', len(g['name'])) + g['name'].encode() + struct.pack('<Q', g['size']) + bytes.fromhex(g['sha256'])
    chunk('GAME', b)
    b = bytearray(struct.pack('<I', len(saves)))
    for sv in saves:
        b += struct.pack('<H', len(sv['name'])) + sv['name'].encode()
        if sv['data'] is None:
            b += struct.pack('<I', SAVE_ABSENT) + bytes(32) + b'\0'
        else:
            b += struct.pack('<I', len(sv['data'])) + hashlib.sha256(sv['data']).digest() + b'\1' + sv['data']
    chunk('SAVE', b)
    b = bytearray(struct.pack('<I', len(keys)))
    prev = 0
    for f, code, hold in keys:
        _var(b, f - prev)
        _var(b, code)
        _var(b, hold)
        prev = f
    chunk('KEYS', b)
    if raw_keys is not None:
        if len(raw_keys) > MAX_RAW_CHANGES:
            raise ReplayError('too many exact input changes')
        b = bytearray(struct.pack('<I', len(raw_keys)))
        prev = 0
        for frame, channel, ordinal, raw in raw_keys:
            _var(b, frame - prev)
            _var(b, channel)
            prev = frame
            value = ((raw << 1) & 0xffff) | (raw >> 15)
            if ordinal <= 16 and value <= 3:
                b.append(((ordinal - 1) << 2) | value)
            else:
                b.append(0x80)
                _var(b, ordinal)
                _var(b, value)
        chunk('KRAW', b)
    b = bytearray(struct.pack('<I', len(pads)))
    prev = 0
    for f, slot, state in pads:
        _var(b, f - prev)
        prev = f
        b.append(slot | (0x80 if state is not None else 0))
        if state is not None:
            b += bytes.fromhex(state)
    chunk('PADS', b)
    for name in (*REPLAY_STREAMS, 'getevent'):
        vals = streams.get(name)
        if not vals:
            continue
        runs = []
        for v in vals:
            if runs and runs[-1][1] == v:
                runs[-1][0] += 1
            else:
                runs.append([1, v])
        b = bytearray(struct.pack('<H', len(name)) + name.encode() + struct.pack('<II', len(vals), len(runs)))
        for rep, (ty, v) in runs:
            _var(b, rep)
            b.append(ord(ty))
            if ty == 'i':
                _var(b, zigzag(v))
            elif ty == 'f':
                b += struct.pack('<I', v)
            elif ty == 'b':
                b.append(v)
            elif ty == 's':
                b += struct.pack('<H', len(v)) + v
        chunk('STRM', b)
    chunk('SYNC', struct.pack('<II', SYNC_INTERVAL, len(sync)) + b''.join(struct.pack('<I', h) for h in sync))
    if vbnd is not None:
        chunk('VBND', encode_vbnd(vbnd))
    chunk('END ', struct.pack('<I', crc32(bytes(out))))
    return bytes(out)


class SyncHash:
    """The recorder's per-interval FNV-1a over native results (recorder.c sync_result)."""

    def __init__(self):
        self.h, self.out = 2166136261, []

    def w(self, x):
        self.h = ((self.h ^ (x & 0xFFFFFFFF)) * 16777619) & 0xFFFFFFFF

    def result(self, nid, r, value, handle):
        self.w(nid)
        self.w(r)
        if r != 1:
            return
        kind = value[0]
        self.w(kind)
        if kind == 1:
            if not handle:
                self.w(value[1])
        elif kind in (2, 3, 5, 6):
            self.w(value[1])
        elif kind == 4:
            self.w(len(value[1]))
            for c in value[1]:
                self.w(c)

    def close(self):
        self.out.append(self.h)
        self.h = 2166136261


def stream_value(v):
    """A raw trace value as a replay stream value."""
    kind = v[0]
    if kind == 0:
        return ('n', None)
    if kind == 1:
        return ('i', v[1] - (1 << 32) if v[1] >= 1 << 31 else v[1])
    if kind == 2:
        return ('f', v[1])
    if kind == 3:
        return ('b', 1 if v[1] else 0)
    if kind == 4:
        return ('s', v[1])
    return ('k', None)


def replay_body_from_trace(path):
    """Keys, controller changes, streams, sync hashes and frame count of a
    trace, exactly as the recorder captures them while recording."""
    held = collections.defaultdict(set)
    unfocused = set()
    pad_seen, pad_last, pads, pending = set(), {}, [], None
    streams = collections.defaultdict(list)
    natives = {}
    raw_keys = RawKeys()
    sync = SyncHash()
    frames = 0
    for rec in records(path, raw=True):
        t = rec['t']
        if t == 'frame':
            frames = rec['frame']
            if frames % SYNC_INTERVAL == 0:
                sync.close()
        elif t == 'native_def':
            natives[rec['id']] = rec['name']
        elif t == 'nret':
            native = natives.get(rec['nid'], '')
            name = native.partition('@')[0]
            value = rec['value'] if rec['value'] is not None else (0,)
            sync.result(rec['nid'], rec['r'], value, name == '_vspace_regist')
            if rec['r'] == 1 and (name in REPLAY_STREAMS or plang_event(native)):
                streams[name].append(stream_value(value))
        elif t == 'input':
            raw_keys.feed(rec)
            f, func = rec['frame'], rec['func']
            if func == 'GetForegroundWindow' and rec['module'] == 'input.avs' and not rec['result']:
                unfocused.add(f)
            elif func in ('GetAsyncKeyState', 'GetKeyState') and rec['result'] & 0x8000 and f not in unfocused:
                held[rec['arg'] & 0xFF].add(f)
            elif func == 'XInputGetState' and rec['arg'] < 4 and (rec['arg'], f) not in pad_seen:
                pad_seen.add((rec['arg'], f))
                if rec['result'] == 0:
                    pending = (rec['arg'], f)
                    continue
                if pad_last.get(rec['arg']) is not None:
                    pads.append((f, rec['arg'], None))
                pad_last[rec['arg']] = None
            pending = None
        elif t == 'blob' and rec['func'] == 'XInputGetState' and pending:
            slot, f = pending
            if pad_last.get(slot) != rec['hex']:
                pads.append((f, slot, rec['hex']))
            pad_last[slot] = rec['hex']
            pending = None
    keys = [(f, vk, n) for vk, fs in held.items() for f, n in runs(fs)]
    keys += [(f, CODE_UNFOCUS, n) for f, n in runs(unfocused)]
    return {'keys': sorted(keys), 'raw_keys': raw_keys.changes, 'pads': pads,
            'streams': dict(streams), 'sync': sync.out, 'frames': frames}


def game_identity(game_dir):
    out = []
    for name in GAME_FILES:
        p = Path(game_dir) / name
        if not p.exists():
            continue
        h = hashlib.sha256()
        with open(p, 'rb') as f:
            for blk in iter(lambda: f.read(1 << 20), b''):
                h.update(blk)
        out.append({'name': name, 'size': p.stat().st_size, 'sha256': h.hexdigest()})
    return out


def replay_from_trace(trace, out, saves_dir, game_dir, pins=PIN_DEFAULT, steam=False):
    body = replay_body_from_trace(trace)
    saves = []
    for name in SAVE_FILES:
        p = Path(saves_dir) / name
        saves.append({'name': name, 'data': p.read_bytes() if p.exists() else None})
    st = Path(trace).stat()
    import time as _time
    lt = _time.localtime(st.st_mtime)
    info = {'recorder': 0, 'pins': pins, 'frames': body['frames'], 'flags': 0x01 | (0x02 if steam else 0),
            'time_tuple': (lt.tm_year, lt.tm_mon, lt.tm_mday, lt.tm_hour, lt.tm_min, lt.tm_sec)}
    data = encode_replay(info, game_identity(game_dir), saves, body['keys'], body['pads'],
                         body['streams'], body['sync'], body['raw_keys'])
    Path(out).write_bytes(data)
    return body, len(data)


def describe_flags(bits, names):
    return ','.join(n for i, n in enumerate(names) if bits >> i & 1) or '-'


def replay_info(path, game_dir=None, as_json=False):
    try:
        rp = read_replay(path)
    except (ReplayError, struct.error) as exc:
        print(f'{path}: INVALID: {exc}')
        return 1
    info = rp['info']
    rc = 0
    checks = []
    if game_dir:
        local = {g['name']: g for g in game_identity(game_dir)}
        for g in rp['game']:
            mine = local.get(g['name'])
            ok = mine is not None and mine['size'] == g['size'] and mine['sha256'] == g['sha256']
            checks.append((g['name'], ok))
            rc |= 0 if ok else 2
    if as_json:
        js = dict(rp)
        js['saves'] = [{k: v for k, v in sv.items() if k != 'data'} for sv in rp['saves']]
        js['streams'] = {k: len(v) for k, v in rp['streams'].items()}
        js['keys'], js['pads'], js['sync'] = len(rp['keys']), len(rp['pads']), len(rp['sync'])
        js['vbnd'] = None if rp['vbnd'] is None else len(rp['vbnd'])
        js['game_check'] = dict(checks)
        print(json.dumps(js, indent=1))
        return rc
    fr = info['frames']
    print(f'{path}: th175 replay, format {rp["format"]}, {rp["bytes"]} bytes, checksum ok')
    print(f'  recorded   {info["time"]} by recorder {info["recorder"]}')
    print(f'  length     {fr} frames ({fr // 3600}:{fr // 60 % 60:02d}.{fr % 60:02d})')
    print(f'  pins       {info["pins"]:#x} ({describe_flags(info["pins"], PIN_NAMES)})')
    print(f'  flags      {info["flags"]:#x} ({describe_flags(info["flags"], FLAG_NAMES)})')
    for g in rp['game']:
        mark = dict(checks).get(g['name'])
        mark = '' if mark is None else ('  matches' if mark else '  DIFFERS')
        print(f'  game       {g["name"]:10s} {g["size"]:>10d}  {g["sha256"]}{mark}')
    for sv in rp['saves']:
        if sv['size'] is None:
            print(f'  save       {sv["name"]:10s}     absent')
        else:
            emb = 'embedded' if sv['data'] is not None else 'hash only'
            print(f'  save       {sv["name"]:10s} {sv["size"]:>10d}  {sv["sha256"]}  {emb}')
    codes = collections.Counter(code for _, code, _ in rp['keys'])
    print(f'  keys       {len(rp["keys"])} runs, {len(codes)} keys'
          + (f', {sum(n for _, c, n in rp["keys"] if c == CODE_UNFOCUS)} unfocused frames' if CODE_UNFOCUS in codes else ''))
    if rp['raw_keys'] is not None:
        print(f'  key reads  {len(rp["raw_keys"])} exact key and focus changes')
    slots = collections.Counter(slot for _, slot, _ in rp['pads'])
    print(f'  pads       {len(rp["pads"])} changes' + (f' (slots {dict(sorted(slots.items()))})' if slots else ''))
    for name, vals in rp['streams'].items():
        kinds = collections.Counter(t for t, _ in vals)
        print(f'  stream     {name:30s} {len(vals):>7d}  {dict(kinds)}')
    print(f'  sync       {len(rp["sync"])} hashes every {rp.get("sync_interval", SYNC_INTERVAL)} frames')
    if rp['vbnd'] is not None:
        frames = [r[0] for r in rp['vbnd']]
        print(f'  vspace     {len(rp["vbnd"])} new entities with their starting bounds'
              + (f' (frames {frames[0]}-{frames[-1]})' if frames else ''))
    if rp['dinput'] is not None:
        names = {3: 'caps', 6: 'setprop', 7: 'acquire', 9: 'state', 11: 'format', 13: 'coop', 15: 'info', 25: 'poll'}
        res = {names.get(m, m): n for m, n in sorted(rp['dinput']['results'].items())}
        print(f'  dinput     {len(rp["dinput"]["devices"])} controllers {rp["dinput"]["devices"]}, changed results {res}')
    known = {'INFO', 'GAME', 'SAVE', 'KEYS', 'KRAW', 'PADS', 'STRM', 'SYNC', 'VBND', 'DINP', 'END '}
    extra = [t for t, _ in rp['chunks'] if t not in known]
    if extra:
        print(f'  unknown chunks: {extra}')
    return rc


def dinput_lines(rp):
    """A replay's DirectInput controllers for the port host: "DIDEV <n>
    <DIDEVICEINSTANCEA hex>" per controller, then "DI <n> <method> <call> <hr>
    <data hex or ->" per recorded result (IDirectInputDevice8 vtable index, call
    number counted per controller and method from 0)."""
    if not rp.get('dinput'):
        return []
    d = rp['dinput']
    lines = [f'DIDEV {i} {raw.hex()}' for i, raw in enumerate(d['raw'])]
    lines += [f'DI {dev} {method} {call} {hr:08x} {data.hex() or "-"}' for dev, method, call, hr, data in d['entries']]
    return lines


def replay_input(path):
    """A replay as an input script for run_recorder.py --input and the port host."""
    rp = read_replay(path)
    lines = [f'# from {path}']
    events = [(f, 'UNFOCUS' if code == CODE_UNFOCUS else f'0x{code:02x}', n) for f, code, n in rp['keys']]
    lines += [f'{f} {key} {n}' for f, key, n in sorted(events)]
    state, frames = {}, rp['info']['frames']
    changes = sorted(rp['pads'])
    per_frame = []
    for i, (f, slot, st) in enumerate(changes):
        state[slot] = st
        nxt = changes[i + 1][0] if i + 1 < len(changes) else frames + 1
        for s_, v in sorted(state.items()):
            if v is not None:
                tag = 'PAD' if s_ == 0 else f'PAD{s_}'
                per_frame += [(g, f'{g} {tag} {v}') for g in range(f, nxt)]
    lines += [t for _, t in sorted(per_frame)]
    lines += dinput_lines(rp)
    lines += raw_key_lines(rp['raw_keys'])
    for name, vals in rp['streams'].items():
        for ty, v in vals:
            if ty == 'f':
                lines.append(f'S {name} f {v:08x}')
            elif ty in 'ib':
                lines.append(f'S {name} {ty} {v}')
            else:
                lines.append(f'# S {name} {ty} (not expressible in a script)')
    return '\n'.join(lines) + '\n'


def replay_diff(a, b):
    ra, rb = read_replay(a), read_replay(b)
    rc = 0
    if (ra['raw_keys'] is None) != (rb['raw_keys'] is None):
        print('exact key samples: present in only one replay')
        rc = 1
    for part in ('keys', 'raw_keys', 'pads', 'sync'):
        x, y = ra[part], rb[part]
        if part == 'raw_keys' and (x is None or y is None):
            continue
        if x == y:
            print(f'{part}: identical ({len(x)})')
            continue
        rc = 1
        i = next((i for i, (p, q) in enumerate(zip(x, y)) if p != q), min(len(x), len(y)))
        print(f'{part}: differ at #{i} of {len(x)} / {len(y)}: {x[i] if i < len(x) else None} vs {y[i] if i < len(y) else None}')
    for name in sorted(set(ra['streams']) | set(rb['streams'])):
        x, y = ra['streams'].get(name, []), rb['streams'].get(name, [])
        if x == y:
            print(f'stream {name}: identical ({len(x)})')
            continue
        rc = 1
        i = next((i for i, (p, q) in enumerate(zip(x, y)) if p != q), min(len(x), len(y)))
        print(f'stream {name}: differ at #{i} of {len(x)} / {len(y)}')
    for k in ('frames', 'pins'):
        if ra['info'][k] != rb['info'][k]:
            print(f'info {k}: {ra["info"][k]} vs {rb["info"][k]}')
            rc = 1
    return rc


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='cmd', required=True)
    s = sub.add_parser('summary'); s.add_argument('trace')
    d = sub.add_parser('dump'); d.add_argument('trace'); d.add_argument('--types', default='')
    d.add_argument('--frames', default='', help='a-b inclusive')
    c = sub.add_parser('compare'); c.add_argument('a'); c.add_argument('b'); c.add_argument('--until', type=int)
    c.add_argument('--port', action='store_true', help='B is a port/host trace: match natives by name, start at boot')
    c.add_argument('--context', type=int, default=6)
    c.add_argument('--ulps', type=int, default=0, help='accept floats this many ulps apart (counted); libm differences')
    c.add_argument('--allow-reorder', action='store_true', help='port mode: accept a run of calls to one native that differs only in order (counted)')
    k = sub.add_parser('input', help='write a replay input script from a recorded trace')
    k.add_argument('trace'); k.add_argument('out')
    k.add_argument('--dinput', metavar='REPLAY', help='add the DirectInput controllers of this replay (the trace has none)')
    ri = sub.add_parser('replay-info', help='check and describe a replay file')
    ri.add_argument('replay'); ri.add_argument('--game-dir', type=Path, help='also check the game version against this folder')
    ri.add_argument('--json', action='store_true')
    rf = sub.add_parser('replay-from-trace', help='make a .rpy replay from a recorded trace')
    rf.add_argument('trace'); rf.add_argument('out')
    rf.add_argument('--saves', type=Path, default=Path(__file__).resolve().parent.parent / 'work' / 'oracle' / 'fixture',
                    help='folder with the save.dat/system.dat the run started from')
    rf.add_argument('--game-dir', type=Path, default=STEAM_GAME)
    rf.add_argument('--pins', type=lambda x: int(x, 16), default=PIN_DEFAULT)
    rf.add_argument('--steam', action='store_true', help='mark a trace recorded with Steam Input enabled')
    rs = sub.add_parser('replay-input', help='turn a replay into an input script')
    rs.add_argument('replay'); rs.add_argument('out')
    rd = sub.add_parser('replay-diff', help='compare the bodies (inputs, streams, sync hashes) of two replays')
    rd.add_argument('a'); rd.add_argument('b')
    rv = sub.add_parser('replay-vspace', help="write a replay's VBND entity bounds as a vspace-memory.bin for the host's --vspace-memory")
    rv.add_argument('replay'); rv.add_argument('out')
    args = ap.parse_args()
    if args.cmd == 'replay-info':
        sys.exit(replay_info(args.replay, args.game_dir, args.json))
    if args.cmd == 'replay-from-trace':
        body, size = replay_from_trace(args.trace, args.out, args.saves, args.game_dir, args.pins, args.steam)
        print(f'wrote {args.out}: {size} bytes, {body["frames"]} frames, {len(body["keys"])} key runs, '
              f'{len(body["pads"])} pad changes, {sum(map(len, body["streams"].values()))} stream values, '
              f'{len(body["sync"])} sync hashes')
        return
    if args.cmd == 'replay-input':
        Path(args.out).write_text(replay_input(args.replay), encoding='utf-8')
        print(f'wrote {args.out}')
        return
    if args.cmd == 'replay-diff':
        sys.exit(replay_diff(args.a, args.b))
    if args.cmd == 'replay-vspace':
        vb = read_replay(args.replay)['vbnd']
        if vb is None:
            sys.exit(f'{args.replay}: no VBND chunk (format 1 replay)')
        # 'A' records of tools/recorder/vspace_diagnostic.h: kind, frame, entity, bounds, x, y, a, b, c.
        data = bytearray(b'THVSP001')
        for frame, arg, *bounds in vb:
            data += struct.pack('<12I', ord('A'), frame, 0, *bounds, 0, 0, 0, arg, 0)
        Path(args.out).write_bytes(data)
        print(f'wrote {args.out}: {len(vb)} entities')
        return
    if args.cmd == 'summary':
        summary(args.trace)
    elif args.cmd == 'dump':
        types = set(args.types.split(',')) if args.types else None
        lo, hi = (int(x) for x in args.frames.split('-')) if args.frames else (0, 1 << 32)
        for rec in records(args.trace):
            if types and rec['t'] not in types:
                continue
            if not lo <= rec.get('frame', 0) <= hi:
                continue
            print(json.dumps(rec, ensure_ascii=False))
    elif args.cmd == 'input':
        text = input_script(args.trace)
        if args.dinput:
            text += ''.join(line + '\n' for line in dinput_lines(read_replay(args.dinput)))
        Path(args.out).write_text(text, encoding='utf-8')
        print(f'wrote {args.out}')
    else:
        sys.exit(compare(args.a, args.b, args.until, args.context, args.port, args.ulps, args.allow_reorder))


if __name__ == '__main__':
    main()
