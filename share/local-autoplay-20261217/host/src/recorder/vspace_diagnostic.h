/* vspace.avs entity bounds for replays (VBND, replay.h) and an optional
 * read-only log of vspace entity memory (notes/24, notes/25).
 *
 * The constructor hook is installed in every run. Recording keeps each new
 * entity's frame, second constructor argument and the four bounds it was left
 * with (after any restore, so a re-recorded playback keeps them); playback of
 * a replay with VBND writes the recorded bounds back right after the
 * constructor, as long as frame and argument match (the first mismatch stops
 * it and is logged). Only the oracle diagnostics below write anything else.
 *
 * The entity constructor (vtable +0x14, 01324650) leaves the current bounds
 * [0x19..0x1c] uninitialized, and the first two collision lookups copy them into
 * the older snapshot that one-way barriers test. This log shows what the
 * reused heap block held: 'A' after each construction, 'L' at each entity's
 * first lookup, 'F' for each entity freed at the start of vspace avs_interactive.
 * Records are 12 little-endian words after the "THVSP001" header:
 *   kind, frame, entity, left, right, top, bottom, x, y, a, b, c
 * with a, b, c = constructor arguments for 'A'; lookup mask, shape and parent
 * for 'L'; shape, parent and 0 for 'F'.
 *
 * TH175REC_VSPACE_QUERY_FROM/_TO add every lookup in that frame window:
 * 'Q' before the call (x, y replaced by the quadtree node's level and code;
 * a, b, c = candidate cache size, the cache's space version and the space
 * version, low words) and 'R' after it (level, code; a, b, c = result,
 * contact count, mask | submask << 16). After 'R' come the entity's candidate
 * cache ('K', [0x7e..0x7f]) and contacts ('C', [0x5e..0x5f]) in order, as
 * records of up to nine entity pointers in words 3..11 (0 pads the last).
 * In the same window every position setter call (vtable +0x2c, 01325870, also
 * used by direction tests and feedback) writes 'P' before it (x, y = the
 * entity's node level and code; a, b, c = new x, new y, sub-shape count), then
 * its sub-shapes as 'S' before and 'T' after: pairs (sub-shape, node level)
 * in words 3..10. TH175REC_VSPACE_WATCH=n,n,... (creation numbers, the order of
 * 'A' records from 0; up to 4) adds 'W' before every 'Q' and after every 'R'
 * in the window: pairs (creation number, node level) in words 3..10. */
static unsigned vspace_log, vspace_base, vspace_interactive_idx = ~0u;
static unsigned vspace_records, vspace_query_from, vspace_query_to;
static HANDLE vspace_file = INVALID_HANDLE_VALUE;
static unsigned vspace_buf[12 * 4096], vspace_len;
/* Both take three stack arguments (ret 0xc); the constructor never reads its third. */
typedef void *(__attribute__((thiscall)) *vspace_ctor_fn)(void *, unsigned, unsigned, unsigned);
typedef unsigned (__attribute__((thiscall)) *vspace_lookup_fn)(void *, unsigned *, unsigned, unsigned);
typedef unsigned (__attribute__((thiscall)) *vspace_setpos_fn)(void *, unsigned *, int, int);
static vspace_ctor_fn vspace_ctor_real;
static vspace_lookup_fn vspace_lookup_real;
static vspace_setpos_fn vspace_setpos_real;
static unsigned vspace_created, vspace_watch_n, vspace_watch_id[4];
static const unsigned *vspace_watch_e[4];

static void vspace_flush(void) {
    DWORD w;
    if (vspace_len && vspace_file != INVALID_HANDLE_VALUE) WriteFile(vspace_file, vspace_buf, vspace_len * 4, &w, NULL);
    vspace_len = 0;
}

static void vspace_put(unsigned kind, const unsigned *e, unsigned a, unsigned b, unsigned c) {
    if (vspace_file == INVALID_HANDLE_VALUE || !e) return;
    if (vspace_len + 12 > sizeof vspace_buf / 4) vspace_flush();
    unsigned *r = vspace_buf + vspace_len;
    r[0] = kind; r[1] = frame; r[2] = (unsigned)e;
    r[3] = e[0x19]; r[4] = e[0x1a]; r[5] = e[0x1b]; r[6] = e[0x1c];
    r[7] = e[0]; r[8] = e[1]; r[9] = a; r[10] = b; r[11] = c;
    vspace_len += 12;
    ++vspace_records;
}

static void *__attribute__((thiscall)) vspace_ctor_hook(void *self, unsigned a, unsigned b, unsigned c) {
    unsigned *e = vspace_ctor_real(self, a, b, c);
    if (e) {
        if (vbnd_play && !vbnd_lost) {
            const unsigned *r = vbnd_play_at < vbnd_play_n ? vbnd_play + vbnd_play_at * VBND_WORDS : NULL;
            if (r && r[0] == frame && r[1] == b) { memcpy(e + 0x19, r + 2, 16); ++vbnd_play_at; }
            else {
                vbnd_lost = 1;
                logm("vspace bounds: new entity %u (frame %u, argument %x) is not the replay's next one; bounds no longer restored\n", vbnd_play_at, frame, b, 0);
            }
        }
        if (record_path[0]) {
            unsigned w[VBND_WORDS] = { frame, b, e[0x19], e[0x1a], e[0x1b], e[0x1c] };
            EnterCriticalSection(&cap_lock);
            b_raw(&vbnd_rec, w, sizeof w);
            ++vbnd_count;
            LeaveCriticalSection(&cap_lock);
        }
    }
    for (unsigned k = 0; k < vspace_watch_n; ++k) if (vspace_watch_id[k] == vspace_created) vspace_watch_e[k] = e;
    ++vspace_created;
    vspace_put('A', e, a, b, c);
    return e;
}

static void vspace_put_node(unsigned kind, const unsigned *e, unsigned a, unsigned b, unsigned c) {
    if (vspace_file == INVALID_HANDLE_VALUE || !e) return;
    if (vspace_len + 12 > sizeof vspace_buf / 4) vspace_flush();
    const unsigned *q = (const unsigned *)e[0x66];
    unsigned *r = vspace_buf + vspace_len;
    r[0] = kind; r[1] = frame; r[2] = (unsigned)e;
    r[3] = e[0x19]; r[4] = e[0x1a]; r[5] = e[0x1b]; r[6] = e[0x1c];
    r[7] = q ? q[1] : 0xeeeeeeee; r[8] = q ? q[2] : 0xeeeeeeee; r[9] = a; r[10] = b; r[11] = c;
    vspace_len += 12;
    ++vspace_records;
}

static void vspace_put_list(unsigned kind, const unsigned *e, const unsigned *begin, const unsigned *end) {
    if (vspace_file == INVALID_HANDLE_VALUE || !e || !begin) return;
    while (begin < end) {
        if (vspace_len + 12 > sizeof vspace_buf / 4) vspace_flush();
        unsigned *r = vspace_buf + vspace_len;
        r[0] = kind; r[1] = frame; r[2] = (unsigned)e;
        for (int k = 3; k < 12; ++k) r[k] = begin < end ? *begin++ : 0;
        vspace_len += 12;
        ++vspace_records;
    }
}

static void vspace_put_watch(void) {
    if (vspace_file == INVALID_HANDLE_VALUE || !vspace_watch_n) return;
    if (vspace_len + 12 > sizeof vspace_buf / 4) vspace_flush();
    unsigned *r = vspace_buf + vspace_len;
    r[0] = 'W'; r[1] = frame; r[2] = 0;
    for (unsigned k = 0; k < 4; ++k) {
        const unsigned *e = k < vspace_watch_n ? vspace_watch_e[k] : NULL;
        const unsigned *q = e ? (const unsigned *)e[0x66] : NULL;
        r[3 + 2 * k] = k < vspace_watch_n ? vspace_watch_id[k] : 0xffffffff; r[4 + 2 * k] = q ? q[1] : 0xeeeeeeee;
    }
    r[11] = 0;
    vspace_len += 12;
    ++vspace_records;
}

static unsigned __attribute__((thiscall)) vspace_lookup_hook(void *self, unsigned *e, unsigned mask, unsigned submask) {
    if (e && !(e[0x7b] & 255)) vspace_put('L', e, mask, e[6], e[0x79]);
    int window = e && vspace_query_from && frame >= vspace_query_from && frame <= vspace_query_to;
    if (window) { vspace_put_watch(); vspace_put_node('Q', e, (e[0x7f] - e[0x7e]) / 4, e[0x82], *(const unsigned *)((const char *)self + 0x3d8)); }
    unsigned result = vspace_lookup_real(self, e, mask, submask);
    if (window) {
        vspace_put_node('R', e, result, (e[0x5f] - e[0x5e]) / 4, (mask & 0xffff) | submask << 16);
        vspace_put_list('K', e, (const unsigned *)e[0x7e], (const unsigned *)e[0x7f]);
        vspace_put_list('C', e, (const unsigned *)e[0x5e], (const unsigned *)e[0x5f]);
        vspace_put_watch();
    }
    return result;
}

static void vspace_put_subs(unsigned kind, const unsigned *e) {
    if (vspace_file == INVALID_HANDLE_VALUE || !e) return;
    unsigned n = e[0x68] < 16 ? e[0x68] : 16;
    for (unsigned i = 0; i < n; i += 4) {
        if (vspace_len + 12 > sizeof vspace_buf / 4) vspace_flush();
        unsigned *r = vspace_buf + vspace_len;
        r[0] = kind; r[1] = frame; r[2] = (unsigned)e;
        for (unsigned k = 0; k < 4; ++k) {
            const unsigned *sub = i + k < n ? (const unsigned *)e[0x69 + i + k] : NULL;
            const unsigned *q = sub ? (const unsigned *)sub[0x66] : NULL;
            r[3 + 2 * k] = (unsigned)sub; r[4 + 2 * k] = q ? q[1] : 0xeeeeeeee;
        }
        r[11] = 0;
        vspace_len += 12;
        ++vspace_records;
    }
}

static unsigned __attribute__((thiscall)) vspace_setpos_hook(void *self, unsigned *e, int x, int y) {
    int window = e && vspace_query_from && frame >= vspace_query_from && frame <= vspace_query_to;
    if (window) { vspace_put_node('P', e, (unsigned)x, (unsigned)y, e[0x68]); vspace_put_subs('S', e); }
    unsigned result = vspace_setpos_real(self, e, x, y);
    if (window) vspace_put_subs('T', e);
    return result;
}

/* Called before vspace avs_interactive frees the entities destroyed last frame. */
static void vspace_pending(void) {
    unsigned space = *(const unsigned *)(vspace_base + 0x242c0);
    if (!space) return;
    for (unsigned *p = *(unsigned **)(space + 0x3f4), *end = *(unsigned **)(space + 0x3f8); p && p != end; ++p)
        if (*p) vspace_put('F', (const unsigned *)*p, ((const unsigned *)*p)[6], ((const unsigned *)*p)[0x79], 0);
}

static int vspace_install(unsigned base) {
    void **vt = (void **)(base + 0x200a0);
    if ((unsigned)vt[5] != base + 0x4650 || (unsigned)vt[7] != base + 0x4a80) return 0;
    DWORD old;
    if (!VirtualProtect(vt + 5, 3 * sizeof(*vt), PAGE_READWRITE, &old)) return 0;
    vspace_ctor_real = (vspace_ctor_fn)vt[5];
    vspace_lookup_real = (vspace_lookup_fn)vt[7];
    vt[5] = (void *)vspace_ctor_hook;
    vt[7] = (void *)vspace_lookup_hook;
    VirtualProtect(vt + 5, 3 * sizeof(*vt), old, &old);
    vspace_base = base;
    vspace_hooked = 1;
    if (vspace_query_from && (unsigned)vt[11] == base + 0x5870 && VirtualProtect(vt + 11, sizeof(*vt), PAGE_READWRITE, &old)) {
        vspace_setpos_real = (vspace_setpos_fn)vt[11];
        vt[11] = (void *)vspace_setpos_hook;
        VirtualProtect(vt + 11, sizeof(*vt), old, &old);
    }
    if (!vspace_log) return 1;
    vspace_file = open_out(L"vspace-memory.bin");
    if (vspace_file != INVALID_HANDLE_VALUE) {
        DWORD w;
        WriteFile(vspace_file, "THVSP001", 8, &w, NULL);
    }
    return 1;
}

static void vspace_finish(void) {
    if (vbnd_play) logs("vspace bounds: %srestored %u of %u recorded entities\n", vbnd_lost ? "stopped at a mismatch, " : "", vbnd_play_at, vbnd_play_n);
    if (!vspace_hooked) logm("vspace bounds: hook not installed, replays carry no VBND\n", 0, 0, 0, 0);
    if (vspace_file == INVALID_HANDLE_VALUE) return;
    vspace_flush();
    CloseHandle(vspace_file);
    vspace_file = INVALID_HANDLE_VALUE;
    logm("vspace diagnostics: %u records\n", vspace_records, 0, 0, 0);
}
