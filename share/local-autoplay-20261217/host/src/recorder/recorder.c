/* th175rec.dll: in-process recorder and replay player for the original th175.
 *
 * Only data is patched, never code:
 *   - game.exe's IAT (time, input, window, thread, file and module-loader imports);
 *   - the imports of every manually mapped .avs plugin, by handing the
 *     game's module mapper (game.exe 0x414020) wrappers from GetProcAddress;
 *   - the plugins' export tables, so every avs_* entry point is observed;
 *   - game.exe's thread event table during opt-in liquid scheduling diagnostics;
 *   - the heap SquirrelAPI object (lang_squirrel3.1.avs + 0x77df8), through
 *     which plugins register natives, write into script objects and call
 *     script closures.
 *
 * Modes (set by th175rec.exe through TH175REC_* variables, notes/25):
 *   trace     write the full script-boundary trace (format in tools/rectrace.py);
 *   record    capture inputs and result streams and write a replay file;
 *   playback  feed a replay file's inputs and streams back.
 * The determinism pins (notes/21) apply in every mode. */
#include "util.h"
#include "replay.h"

/* ---------------------------------------------------------------- config */

static WCHAR outdir[600];
static int synthetic;         /* input comes from a script or a replay, not the desktop */
static int tracing;           /* write trace.bin */
static int capturing;         /* write a replay file */
static int playback;          /* inputs and streams come from a replay file */
static int no_steam;          /* steam_api.avs entry points replaced */
static unsigned pins = PIN_DEFAULT;
static unsigned stop_frame;   /* terminate after this many frames (0 = never) */
static unsigned replay_frames, replay_flags;
static WCHAR record_path[600], save_dir[600];

/* ---------------------------------------------------------------- output */

static CRITICAL_SECTION lock, cap_lock;
/* VBND (replay.h, vspace_diagnostic.h): the vspace constructor hook is in,
 * the bounds recorded so far (VBND_WORDS words per entity, under cap_lock),
 * and a playback's recorded bounds with the next one to restore. */
static int vspace_hooked;
static buf_t vbnd_rec;
static unsigned vbnd_count;
static unsigned *vbnd_play, vbnd_play_n, vbnd_play_at, vbnd_lost;
static HANDLE trace_h = INVALID_HANDLE_VALUE, log_h = INVALID_HANDLE_VALUE;
#define TBUF (4u << 20)
static unsigned char *tbuf;
static unsigned tlen;
static unsigned long long total_bytes;

static void out_path(WCHAR *path, unsigned cap, const WCHAR *leaf) {
    unsigned k = 0;
    for (unsigned i = 0; outdir[i] && k + 2 < cap; ++i) path[k++] = outdir[i];
    path[k++] = '\\';
    while (*leaf && k + 1 < cap) path[k++] = *leaf++;
    path[k] = 0;
}
static HANDLE open_out(const WCHAR *leaf) {
    WCHAR path[700];
    out_path(path, 700, leaf);
    return CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
}

static void t_flush(void) {
    DWORD w;
    if (tlen && trace_h != INVALID_HANDLE_VALUE) WriteFile(trace_h, tbuf, tlen, &w, NULL);
    total_bytes += tlen;
    tlen = 0;
}
static void t_raw(const void *p, unsigned n) {
    if (!tracing) return;
    if (tlen + n > TBUF) t_flush();
    memcpy(tbuf + tlen, p, n); tlen += n;
}
static void t_u8(unsigned v) { unsigned char b = (unsigned char)v; t_raw(&b, 1); }
static void t_u16(unsigned v) { unsigned short b = (unsigned short)v; t_raw(&b, 2); }
static void t_u32(unsigned v) { t_raw(&v, 4); }
static void t_u64(unsigned long long v) { t_raw(&v, 8); }
static void t_str(const char *s, unsigned cap) {
    unsigned n = 0; if (s) while (s[n] && n < cap) ++n;
    t_u16(n); t_raw(s, n);
}

static void logm(const char *f, unsigned a, unsigned b, unsigned c, unsigned d) {
    char line[700];
    unsigned n = fmt(line, sizeof line, f, a, b, c, d);
    DWORD w;
    if (log_h != INVALID_HANDLE_VALUE) WriteFile(log_h, line, n, &w, NULL);
}
static void logs(const char *f, const char *s, unsigned a, unsigned b) {
    char line[700];
    unsigned n = fmt(line, sizeof line, f, s, a, b);
    DWORD w;
    if (log_h != INVALID_HANDLE_VALUE) WriteFile(log_h, line, n, &w, NULL);
}
static void logw(const char *f, const WCHAR *s, unsigned a) {
    char line[900];
    unsigned n = fmt(line, sizeof line, f, s, a);
    DWORD w;
    if (log_h != INVALID_HANDLE_VALUE) WriteFile(log_h, line, n, &w, NULL);
}

enum {
    TAG_FRAME = 1, TAG_MODULE, TAG_NATIVE_DEF, TAG_EXPORT, TAG_EXPORT_DEF,
    TAG_NCALL, TAG_NRET, TAG_SET, TAG_CALL, TAG_CALLRET, TAG_WAKE, TAG_WAKERET,
    TAG_TIME, TAG_INPUT, TAG_THREAD, TAG_NOTE, TAG_BLOB
};

/* Growable arrays of fixed-size items (VirtualAlloc, never the game's heap). */
static int grow(void **p, unsigned *cap, unsigned used, unsigned need, unsigned elem) {
    if (need <= *cap) return 1;
    unsigned c = *cap ? *cap : 1024;
    while (c < need) c *= 2;
    void *q = VirtualAlloc(NULL, c * elem, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!q) return 0;
    if (*p) { memcpy(q, *p, used * elem); VirtualFree(*p, 0, MEM_RELEASE); }
    *p = q; *cap = c;
    return 1;
}

/* Shell sort; elements up to 32 bytes. */
static void sort_items(void *base, unsigned n, unsigned size, int (*cmp)(const void *, const void *)) {
    unsigned char *a = base, tmp[32];
    static const unsigned gaps[] = { 88573, 29524, 9841, 3280, 1093, 364, 121, 40, 13, 4, 1 };
    for (unsigned g = 0; g < sizeof gaps / sizeof gaps[0]; ++g) {
        unsigned gap = gaps[g];
        for (unsigned i = gap; i < n; ++i) {
            memcpy(tmp, a + i * size, size);
            unsigned j = i;
            while (j >= gap && cmp(a + (j - gap) * size, tmp) > 0) { memcpy(a + j * size, a + (j - gap) * size, size); j -= gap; }
            memcpy(a + j * size, tmp, size);
        }
    }
}

/* ---------------------------------------------------------------- modules */

typedef struct { unsigned base, size; char name[40]; } module_t;
static module_t mods[64];
static int nmods;
static unsigned game_base, game_size;

static unsigned module_of(unsigned a) {
    for (int i = 0; i < nmods; ++i) if (a - mods[i].base < mods[i].size) return (unsigned)i;
    return 255;
}

static int add_module(unsigned base, unsigned size, const char *name) {
    if (nmods >= 64) return 255;
    module_t *m = &mods[nmods];
    m->base = base; m->size = size;
    unsigned k = 0; while (name[k] && k < 39) { m->name[k] = name[k]; ++k; } m->name[k] = 0;
    EnterCriticalSection(&lock);
    t_u8(TAG_MODULE); t_u8((unsigned)nmods); t_u32(base); t_u32(size); t_str(name, 39);
    LeaveCriticalSection(&lock);
    logs("module %s base %x size %x\n", name, base, size);
    return nmods++;
}

/* ---------------------------------------------------------------- threads */

static DWORD tids[64];
static int ntids;
/* Caller holds the lock. New indices are announced in the trace (tag 18). */
static unsigned thread_index(void) {
    DWORD t = GetCurrentThreadId();
    for (int i = 0; i < ntids; ++i) if (tids[i] == t) return (unsigned)i;
    if (ntids < 64) { tids[ntids] = t; t_u8(18); t_u8((unsigned)ntids); t_u32(t); return (unsigned)ntids++; }
    return 255;
}

/* ---------------------------------------------------------------- thunks */

static unsigned char *arena;
static unsigned arena_used;
#define ARENA (512u << 10)

static unsigned char *arena_take(unsigned n) {
    if (arena_used + n > ARENA) return NULL;
    unsigned char *p = arena + arena_used;
    arena_used += (n + 15) & ~15u;
    return p;
}
static void put32(unsigned char *p, unsigned v) { memcpy(p, &v, 4); }

/* ---------------------------------------------------------------- object ids */

#define OBJ_SLOTS (1u << 20)
static unsigned *obj_keys, *obj_ids, obj_next = 1;
/* Ids name object lifetimes, not addresses: HeapFree clears the id, so a
 * reused address gets a fresh one. Caller holds the lock. Trace only. */
static unsigned obj_id(unsigned ptr) {
    if (!obj_keys) return 0;
    unsigned h = (ptr >> 3) * 2654435761u;
    for (unsigned i = 0; i < OBJ_SLOTS; ++i) {
        unsigned s = (h + i) & (OBJ_SLOTS - 1);
        if (obj_keys[s] == ptr) { if (!obj_ids[s]) obj_ids[s] = obj_next++; return obj_ids[s]; }
        if (!obj_keys[s]) { obj_keys[s] = ptr; obj_ids[s] = obj_next; return obj_next++; }
    }
    return 0;
}
static void obj_forget(unsigned ptr) {
    unsigned h = (ptr >> 3) * 2654435761u;
    for (unsigned i = 0; i < OBJ_SLOTS; ++i) {
        unsigned s = (h + i) & (OBJ_SLOTS - 1);
        if (obj_keys[s] == ptr) { obj_ids[s] = 0; return; }
        if (!obj_keys[s]) return;
    }
}

/* ---------------------------------------------------------------- squirrel */

typedef void *HSQUIRRELVM;
typedef int SQInteger;
typedef int SQRESULT;
typedef unsigned SQBool;
typedef struct { unsigned type; unsigned val; } HSQOBJECT;
typedef SQInteger (*SQFUNCTION)(HSQUIRRELVM);

/* Slot numbers follow upstream squirrel.h declaration order, shifted by one
 * for the object's vtable pointer (verified against 10 known call sites). */
enum {
    S_WAKEUPVM = 17, S_POP = 26, S_GETTOP = 29, S_NEWCLOSURE = 38, S_PUSHSTRING = 43, S_PUSHFLOAT = 44,
    S_PUSHINTEGER = 45, S_PUSHBOOL = 46, S_PUSHNULL = 48, S_GETTYPE = 50, S_GETSTRING = 58,
    S_GETINTEGER = 59, S_GETFLOAT = 60, S_GETBOOL = 61, S_NEWSLOT = 92, S_SET = 94,
    S_RAWSET = 97, S_ARRAYAPPEND = 101, S_CALL = 114, S_RESUME = 115, S_GETSTACKOBJ = 123
};
#define SQAPI_SLOTS 160
static void **sqapi;
static void *sqapi_orig[SQAPI_SLOTS];
static unsigned sq_base;
static unsigned vm_thread;
static int depth;

#define SQF(slot, T) ((T)sqapi_orig[slot])
static SQInteger sq_gettop_(HSQUIRRELVM v) { return SQF(S_GETTOP, SQInteger (*)(HSQUIRRELVM))(v); }
static unsigned sq_gettype_(HSQUIRRELVM v, int i) { return SQF(S_GETTYPE, unsigned (*)(HSQUIRRELVM, SQInteger))(v, i); }

/* A stack value as the trace encodes it:
 * kind 0 null | 1 int | 2 float bits | 3 bool | 4 string (<= 240 bytes) |
 * 5 ref (type, raw pointer) | 6 other (type). */
typedef struct { unsigned kind, a, b; const char *s; unsigned n; } sqval;
static void read_value(HSQUIRRELVM v, int i, sqval *o) {
    unsigned ty = sq_gettype_(v, i) & 0xFFFFFF;
    o->a = o->b = 0; o->s = NULL; o->n = 0;
    switch (ty) {
    case 0x1: o->kind = 0; return;
    case 0x2: { SQInteger x = 0; SQF(S_GETINTEGER, SQRESULT (*)(HSQUIRRELVM, SQInteger, SQInteger *))(v, i, &x); o->kind = 1; o->a = (unsigned)x; return; }
    case 0x4: { unsigned x = 0; SQF(S_GETFLOAT, SQRESULT (*)(HSQUIRRELVM, SQInteger, void *))(v, i, &x); o->kind = 2; o->a = x; return; }
    case 0x8: { SQBool x = 0; SQF(S_GETBOOL, SQRESULT (*)(HSQUIRRELVM, SQInteger, SQBool *))(v, i, &x); o->kind = 3; o->a = x != 0; return; }
    case 0x10: {
        const char *s = NULL;
        SQF(S_GETSTRING, SQRESULT (*)(HSQUIRRELVM, SQInteger, const char **))(v, i, &s);
        o->kind = 4; o->s = s;
        if (s) while (s[o->n] && o->n < 240) ++o->n;
        return;
    }
    default: {
        HSQOBJECT obj = { 0, 0 };
        o->a = ty;
        if (SQF(S_GETSTACKOBJ, SQRESULT (*)(HSQUIRRELVM, SQInteger, HSQOBJECT *))(v, i, &obj) < 0) { o->kind = 6; return; }
        o->kind = 5; o->b = obj.val;
        return;
    }
    }
}
static void t_sqval(const sqval *x) {
    t_u8(x->kind);
    switch (x->kind) {
    case 1: case 2: t_u32(x->a); break;
    case 3: t_u8(x->a); break;
    case 4: t_u16(x->n); t_raw(x->s, x->n); break;
    case 5: t_u32(x->a); t_u32(obj_id(x->b)); break;
    case 6: t_u32(x->a); break;
    }
}
/* Encode the value at stack index i. */
static void t_value(HSQUIRRELVM v, int i) { sqval x; read_value(v, i, &x); t_sqval(&x); }

/* Natives registered by plugins run through a 10-byte thunk:
 *   mov eax, entry ; jmp native_dispatch */
typedef struct { void *orig; unsigned id, flags; int value; } native_entry;
static native_entry *natives;
static unsigned nnatives;
#define MAX_NATIVES 8192
#define NF_SETTLE 1u   /* _composition_get_delayloadstatus: wait for active == 0 */
#define NF_CLOCK 2u    /* _system_get_time: replace with a frame-derived clock */
#define NF_CONST 4u    /* fps counters: replace with a constant */
#define NF_LOADSTAT 8u /* report finished = total once settled */
#define NF_STREAM 16u  /* recorded results are fed back (replays: STRM, scripts: "S" lines) */
#define NF_SETTLE_AFTER 32u /* _composition_create_resource: wait for the load it queued */
#define NF_LOADCLEAR 64u    /* _composition_clear_delayloadstatus */
#define NF_HANDLE 128u      /* returns a heap pointer as an integer handle (sync hash skips it) */
/* Loads are inline, but whether a resource is a cache hit (no load counted)
 * depends on when the render thread drops its references. The status the
 * script sees is therefore reported canonically: total = finished = resources
 * requested since the last clear, active = 0. */
static int resource_requests;

/* Natives whose results do not follow from the inputs. A replay records their
 * results and feeds them back in call order, as th075 replays do with random
 * values; a synthetic run without recorded values gets the pinned constant
 * where there is one.
 *   - audio clock and real-time audio state;
 *   - liquid queries: liquid's internal state is not bit-stable across runs
 *     (first seen after 8,443 frames), and feeding back its query results
 *     keeps the rest of the game in step;
 *   - machine state: monitor size, window mode, file attributes, environment,
 *     device names and text entry, so a replay plays the same on another PC. */
static const struct { const char *name; char type; unsigned pinned; int pin; } stream_natives[] = {
    {"_audio_get_position", 'f', 0x00000000u, 1},     /* 0.0 */
    {"_audio_get_freqamount", 'f', 0xC2C80000u, 1},   /* -100.0 */
    {"_audio_get_looptimes", 'i', 0, 1},
    {"_liquid_hitcount", 'i', 0, 0},
    {"_liquid_kill", 'i', 0, 0},
    {"_liquid_hittest", 'i', 0, 0},
    {"_liquid_get_dynamiccount", 'i', 0, 0},
    {"_liquid_get_staticcount", 'i', 0, 0},
    {"_audio_is_playing", 'b', 0, 0},
    {"is_playing", 'b', 0, 0},
    {"_system_get_systemmetrics", 'i', 0, 0},
    {"_system_is_fullscreen", 'b', 0, 0},
    {"_system_get_fileattributes", 'i', 0, 0},
    {"_system_get_fileattributesraw", 'i', 0, 0},
    {"_system_get_env", 's', 0, 0},
    {"_input_get_char", 'i', 0, 0},
    {"_input_get_devicename", 's', 0, 0},
    {"_keybuffer_getchar", 'i', 0, 0},
    {"_keybuffer_getevent", 'i', 0, 0},
    /* The original PLang VM does not initialize its event bytes on allocation. */
    {"getevent", 'b', 0, 0},
};
static int liquid_frame_sync;
static int stream_is_liquid(unsigned k) {
    const char *n = stream_natives[k].name;
    return n[0] == '_' && n[1] == 'l' && n[2] == 'i' && n[3] == 'q' && n[4] == 'u' && n[5] == 'i' && n[6] == 'd' && n[7] == '_';
}
#define NSTREAMS (sizeof stream_natives / sizeof stream_natives[0])
/* types: 'i' 'f' 'b' 's' (bits = offset of u16 length + bytes in pool), 'n' null,
 * 'k' keep the game's result. */
typedef struct { unsigned char *types; unsigned *bits; unsigned n, cap, cursor, fed, pinned; buf_t pool; } value_stream;
static value_stream streams[NSTREAMS];    /* fed back */
static value_stream captured[NSTREAMS];   /* recorded */
#define MAX_STREAM_VALUES (1u << 24)
static int in_loadstat;

static int vs_push(value_stream *s, unsigned type, unsigned bits) {
    if (s->n >= MAX_STREAM_VALUES) return 0;
    if (s->n == s->cap) {
        unsigned cap = s->cap ? s->cap * 2 : 4096;
        unsigned char *t = VirtualAlloc(NULL, cap, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        unsigned *b = VirtualAlloc(NULL, cap * 4, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (!t || !b) return 0;
        if (s->n) { memcpy(t, s->types, s->n); memcpy(b, s->bits, s->n * 4); VirtualFree(s->types, 0, MEM_RELEASE); VirtualFree(s->bits, 0, MEM_RELEASE); }
        s->types = t; s->bits = b; s->cap = cap;
    }
    s->types[s->n] = (unsigned char)type; s->bits[s->n++] = bits;
    return 1;
}
static unsigned vs_string(value_stream *s, const char *p, unsigned n) {
    unsigned off = s->pool.n;
    b_u16(&s->pool, n); b_raw(&s->pool, p, n);
    return off;
}
static int stream_index(const char *name, unsigned n) {
    for (unsigned k = 0; k < NSTREAMS; ++k)
        if (str_len(stream_natives[k].name) == n && !memcmp(stream_natives[k].name, name, n)) return (int)k;
    return -1;
}

static unsigned settle_waits, settle_ms;
static unsigned frame;
static unsigned clock_overrides;

/* The native asks composition's resource manager for {total, active,
 * finished}: `mov ecx,[mgr]` at +0x10 and `call [vtbl+0x54]` at +0x2f. We call
 * the same method directly and wait for active == 0, without touching the VM
 * heap, so later object identities are unaffected. */
typedef void (__attribute__((thiscall)) *status_fn)(void *self, unsigned *out);
static void **delayload_mgr;   /* address of composition's resource-manager global */

static void learn_delayload(native_entry *e) {
    const unsigned char *code = (const unsigned char *)e->orig;
    if (code[0x10] != 0x8b || code[0x11] != 0x0d || code[0x2f] != 0xff || code[0x30] != 0x50 || code[0x31] != 0x54) {
        logm("settle: unexpected delayload code, disabled\n", 0, 0, 0, 0);
        return;
    }
    delayload_mgr = *(void ***)(code + 0x12);
}

/* Wait until no delayed load is in flight. Used before the status query and
 * before the counters are cleared, so no completion crosses a reset. */
static void settle_delayload(void) {
    if (!delayload_mgr || !*delayload_mgr) return;
    void *mgr = *delayload_mgr;
    status_fn get = (status_fn)(*(void ***)mgr)[0x54 / 4];
    for (unsigned tries = 0; tries < 20000; ++tries) {
        unsigned st[3] = { 0, 0, 0 };
        get(mgr, st);
        if (st[1] == 0) { if (tries) ++settle_waits; return; }
        Sleep(1); ++settle_ms;
    }
    logm("settle: delayload never reached active 0 at frame %u\n", frame, 0, 0, 0);
}

/* ---------------------------------------------------------------- sync hashes */

/* FNV-1a over 32-bit words of every native result, per interval of
 * SYNC_INTERVAL frames. Object identities are left out (only their type), and
 * so are integer handles that are heap pointers, so the hash is the same in
 * every process that behaves the same. rectrace.py computes it from a trace. */
#define SYNC_SEED 2166136261u
static unsigned sync_hash = SYNC_SEED;
static unsigned *sync_rec, nsync_rec, sync_rec_cap;       /* recorded this run */
static unsigned *sync_expect, nsync_expect;                /* from the replay */
static unsigned sync_checked, sync_bad_frame, sync_bad_count;

static void sync_w(unsigned x) { sync_hash = (sync_hash ^ x) * 16777619u; }
static void sync_result(const native_entry *e, SQInteger r, const sqval *x) {
    sync_w(e->id); sync_w((unsigned)r);
    if (r != 1) return;
    sync_w(x->kind);
    switch (x->kind) {
    case 1: if (!(e->flags & NF_HANDLE)) sync_w(x->a); break;
    case 2: case 3: case 5: case 6: sync_w(x->a); break;
    case 4: sync_w(x->n); for (unsigned i = 0; i < x->n; ++i) sync_w((unsigned char)x->s[i]); break;
    }
}
/* Called at the frame tick that starts a new interval. */
static void sync_close(void) {
    unsigned idx = frame / SYNC_INTERVAL - 1;
    if (capturing) {
        EnterCriticalSection(&cap_lock);
        if (grow((void **)&sync_rec, &sync_rec_cap, nsync_rec, nsync_rec + 1, 4)) sync_rec[nsync_rec++] = sync_hash;
        LeaveCriticalSection(&cap_lock);
    }
    if (playback && idx < nsync_expect) {
        ++sync_checked;
        if (sync_expect[idx] != sync_hash) {
            if (!sync_bad_count) logm("sync: playback differs from the recording in frames %u-%u\n", idx * SYNC_INTERVAL, frame - 1, 0, 0);
            if (!sync_bad_count) sync_bad_frame = idx * SYNC_INTERVAL;
            ++sync_bad_count;
        }
    }
    sync_hash = SYNC_SEED;
}

/* ---------------------------------------------------------------- streams */

static void push_value(HSQUIRRELVM v, const value_stream *st, unsigned type, unsigned bits) {
    SQF(S_POP, void (*)(HSQUIRRELVM, SQInteger))(v, 1);
    if (type == 'f') {
        float f; memcpy(&f, &bits, 4);
        SQF(S_PUSHFLOAT, void (*)(HSQUIRRELVM, float))(v, f);
    } else if (type == 'b') SQF(S_PUSHBOOL, void (*)(HSQUIRRELVM, SQBool))(v, bits != 0);
    else if (type == 's') {
        const unsigned char *q = st->pool.p + bits;
        SQF(S_PUSHSTRING, void (*)(HSQUIRRELVM, const char *, SQInteger))(v, (const char *)q + 2, (SQInteger)(q[0] | q[1] << 8));
    } else if (type == 'n') SQF(S_PUSHNULL, void (*)(HSQUIRRELVM))(v);
    else SQF(S_PUSHINTEGER, void (*)(HSQUIRRELVM, SQInteger))(v, (SQInteger)bits);
}

static void capture_value(value_stream *c, HSQUIRRELVM v) {
    unsigned ty = sq_gettype_(v, -1) & 0xFFFFFF;
    EnterCriticalSection(&cap_lock);
    switch (ty) {
    case 0x1: vs_push(c, 'n', 0); break;
    case 0x2: { SQInteger x = 0; SQF(S_GETINTEGER, SQRESULT (*)(HSQUIRRELVM, SQInteger, SQInteger *))(v, -1, &x); vs_push(c, 'i', (unsigned)x); break; }
    case 0x4: { unsigned x = 0; SQF(S_GETFLOAT, SQRESULT (*)(HSQUIRRELVM, SQInteger, void *))(v, -1, &x); vs_push(c, 'f', x); break; }
    case 0x8: { SQBool x = 0; SQF(S_GETBOOL, SQRESULT (*)(HSQUIRRELVM, SQInteger, SQBool *))(v, -1, &x); vs_push(c, 'b', x != 0); break; }
    case 0x10: {
        const char *s = NULL; unsigned n = 0;
        SQF(S_GETSTRING, SQRESULT (*)(HSQUIRRELVM, SQInteger, const char **))(v, -1, &s);
        if (s) while (s[n] && n < 65535) ++n;
        vs_push(c, 's', vs_string(c, s, n));
        break;
    }
    default: vs_push(c, 'k', 0); break;
    }
    LeaveCriticalSection(&cap_lock);
}

static void stream_result(const native_entry *e, HSQUIRRELVM v) {
    unsigned k = (unsigned)e->value;
    value_stream *st = &streams[k];
    if (st->cursor < st->n) {
        unsigned type = st->types[st->cursor], bits = st->bits[st->cursor];
        ++st->cursor; ++st->fed;
        if (type != 'k') push_value(v, st, type, bits);
    } else if (synthetic && (pins & PIN_AUDIO) && stream_natives[k].pin) {
        push_value(v, st, (unsigned)stream_natives[k].type, stream_natives[k].pinned);
        ++st->pinned;
    }
    /* Under the liquid frame sync the liquid is reproducible: its results are left out
     * of the replay (RF_LIQUID_SYNC), and its playback re-runs the liquid the same way. */
    if (capturing && !(liquid_frame_sync && stream_is_liquid(k))) capture_value(&captured[k], v);
}

/* ---------------------------------------------------------------- natives */

__attribute__((used)) SQInteger __cdecl native_handler(native_entry *e, HSQUIRRELVM v) {
    if ((e->flags & NF_SETTLE) && (pins & PIN_LOADS)) settle_delayload();
    if (tracing) {
        EnterCriticalSection(&lock);
        SQInteger top = sq_gettop_(v);
        t_u8(TAG_NCALL); t_u16(e->id); t_u8((unsigned)depth); t_u8((unsigned)top);
        for (int i = 1; i <= top && i <= 32; ++i) t_value(v, i);
        LeaveCriticalSection(&lock);
    }
    ++depth;
    in_loadstat = (e->flags & NF_LOADSTAT) && (pins & PIN_LOADS);
    SQInteger r = ((SQFUNCTION)e->orig)(v);
    in_loadstat = 0;
    --depth;
    if ((e->flags & NF_SETTLE_AFTER) && (pins & PIN_LOADS)) { settle_delayload(); ++resource_requests; }
    if (e->flags & NF_LOADCLEAR) resource_requests = 0;
    if ((e->flags & NF_CLOCK) && (pins & PIN_CLOCK) && r == 1) {
        /* 60 ticks per second, in milliseconds, from an arbitrary epoch. */
        SQF(S_POP, void (*)(HSQUIRRELVM, SQInteger))(v, 1);
        SQF(S_PUSHINTEGER, void (*)(HSQUIRRELVM, SQInteger))(v, (SQInteger)(1000000u + frame * 50u / 3u));
        ++clock_overrides;
    } else if ((e->flags & NF_STREAM) && r == 1) {
        stream_result(e, v);
    } else if ((e->flags & NF_CONST) && (pins & PIN_FPS) && r == 1) {
        SQF(S_POP, void (*)(HSQUIRRELVM, SQInteger))(v, 1);
        SQF(S_PUSHINTEGER, void (*)(HSQUIRRELVM, SQInteger))(v, e->value);
        ++clock_overrides;
    }
    sqval x = { 0, 0, 0, NULL, 0 };
    if (r == 1) read_value(v, -1, &x);
    sync_result(e, r, &x);
    if (tracing) {
        EnterCriticalSection(&lock);
        t_u8(TAG_NRET); t_u16(e->id); t_u32((unsigned)r);
        if (r == 1) t_sqval(&x);
        LeaveCriticalSection(&lock);
    }
    return r;
}

__attribute__((naked)) static void native_dispatch(void) {
    __asm__ volatile(
        "pushl 4(%esp)\n\t"
        "pushl %eax\n\t"
        "calll _native_handler\n\t"
        "addl $8, %esp\n\t"
        "retl\n\t");
}

static void hk_newclosure(HSQUIRRELVM v, SQFUNCTION fn, unsigned nfree) {
    void *use = (void *)fn;
    unsigned m = module_of((unsigned)fn);
    if (nnatives < MAX_NATIVES && m != 255) {
        unsigned char *t = arena_take(10);
        if (t) {
            native_entry *e = &natives[nnatives];
            e->orig = (void *)fn; e->id = nnatives; e->flags = 0; e->value = 0;
            t[0] = 0xB8; put32(t + 1, (unsigned)e);
            t[5] = 0xE9; put32(t + 6, (unsigned)native_dispatch - (unsigned)(t + 10));
            use = t;
            const char *name = NULL;
            if ((sq_gettype_(v, -1) & 0xFFFFFF) == 0x10)
                SQF(S_GETSTRING, SQRESULT (*)(HSQUIRRELVM, SQInteger, const char **))(v, -1, &name);
            if (name && str_eq(name, "_composition_get_delayloadstatus")) { e->flags |= NF_SETTLE | NF_LOADSTAT; learn_delayload(e); }
            if (name && str_eq(name, "_composition_clear_delayloadstatus")) e->flags |= NF_SETTLE | NF_LOADCLEAR;
            if (name && str_eq(name, "_composition_create_resource")) e->flags |= NF_SETTLE_AFTER;
            if (name && str_eq(name, "_system_get_time")) e->flags |= NF_CLOCK;
            if (name && (str_eq(name, "_system_get_updatefps") || str_eq(name, "_system_get_renderfps"))) { e->flags |= NF_CONST; e->value = 60; }
            if (name && str_eq(name, "_vspace_regist")) e->flags |= NF_HANDLE;
            int k = name ? stream_index(name, str_len(name)) : -1;
            if (k >= 0 && (!str_eq(name, "getevent") || str_eq(mods[m].name, "plang.avs"))) {
                e->flags |= NF_STREAM; e->value = k;
            }
            EnterCriticalSection(&lock);
            t_u8(TAG_NATIVE_DEF); t_u16(nnatives); t_u8(m); t_u32((unsigned)fn - mods[m].base); t_str(name, 80);
            LeaveCriticalSection(&lock);
            ++nnatives;
        }
    }
    SQF(S_NEWCLOSURE, void (*)(HSQUIRRELVM, void *, unsigned))(v, use, nfree);
}

/* The kernel rewrites a few root globals every tick from the environment:
 * ::is_skipframe from wall-clock pacing (logic still runs once per tick) and
 * the client/screen sizes from the real window. Pinning them keeps scripts
 * independent of machine speed, monitor and desktop state. */
static unsigned skipframe_overrides;
static const struct { const char *key; unsigned type; int value; } global_pins[] = {
    {"is_skipframe", 0x8, 0},
    {"_CLIENT_WIDTH", 0x2, 1280}, {"_CLIENT_HEIGHT", 0x2, 720},
    {"_SCREEN_WIDTH", 0x2, 1920}, {"_SCREEN_HEIGHT", 0x2, 1080},
};
static void pin_loadstat(HSQUIRRELVM v) {
    if ((sq_gettype_(v, -2) & 0xFFFFFF) != 0x10 || (sq_gettype_(v, -1) & 0xFFFFFF) != 0x2) return;
    const char *k = NULL; SQInteger x = 0;
    SQF(S_GETSTRING, SQRESULT (*)(HSQUIRRELVM, SQInteger, const char **))(v, -2, &k);
    SQF(S_GETINTEGER, SQRESULT (*)(HSQUIRRELVM, SQInteger, SQInteger *))(v, -1, &x);
    if (!k) return;
    int want;
    if (str_eq(k, "total") || str_eq(k, "finished")) want = resource_requests;
    else if (str_eq(k, "active")) want = 0;
    else return;
    if (x == want) return;
    SQF(S_POP, void (*)(HSQUIRRELVM, SQInteger))(v, 1);
    SQF(S_PUSHINTEGER, void (*)(HSQUIRRELVM, SQInteger))(v, want);
    ++skipframe_overrides;
}

static void pin_writes(HSQUIRRELVM v, int has_key) {
    if (in_loadstat && has_key) { pin_loadstat(v); return; }
    if (!(pins & PIN_GLOBALS) || !has_key || depth) return;
    if ((sq_gettype_(v, -2) & 0xFFFFFF) != 0x10) return;
    unsigned ty = sq_gettype_(v, -1) & 0xFFFFFF;
    const char *k = NULL;
    SQF(S_GETSTRING, SQRESULT (*)(HSQUIRRELVM, SQInteger, const char **))(v, -2, &k);
    if (!k || (k[0] != '_' && k[0] != 'i')) return;
    for (unsigned i = 0; i < sizeof global_pins / sizeof global_pins[0]; ++i) {
        if (ty != global_pins[i].type || !str_eq(k, global_pins[i].key)) continue;
        if (ty == 0x8) {
            SQBool b = 0;
            SQF(S_GETBOOL, SQRESULT (*)(HSQUIRRELVM, SQInteger, SQBool *))(v, -1, &b);
            if ((int)(b != 0) == global_pins[i].value) return;
            SQF(S_POP, void (*)(HSQUIRRELVM, SQInteger))(v, 1);
            SQF(S_PUSHBOOL, void (*)(HSQUIRRELVM, SQBool))(v, (SQBool)global_pins[i].value);
        } else {
            SQInteger x = 0;
            SQF(S_GETINTEGER, SQRESULT (*)(HSQUIRRELVM, SQInteger, SQInteger *))(v, -1, &x);
            if (x == global_pins[i].value) return;
            SQF(S_POP, void (*)(HSQUIRRELVM, SQInteger))(v, 1);
            SQF(S_PUSHINTEGER, void (*)(HSQUIRRELVM, SQInteger))(v, global_pins[i].value);
        }
        ++skipframe_overrides;
        return;
    }
}

static void t_write(unsigned kind, HSQUIRRELVM v, SQInteger idx, int has_key) {
    pin_writes(v, has_key);
    if (!tracing) return;
    EnterCriticalSection(&lock);
    t_u8(TAG_SET); t_u8(kind); t_u8((unsigned)depth);
    t_value(v, idx);
    if (has_key) t_value(v, -2);
    t_value(v, -1);
    LeaveCriticalSection(&lock);
}
static SQRESULT hk_set(HSQUIRRELVM v, SQInteger idx) { t_write(0, v, idx, 1); return SQF(S_SET, SQRESULT (*)(HSQUIRRELVM, SQInteger))(v, idx); }
static SQRESULT hk_rawset(HSQUIRRELVM v, SQInteger idx) { t_write(1, v, idx, 1); return SQF(S_RAWSET, SQRESULT (*)(HSQUIRRELVM, SQInteger))(v, idx); }
static SQRESULT hk_newslot(HSQUIRRELVM v, SQInteger idx, SQBool st) { t_write(2, v, idx, 1); return SQF(S_NEWSLOT, SQRESULT (*)(HSQUIRRELVM, SQInteger, SQBool))(v, idx, st); }
static SQRESULT hk_arrayappend(HSQUIRRELVM v, SQInteger idx) { t_write(3, v, idx, 0); return SQF(S_ARRAYAPPEND, SQRESULT (*)(HSQUIRRELVM, SQInteger))(v, idx); }

static SQRESULT hk_call(HSQUIRRELVM v, SQInteger params, SQBool retval, SQBool raise) {
    if (!tracing) return SQF(S_CALL, SQRESULT (*)(HSQUIRRELVM, SQInteger, SQBool, SQBool))(v, params, retval, raise);
    EnterCriticalSection(&lock);
    t_u8(TAG_CALL); t_u8((unsigned)depth); t_value(v, -(params + 1)); t_u8((unsigned)params);
    for (int i = (int)params; i >= 1 && i <= 32; --i) t_value(v, -i);
    LeaveCriticalSection(&lock);
    SQRESULT r = SQF(S_CALL, SQRESULT (*)(HSQUIRRELVM, SQInteger, SQBool, SQBool))(v, params, retval, raise);
    EnterCriticalSection(&lock);
    t_u8(TAG_CALLRET); t_u32((unsigned)r); t_u8(retval && r >= 0);
    if (retval && r >= 0) t_value(v, -1);
    LeaveCriticalSection(&lock);
    return r;
}

static SQRESULT hk_wakeupvm(HSQUIRRELVM v, SQBool resumedret, SQBool retval, SQBool raise, SQBool throwerr) {
    if (!tracing) return SQF(S_WAKEUPVM, SQRESULT (*)(HSQUIRRELVM, SQBool, SQBool, SQBool, SQBool))(v, resumedret, retval, raise, throwerr);
    EnterCriticalSection(&lock);
    t_u8(TAG_WAKE); t_u8(resumedret != 0);
    if (resumedret) t_value(v, -1);
    LeaveCriticalSection(&lock);
    SQRESULT r = SQF(S_WAKEUPVM, SQRESULT (*)(HSQUIRRELVM, SQBool, SQBool, SQBool, SQBool))(v, resumedret, retval, raise, throwerr);
    EnterCriticalSection(&lock);
    t_u8(TAG_WAKERET); t_u32((unsigned)r);
    LeaveCriticalSection(&lock);
    return r;
}

static void install_sqapi_hooks(void) {
    void ***slot = (void ***)(sq_base + 0x77df8);
    void **api = *slot;
    if (!api || (unsigned)api[0] != sq_base + 0x622a4) {
        logm("sqapi: unexpected object %x vtable %x\n", (unsigned)api, api ? (unsigned)api[0] : 0, 0, 0);
        return;
    }
    for (int i = 0; i < SQAPI_SLOTS; ++i) sqapi_orig[i] = api[i];
    sqapi = api;
    api[S_NEWCLOSURE] = (void *)hk_newclosure;
    api[S_SET] = (void *)hk_set;
    api[S_RAWSET] = (void *)hk_rawset;
    api[S_NEWSLOT] = (void *)hk_newslot;
    api[S_ARRAYAPPEND] = (void *)hk_arrayappend;
    api[S_CALL] = (void *)hk_call;
    api[S_WAKEUPVM] = (void *)hk_wakeupvm;
    logm("sqapi: hooked object %x vm %x\n", (unsigned)api, *(unsigned *)(sq_base + 0x77e00), 0, 0);
}

/* ---------------------------------------------------------------- scripted input */

typedef struct { unsigned frame, vk, hold; } key_event;
#define VK_UNFOCUS 0x100u   /* "<frame> UNFOCUS [n]": another window is in front */
static key_event *keys;
static unsigned nkeys, keys_cap;
/* Controller states (XINPUT_STATE) for slots 0-3. An entry holds from its
 * frame until the next entry for the same slot. */
typedef struct { unsigned frame; unsigned char slot, connected, state[16], pad_[2]; } pad_event;
static pad_event *pads;
static unsigned npads, pads_cap, pad_cursor;
static unsigned char pad_on[4], pad_state[4][16];
static unsigned char held[256];
static HWND main_hwnd;
static HANDLE child_process;

static int cmp_key(const void *a, const void *b) {
    const key_event *x = a, *y = b;
    if (x->frame != y->frame) return x->frame < y->frame ? -1 : 1;
    return x->vk < y->vk ? -1 : x->vk > y->vk;
}
static int cmp_pad(const void *a, const void *b) {
    const pad_event *x = a, *y = b;
    if (x->frame != y->frame) return x->frame < y->frame ? -1 : 1;
    return x->slot < y->slot ? -1 : x->slot > y->slot;
}
static int cmp_pad_slot(const void *a, const void *b) {
    const pad_event *x = a, *y = b;
    if (x->slot != y->slot) return x->slot < y->slot ? -1 : 1;
    return x->frame < y->frame ? -1 : x->frame > y->frame;
}
static void add_key(unsigned f, unsigned vk, unsigned hold) {
    if (grow((void **)&keys, &keys_cap, nkeys, nkeys + 1, sizeof(key_event))) { keys[nkeys].frame = f; keys[nkeys].vk = vk; keys[nkeys].hold = hold; ++nkeys; }
}
static void add_pad(unsigned f, unsigned slot, int connected, const unsigned char *state) {
    if (!grow((void **)&pads, &pads_cap, npads, npads + 1, sizeof(pad_event))) return;
    pad_event *p = &pads[npads++];
    memset(p, 0, sizeof *p);
    p->frame = f; p->slot = (unsigned char)slot; p->connected = (unsigned char)(connected != 0);
    if (connected) memcpy(p->state, state, 16);
}

/* input.avs queries the same key more than once per frame. Save only changes,
 * keyed by the API, key, and occurrence within the frame. */
enum { KEYSTATE_CHANNEL = 256, FOCUS_CHANNEL = 512, RAW_CHANNELS = 513, MAX_RAW_CHANGES = 1 << 20 };
typedef struct { unsigned frame, channel, ordinal, value, next; } raw_change;
typedef struct { unsigned frame, ordinal, value, next, tail; } raw_channel;
static raw_change *raw_inputs, *raw_recorded;
static unsigned nraw_inputs, raw_inputs_cap, nraw_recorded, raw_recorded_cap;
static unsigned raw_missed, raw_consumed;
static int raw_enabled, raw_record_failed;
static raw_channel raw_play[RAW_CHANNELS], raw_capture[RAW_CHANNELS];

static int add_raw_input(unsigned f, unsigned channel, unsigned ordinal, unsigned value) {
    if (channel >= RAW_CHANNELS || !ordinal || value > 0xffff || (channel == FOCUS_CHANNEL && value > 1)
            || nraw_inputs >= MAX_RAW_CHANGES) return 0;
    raw_channel *s = &raw_play[channel];
    if (s->tail) {
        const raw_change *prev = &raw_inputs[s->tail - 1];
        if (prev->frame > f || (prev->frame == f && prev->ordinal >= ordinal)) return 0;
    }
    if (!grow((void **)&raw_inputs, &raw_inputs_cap, nraw_inputs, nraw_inputs + 1, sizeof(raw_change))) return 0;
    if (s->tail) raw_inputs[s->tail - 1].next = nraw_inputs + 1;
    else s->next = nraw_inputs + 1;
    raw_inputs[nraw_inputs++] = (raw_change){f, channel, ordinal, value, 0};
    s->tail = nraw_inputs;
    return 1;
}

static int parse_raw_input(char *p, char *end) {
    unsigned fields[4];
    for (unsigned i = 0; i < 4; ++i) {
        while (p < end && *p == ' ') ++p;
        if (p == end || *p < '0' || *p > '9') return 0;
        unsigned value = 0;
        while (p < end && *p >= '0' && *p <= '9') {
            unsigned digit = (unsigned)(*p++ - '0');
            if (value > (0xffffffffu - digit) / 10u) return 0;
            value = value * 10 + digit;
        }
        fields[i] = value;
    }
    return (p == end || *p == '\r') && add_raw_input(fields[0], fields[1], fields[2], fields[3]);
}

static unsigned raw_ordinal(raw_channel *s, unsigned at) {
    if (s->frame != at) { s->frame = at; s->ordinal = 0; }
    return ++s->ordinal;
}

static unsigned raw_input(unsigned channel, unsigned result) {
    unsigned at = frame;
    if (synthetic && raw_enabled) {
        raw_channel *s = &raw_play[channel];
        unsigned ordinal = raw_ordinal(s, at);
        while (s->next) {
            const raw_change *event = &raw_inputs[s->next - 1];
            if (event->frame > at || (event->frame == at && event->ordinal > ordinal)) break;
            if (event->frame != at || event->ordinal != ordinal) ++raw_missed;
            ++raw_consumed;
            s->value = event->value;
            s->next = event->next;
        }
        result = s->value;
    }
    if (capturing && (!synthetic || raw_enabled)) {
        EnterCriticalSection(&cap_lock);
        raw_channel *s = &raw_capture[channel];
        unsigned ordinal = raw_ordinal(s, at);
        if (result != s->value) {
            if (nraw_recorded < MAX_RAW_CHANGES && grow((void **)&raw_recorded, &raw_recorded_cap,
                    nraw_recorded, nraw_recorded + 1, sizeof(raw_change))) {
                raw_recorded[nraw_recorded++] = (raw_change){at, channel, ordinal, result, 0};
                s->value = result;
            } else raw_record_failed = 1;
        }
        LeaveCriticalSection(&cap_lock);
    }
    return result;
}

static unsigned key_code(const char *s, unsigned n) {
    static const struct { const char *name; unsigned vk; } names[] = {
        {"UP", 0x26}, {"DOWN", 0x28}, {"LEFT", 0x25}, {"RIGHT", 0x27}, {"ENTER", 0x0D}, {"ESC", 0x1B},
        {"SPACE", 0x20}, {"SHIFT", 0x10}, {"LSHIFT", 0xA0}, {"CTRL", 0x11}, {"TAB", 0x09},
    };
    char k[16]; if (n >= 16) return 0;
    memcpy(k, s, n); k[n] = 0;
    if (n == 1 && ((k[0] >= 'A' && k[0] <= 'Z') || (k[0] >= '0' && k[0] <= '9'))) return (unsigned)k[0];
    if (n == 1 && k[0] >= 'a' && k[0] <= 'z') return (unsigned)(k[0] - 32);
    if ((k[0] == 'F' || k[0] == 'f') && n >= 2 && n <= 3) {
        unsigned x = 0; for (unsigned i = 1; i < n; ++i) x = x * 10 + (unsigned)(k[i] - '0');
        if (x >= 1 && x <= 12) return 0x6F + x;
    }
    if (n > 2 && k[0] == '0' && k[1] == 'x') { unsigned x = 0; for (unsigned i = 2; i < n; ++i) { char c = k[i]; x = x * 16 + (unsigned)(c <= '9' ? c - '0' : (c | 32) - 'a' + 10); } return x & 0xFF; }
    for (unsigned i = 0; i < sizeof names / sizeof names[0]; ++i) if (str_ieq(k, names[i].name)) return names[i].vk;
    return 0;
}

/* "S <native> <f|i|b> <value>": f is 8 hex digits of float bits, i and b decimal. */
static void parse_stream_line(char *p, char *end) {
    char *name = p; while (p < end && *p != ' ') ++p;
    unsigned nlen = (unsigned)(p - name);
    while (p < end && *p == ' ') ++p;
    char type = p < end ? *p++ : 0;
    while (p < end && *p == ' ') ++p;
    int neg = p < end && *p == '-'; if (neg) ++p;
    unsigned x = 0;
    for (; p < end && *p != '\r' && *p != ' '; ++p) {
        char c = *p;
        x = type == 'f' ? x * 16 + (unsigned)(c <= '9' ? c - '0' : (c | 32) - 'a' + 10) : x * 10 + (unsigned)(c - '0');
    }
    if (neg) x = 0u - x;
    int k = stream_index(name, nlen);
    if (k >= 0 && (type == 'f' || type == 'i' || type == 'b')) vs_push(&streams[k], (unsigned)type, x);
}

/* Text pad lines mean "this frame only"; turn them into change entries. */
static void pads_from_lines(void) {
    unsigned n = npads;
    sort_items(pads, n, sizeof(pad_event), cmp_pad_slot);
    for (unsigned i = 0; i < n; ++i) {
        int last = i + 1 == n || pads[i + 1].slot != pads[i].slot;
        if (last || pads[i + 1].frame != pads[i].frame + 1) add_pad(pads[i].frame + 1, pads[i].slot, 0, NULL);
    }
    sort_items(pads, npads, sizeof(pad_event), cmp_pad);
}

static void load_input_script(const WCHAR *path) {
    buf_t f = { 0 };
    if (read_file(path, &f) != 1) { logm("input: cannot open script\n", 0, 0, 0, 0); return; }
    char *buf = (char *)f.p;
    buf[f.n] = 0;
    synthetic = 1;
    for (char *p = buf; *p;) {
        char *line = p; while (*p && *p != '\n') ++p;
        char *end = p; if (*p) ++p;
        while (line < end && (*line == ' ' || *line == '\t')) ++line;
        if (line >= end || *line == '#') continue;
        if (line[0] == 'K' && (line + 1 == end || line[1] == ' ' || line[1] == '\r')) {
            raw_enabled = 1;
            if (line + 1 < end && line[1] != '\r' && !parse_raw_input(line + 1, end)) {
                logm("input: malformed exact key sample\n", 0, 0, 0, 0); ExitProcess(19);
            }
            continue;
        }
        if (line[0] == 'S' && line + 1 < end && line[1] == ' ') { parse_stream_line(line + 2, end); continue; }
        unsigned fields[3] = { 0, 0, 2 }; unsigned nf = 0;
        char *toks[3] = { 0, 0, 0 }; unsigned lens[3] = { 0, 0, 0 };
        while (line < end && nf < 3) {
            while (line < end && (*line == ' ' || *line == '\t' || *line == '\r')) ++line;
            char *tok = line; while (line < end && *line != ' ' && *line != '\t' && *line != '\r') ++line;
            if (tok == line) break;
            toks[nf] = tok; lens[nf] = (unsigned)(line - tok);
            if (nf == 1) fields[1] = key_code(tok, lens[1]);
            else { unsigned x = 0; for (char *c = tok; c < line; ++c) x = x * 10 + (unsigned)(*c - '0'); fields[nf] = x; }
            ++nf;
        }
        /* "<frame> PAD <32 hex digits>" is slot 0; PAD1-PAD3 the other slots. */
        if (nf == 3 && (lens[1] == 3 || lens[1] == 4) && str_ieq_n(toks[1], "PAD", 3) && lens[2] == 32) {
            unsigned slot = lens[1] == 4 ? (unsigned)(toks[1][3] - '0') : 0;
            if (slot > 3) continue;
            unsigned char st[16];
            for (unsigned i = 0; i < 16; ++i) st[i] = (unsigned char)(hex_digit(toks[2][i * 2]) * 16 + hex_digit(toks[2][i * 2 + 1]));
            add_pad(fields[0], slot, 1, st);
            continue;
        }
        if (nf >= 2 && lens[1] == 7 && str_ieq_n(toks[1], "UNFOCUS", 7)) fields[1] = VK_UNFOCUS;
        if (nf >= 2 && fields[1]) add_key(fields[0], fields[1], fields[2]);
    }
    buf_free(&f);
    pads_from_lines();
    sort_items(keys, nkeys, sizeof(key_event), cmp_key);
    logm("input: %u scripted key events, %u pad changes\n", nkeys, npads, 0, 0);
    for (unsigned k = 0; k < NSTREAMS; ++k) if (streams[k].n) logs("input: %s %u recorded results\n", stream_natives[k].name, streams[k].n, 0);
}

static int dinput_log;
#include "dinput_replay.h"

/* Decode a replay file's body (the launcher has already checked the game
 * version and prepared the saves). The file's pins replace the defaults. */
static int load_replay(const WCHAR *path) {
    buf_t f = { 0 };
    if (read_file(path, &f) != 1) { logw("replay: cannot read %S\n", path, 0); return 0; }
    const char *why = replay_check(f.p, f.n);
    if (why) { logs("replay: %s\n", why, 0, 0); buf_free(&f); return 0; }
    rd_t file = { f.p, f.n, 12, 0 }, c;
    unsigned tag;
    while (replay_chunk(&file, &tag, &c)) {
        if (tag == T_INFO) {
            unsigned ver = r_u32(&c);
            pins = r_u32(&c); replay_frames = r_u32(&c); replay_flags = r_u32(&c);
            logm("replay: recorder version %u pins %x frames %u flags %x\n", ver, pins, replay_frames, replay_flags);
        } else if (tag == T_KEYS) {
            unsigned n = r_u32(&c), start = 0;
            for (unsigned i = 0; i < n && !c.bad; ++i) {
                start += r_var(&c);
                unsigned code = r_var(&c), hold = r_var(&c);
                if (code <= VK_UNFOCUS) add_key(start, code, hold);
            }
        } else if (tag == T_KRAW) {
            unsigned n = r_u32(&c), at = 0;
            if (raw_enabled || n > MAX_RAW_CHANGES) c.bad = 1;
            raw_enabled = 1;
            for (unsigned i = 0; i < n && !c.bad; ++i) {
                unsigned delta = r_var(&c);
                unsigned channel = r_var(&c), packed = r_u8(&c);
                unsigned ordinal = (packed >> 2) + 1, value = packed & 3;
                if (packed == 0x80) { ordinal = r_var(&c); value = r_var(&c); }
                else if (packed >= 0x40) c.bad = 1;
                if (delta > 0xffffffffu - at || value > 0xffff) c.bad = 1;
                if (!c.bad) {
                    at += delta;
                    if (!add_raw_input(at, channel, ordinal, (value >> 1) | ((value & 1) << 15))) c.bad = 1;
                }
            }
            if (c.bad || c.at != c.n) { logm("replay: malformed KRAW chunk\n", 0, 0, 0, 0); buf_free(&f); return 0; }
        } else if (tag == T_PADS) {
            unsigned n = r_u32(&c), at = 0;
            for (unsigned i = 0; i < n && !c.bad; ++i) {
                at += r_var(&c);
                unsigned s = r_u8(&c);
                const unsigned char *st = s & 0x80 ? r_take(&c, 16) : NULL;
                if ((s & 0x7F) < 4 && !c.bad) add_pad(at, s & 0x7F, st != NULL, st);
            }
        } else if (tag == T_STRM) {
            unsigned nlen = r_u16(&c);
            const char *name = (const char *)r_take(&c, nlen);
            int k = name ? stream_index(name, nlen) : -1;
            unsigned calls = r_u32(&c), runs = r_u32(&c);
            if (k < 0) { logm("replay: skipped a stream this recorder does not feed (%u values)\n", calls, 0, 0, 0); continue; }
            value_stream *st = &streams[k];
            for (unsigned i = 0; i < runs && !c.bad && st->n < calls; ++i) {
                unsigned rep = r_var(&c), type = r_u8(&c), bits = 0;
                if (type == 'i') { unsigned z = r_var(&c); bits = (z >> 1) ^ (0u - (z & 1)); }
                else if (type == 'f') bits = r_u32(&c);
                else if (type == 'b') bits = r_u8(&c);
                else if (type == 's') { unsigned n = r_u16(&c); const unsigned char *s = r_take(&c, n); bits = s ? vs_string(st, (const char *)s, n) : 0; }
                else if (type != 'n' && type != 'k') c.bad = 1;
                if (rep > calls - st->n) c.bad = 1;
                for (unsigned j = 0; j < rep && !c.bad; ++j) vs_push(st, type, bits);
            }
        } else if (tag == T_DINP) {
            if (!dinp_get(&c)) { logm("replay: DINP chunk unreadable, recorded controllers will not play\n", 0, 0, 0, 0); di_ndev = di_nentries = 0; }
            else logm("replay: %u DirectInput controllers, %u recorded results\n", di_ndev, di_nentries, 0, 0);
            continue;
        } else if (tag == T_VBND) {
            if (vbnd_play) continue;
            vbnd_play = vbnd_get(&c, &vbnd_play_n);
            if (!vbnd_play) logm("replay: VBND chunk unreadable, entity bounds will not be restored\n", 0, 0, 0, 0);
        } else if (tag == T_SYNC) {
            unsigned interval = r_u32(&c), n = r_u32(&c);
            if (interval != SYNC_INTERVAL || n > c.n / 4) continue;
            sync_expect = VirtualAlloc(NULL, n * 4 + 4, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
            if (!sync_expect) continue;
            for (unsigned i = 0; i < n; ++i) sync_expect[i] = r_u32(&c);
            nsync_expect = c.bad ? 0 : n;
        }
        if (c.bad) logm("replay: damaged chunk %x\n", tag, 0, 0, 0);
    }
    buf_free(&f);
    sort_items(keys, nkeys, sizeof(key_event), cmp_key);
    sort_items(pads, npads, sizeof(pad_event), cmp_pad);
    synthetic = playback = 1;
    logm("replay: %u key events, %u pad changes, %u sync hashes, %u entity bounds\n", nkeys, npads, nsync_expect, vbnd_play_n);
    for (unsigned k = 0; k < NSTREAMS; ++k) if (streams[k].n) logs("replay: %s %u recorded results\n", stream_natives[k].name, streams[k].n, 0);
    return 1;
}

/* Keys sorted by start frame; the ones that may still be held are kept in a
 * small active list, so each frame costs only the events around it. */
static unsigned key_cursor, active[4096], nactive;
static int unfocused;
static void update_held(void) {
    memset(held, 0, sizeof held);
    unfocused = 0;
    unsigned j = 0;
    for (unsigned i = 0; i < nactive; ++i) {
        const key_event *k = &keys[active[i]];
        if (frame - k->frame < k->hold) active[j++] = active[i];
    }
    nactive = j;
    for (; key_cursor < nkeys && keys[key_cursor].frame <= frame; ++key_cursor)
        if (frame - keys[key_cursor].frame < keys[key_cursor].hold && nactive < 4096) active[nactive++] = key_cursor;
    for (unsigned i = 0; i < nactive; ++i) {
        unsigned vk = keys[active[i]].vk;
        if (vk == VK_UNFOCUS) unfocused = 1; else held[vk & 0xFF] = 1;
    }
    for (; pad_cursor < npads && pads[pad_cursor].frame <= frame; ++pad_cursor) {
        const pad_event *p = &pads[pad_cursor];
        pad_on[p->slot] = p->connected;
        memcpy(pad_state[p->slot], p->state, 16);
    }
}

/* ---------------------------------------------------------------- input capture */

/* Mirrors rectrace.py: a key counts as held in a frame if any read in that
 * frame saw it down and input.avs had not yet seen another window in front;
 * controllers keep the first state read in each frame. */
static unsigned input_mod = 255;
static unsigned run_start[VK_UNFOCUS + 1], run_last[VK_UNFOCUS + 1];
static unsigned char run_open[VK_UNFOCUS + 1];
static key_event *cap_keys;
static unsigned ncap_keys, cap_keys_cap;
static unsigned cap_unfocus_frame;               /* frame + 1 */
static pad_event *cap_pads;
static unsigned ncap_pads, cap_pads_cap;
static unsigned cap_pad_seen[4];                 /* frame + 1 */
static unsigned char cap_pad_on[4], cap_pad_state[4][16];

static void cap_emit(unsigned code) {
    if (grow((void **)&cap_keys, &cap_keys_cap, ncap_keys, ncap_keys + 1, sizeof(key_event))) {
        key_event *k = &cap_keys[ncap_keys++];
        k->frame = run_start[code]; k->vk = code; k->hold = run_last[code] - run_start[code] + 1;
    }
    run_open[code] = 0;
}
static void cap_mark(unsigned code, unsigned f) {
    EnterCriticalSection(&cap_lock);
    if (run_open[code] && f <= run_last[code] + 1) { if (f > run_last[code]) run_last[code] = f; }
    else {
        if (run_open[code]) cap_emit(code);
        run_open[code] = 1; run_start[code] = run_last[code] = f;
    }
    LeaveCriticalSection(&cap_lock);
}
static void cap_key(unsigned vk, short r) {
    if (capturing && (r & 0x8000) && cap_unfocus_frame != frame + 1) cap_mark(vk & 0xFF, frame);
}
static void cap_pad(unsigned idx, DWORD r, const void *state) {
    if (!capturing || idx >= 4 || cap_pad_seen[idx] == frame + 1) return;
    cap_pad_seen[idx] = frame + 1;
    unsigned char on = r == 0;
    if (on == cap_pad_on[idx] && (!on || !memcmp(state, cap_pad_state[idx], 16))) return;
    EnterCriticalSection(&cap_lock);
    if (grow((void **)&cap_pads, &cap_pads_cap, ncap_pads, ncap_pads + 1, sizeof(pad_event))) {
        pad_event *p = &cap_pads[ncap_pads++];
        memset(p, 0, sizeof *p);
        p->frame = frame; p->slot = (unsigned char)idx; p->connected = on;
        if (on) memcpy(p->state, state, 16);
    }
    LeaveCriticalSection(&cap_lock);
    cap_pad_on[idx] = on;
    if (on) memcpy(cap_pad_state[idx], state, 16);
}

/* ---------------------------------------------------------------- replay writer */

static buf_t game_chunk, save_chunk;   /* payloads prepared at start */
static SYSTEMTIME start_time;
static unsigned replay_writes;

/* "name size sha256hex;..." from the launcher. */
static void parse_game_info(const char *s) {
    unsigned count = 0, at = 0;
    buf_t body = { 0 };
    while (s[at]) {
        unsigned n0 = at; while (s[at] && s[at] != ' ') ++at;
        unsigned nlen = at - n0; if (s[at]) ++at;
        unsigned size = 0; while (s[at] >= '0' && s[at] <= '9') size = size * 10 + (unsigned)(s[at++] - '0');
        if (s[at] == ' ') ++at;
        unsigned char h[32]; int ok = nlen > 0;
        for (unsigned i = 0; i < 32 && ok; ++i) {
            int hi = hex_digit(s[at]), lo = hi >= 0 ? hex_digit(s[at + 1]) : -1;
            if (hi < 0 || lo < 0) ok = 0; else { h[i] = (unsigned char)(hi * 16 + lo); at += 2; }
        }
        while (s[at] && s[at] != ';') ++at;
        if (s[at] == ';') ++at;
        if (!ok) continue;
        b_str(&body, s + n0, nlen); b_u32(&body, size); b_u32(&body, 0); b_raw(&body, h, 32);
        ++count;
    }
    b_u32(&game_chunk, count);
    b_raw(&game_chunk, body.p, body.n);
    buf_free(&body);
}

static void save_path(WCHAR *out, unsigned cap, const char *name) {
    if (save_dir[0]) { WCHAR sep[2] = { '\\', 0 }; WCHAR dir[620]; wcopy(dir, 620, save_dir, sep); wcopy_ascii(out, cap, dir, name); }
    else wcopy_ascii(out, cap, NULL, name);
}

/* The saves the game is about to read, before it runs. */
static void snapshot_saves(void) {
    static const char *names[] = { "save.dat", "system.dat" };
    b_u32(&save_chunk, 2);
    for (unsigned i = 0; i < 2; ++i) {
        WCHAR path[700]; buf_t data = { 0 };
        save_path(path, 700, names[i]);
        int r = read_file(path, &data);
        unsigned char h[32];
        b_str(&save_chunk, names[i], str_len(names[i]));
        if (r == 1) {
            sha256(data.p, data.n, h);
            b_u32(&save_chunk, data.n); b_raw(&save_chunk, h, 32); b_u8(&save_chunk, 1); b_raw(&save_chunk, data.p, data.n);
        } else {
            memset(h, 0, 32);
            b_u32(&save_chunk, SAVE_ABSENT); b_raw(&save_chunk, h, 32); b_u8(&save_chunk, 0);
            if (r < 0) logs("record: cannot read %s, recorded as absent\n", names[i], 0, 0);
        }
        logs("record: start save %s %u bytes\n", names[i], r == 1 ? data.n : 0, 0);
        buf_free(&data);
    }
}

static void put_stream(buf_t *b, const value_stream *s, unsigned k) {
    unsigned at = b_chunk(b, T_STRM);
    const char *name = stream_natives[k].name;
    b_str(b, name, str_len(name));
    b_u32(b, s->n);
    unsigned runs_at = b->n; b_u32(b, 0);
    unsigned runs = 0;
    for (unsigned i = 0; i < s->n;) {
        unsigned type = s->types[i], bits = s->bits[i], j = i + 1;
        while (j < s->n && s->types[j] == type) {
            if (type == 's') {
                const unsigned char *x = s->pool.p + bits, *y = s->pool.p + s->bits[j];
                unsigned nx = x[0] | x[1] << 8, ny = y[0] | y[1] << 8;
                if (nx != ny || memcmp(x + 2, y + 2, nx)) break;
            } else if (s->bits[j] != bits) break;
            ++j;
        }
        b_var(b, j - i); b_u8(b, type);
        if (type == 'i') b_var(b, bits << 1 ^ (0u - (bits >> 31)));
        else if (type == 'f') b_u32(b, bits);
        else if (type == 'b') b_u8(b, bits);
        else if (type == 's') { const unsigned char *x = s->pool.p + bits; b_raw(b, x, 2 + (unsigned)(x[0] | x[1] << 8)); }
        ++runs; i = j;
    }
    memcpy(b->p + runs_at, &runs, 4);
    b_chunk_end(b, at);
}

static int write_replay(int partial, int take_lock) {
    if (!record_path[0]) return 0;
    if (take_lock) EnterCriticalSection(&cap_lock);
    if (raw_record_failed) {
        if (take_lock) LeaveCriticalSection(&cap_lock);
        logm("record: exact key samples exceeded storage\n", 0, 0, 0, 0);
        return 0;
    }
    buf_t b = { 0 };
    b_raw(&b, REPLAY_MAGIC, 8); b_u32(&b, vspace_hooked ? REPLAY_FORMAT : 1u);

    unsigned at = b_chunk(&b, T_INFO);
    unsigned flags = (no_steam ? 0 : RF_STEAM) | (synthetic ? RF_SCRIPTED : 0) | (partial ? RF_PARTIAL : 0)
                   | (liquid_frame_sync ? RF_LIQUID_SYNC : 0);
    b_u32(&b, RECORDER_VERSION); b_u32(&b, pins); b_u32(&b, frame); b_u32(&b, flags);
    b_u16(&b, start_time.wYear); b_u16(&b, start_time.wMonth); b_u16(&b, start_time.wDay);
    b_u16(&b, start_time.wHour); b_u16(&b, start_time.wMinute); b_u16(&b, start_time.wSecond);
    b_chunk_end(&b, at);

    at = b_chunk(&b, T_GAME); b_raw(&b, game_chunk.p, game_chunk.n); b_chunk_end(&b, at);
    at = b_chunk(&b, T_SAVE); b_raw(&b, save_chunk.p, save_chunk.n); b_chunk_end(&b, at);

    /* Finished runs plus the ones still open, in start order. */
    unsigned nk = ncap_keys;
    for (unsigned c = 0; c <= VK_UNFOCUS; ++c) nk += run_open[c];
    key_event *ks = VirtualAlloc(NULL, nk * sizeof(key_event) + 16, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (ks) {
        unsigned n = 0;
        for (unsigned i = 0; i < ncap_keys; ++i) ks[n++] = cap_keys[i];
        for (unsigned c = 0; c <= VK_UNFOCUS; ++c)
            if (run_open[c]) { ks[n].frame = run_start[c]; ks[n].vk = c; ks[n].hold = run_last[c] - run_start[c] + 1; ++n; }
        sort_items(ks, n, sizeof(key_event), cmp_key);
        at = b_chunk(&b, T_KEYS); b_u32(&b, n);
        unsigned prev = 0;
        for (unsigned i = 0; i < n; ++i) { b_var(&b, ks[i].frame - prev); b_var(&b, ks[i].vk); b_var(&b, ks[i].hold); prev = ks[i].frame; }
        b_chunk_end(&b, at);
        VirtualFree(ks, 0, MEM_RELEASE);
    }

    if (!synthetic || raw_enabled) {
        at = b_chunk(&b, T_KRAW); b_u32(&b, nraw_recorded);
        unsigned prev = 0;
        for (unsigned i = 0; i < nraw_recorded; ++i) {
            const raw_change *event = &raw_recorded[i];
            unsigned value = ((event->value << 1) & 0xffff) | (event->value >> 15);
            b_var(&b, event->frame - prev); prev = event->frame;
            b_var(&b, event->channel);
            if (event->ordinal <= 16 && value <= 3) b_u8(&b, ((event->ordinal - 1) << 2) | value);
            else { b_u8(&b, 0x80); b_var(&b, event->ordinal); b_var(&b, value); }
        }
        b_chunk_end(&b, at);
    }
    at = b_chunk(&b, T_PADS); b_u32(&b, ncap_pads);
    unsigned prev = 0;
    for (unsigned i = 0; i < ncap_pads; ++i) {
        const pad_event *p = &cap_pads[i];
        b_var(&b, p->frame - prev); prev = p->frame;
        b_u8(&b, p->slot | (p->connected ? 0x80 : 0));
        if (p->connected) b_raw(&b, p->state, 16);
    }
    b_chunk_end(&b, at);

    if (di_recording) dinp_put(&b);
    for (unsigned k = 0; k < NSTREAMS; ++k) if (captured[k].n) put_stream(&b, &captured[k], k);

    at = b_chunk(&b, T_SYNC); b_u32(&b, SYNC_INTERVAL); b_u32(&b, nsync_rec); b_raw(&b, sync_rec, nsync_rec * 4); b_chunk_end(&b, at);
    if (vspace_hooked && !vbnd_put(&b, (const unsigned *)vbnd_rec.p, vbnd_count)) logm("record: no memory for the VBND chunk\n", 0, 0, 0, 0);

    unsigned crc = crc32(b.p, b.n);
    at = b_chunk(&b, T_END); b_u32(&b, crc); b_chunk_end(&b, at);
    if (take_lock) LeaveCriticalSection(&cap_lock);

    WCHAR part[620]; WCHAR ext[] = { '.', 'p', 'a', 'r', 't', 0 };
    wcopy(part, 620, record_path, ext);
    int ok = b.p && write_file(part, b.p, b.n) && MoveFileExW(part, record_path, MOVEFILE_REPLACE_EXISTING);
    if (!partial || !ok) logs("record: replay %s, %u bytes at frame %u\n", ok ? "written" : "NOT written", b.n, frame);
    if (ok) ++replay_writes;
    unsigned size = b.n;
    buf_free(&b);
    return ok ? (int)size : 0;
}

/* ---------------------------------------------------------------- synchronous loads */

/* composition queues resource loads on the kernel thread pool (game.exe,
 * vtable 0x46ce64, Submit at +0x10, thiscall(cb, item)) and only afterwards
 * bumps its total/active counters, so completions race the counters and the
 * script sees loads finish at timing-dependent frames. When its pool pointer
 * is null the same loaders run inline. We run exactly those two loaders inline
 * from Submit: every load is complete when the creating native returns. */
static void *real_submit;
static unsigned comp_mod = 255;
static unsigned sync_loads;
typedef void (WINAPI *load_fn)(void *item);

static int is_composition_loader(void *cb) {
    if (comp_mod == 255) return 0;
    unsigned base = mods[comp_mod].base, a = (unsigned)cb;
    if (a != base + 0xe0d0 && a != base + 0xf3f0) return 0;
    const unsigned char *c = (const unsigned char *)cb;
    unsigned target = a + 5 + *(const unsigned *)(c + 1);
    return c[0] == 0xE9 && (target == base + 0xda40 || target == base + 0xf230);
}

static unsigned pool_submits[64];
static int __attribute__((thiscall)) hk_submit(void *self, void *cb, void *item) {
    unsigned m = module_of((unsigned)cb);
    if (m < 64) ++pool_submits[m];
    if ((pins & PIN_LOADS) && is_composition_loader(cb)) { ((load_fn)cb)(item); ++sync_loads; return 0; }
    return ((int (__attribute__((thiscall)) *)(void *, void *, void *))real_submit)(self, cb, item);
}

static void hook_thread_pool(void) {
    void **slot = (void **)(game_base + 0x6ce64 + 0x10);
    if ((unsigned)*slot != game_base + 0x170e0) { logm("pool: unexpected Submit %x, loads stay async\n", (unsigned)*slot, 0, 0, 0); return; }
    DWORD old;
    VirtualProtect(slot, 4, PAGE_READWRITE, &old);
    real_submit = *slot;
    *slot = (void *)hk_submit;
    VirtualProtect(slot, 4, old, &old);
}

/* ---------------------------------------------------------------- frames, exports */

#include "liquid_diagnostic.h"
#include "liquid_frame_sync.h"
#include "vspace_diagnostic.h"

static void finish(void);
#define CHECKPOINT_FRAMES 3600u   /* rewrite the replay once a minute, so a crash keeps most of it */

static void playback_controls(void);
static int capture_near(unsigned f);
static unsigned speed, speed_want;

/* Render sync (TH175REC_RENDER_SYNC, replays and input scripts): the logic thread
 * starts frame f + 1 only after the render pass that drew frame f's commands has
 * been presented. Without it the render thread draws whatever was published last
 * and the logic thread may be frames ahead; textures it updates directly
 * (dynamictexture ripples) then show a later state than the commands (notes/28).
 *
 * game.exe's AVS::GameLoop (00417b80) runs the logic frames from a 60 fps timer on
 * the logic thread (00417e30) while holding the loop's mutex; after the frames that
 * were due it wakes the render thread (00418250), which takes the same mutex for
 * avs_pre_render, then renders and presents outside it. Blocking the logic thread
 * anywhere in that loop would block the render pass too. Instead the logic thread's
 * clock (timeGetTime, already virtual for replays) stands still from
 * avs_post_interactive until the pass of that frame reaches Present: no further
 * frame falls due, the loop keeps releasing the mutex, and the render pass runs.
 * The clock then resumes from where it stopped, so the engine never falls behind
 * and never skips a pass. TH175REC_FRAME_HASHES adds a hash of every presented
 * frame (frame_capture.h). */
static int render_sync, frame_hashes;
static volatile unsigned logic_ended;      /* frame whose avs_post_interactive has been entered */
static volatile unsigned pass_frame;       /* frame drawn by the current pass (set at avs_pre_render) */
static volatile unsigned presented_frame;  /* last frame whose pass reached Present */
static unsigned render_sync_missed, render_sync_waits;
static volatile int pass_seen;              /* a render pass has started: the renderer runs */
static DWORD frame_start_virtual;           /* the logic clock when the current frame started */

static DWORD render_sync_now(void);
static DWORD render_sync_start(void);
static void thread_log(const char *what, unsigned idx);
static void frame_tick(void) {
    if (!vm_thread) vm_thread = GetCurrentThreadId();
    playback_controls();
    if (render_sync) frame_start_virtual = render_sync_start();
    speed = speed_want > 1 && capture_near(frame + 1) ? 1 : speed_want;
    ++frame;
    if (tracing) {
        EnterCriticalSection(&lock);
        t_u8(TAG_FRAME); t_u32(frame);
        if (frame % 600 == 0) { t_flush(); FlushFileBuffers(trace_h); }
        LeaveCriticalSection(&lock);
    }
    if (frame % SYNC_INTERVAL == 0) sync_close();
    if (synthetic) update_held();
    if (capturing && frame % CHECKPOINT_FRAMES == 0) write_replay(1, 1);
    if (stop_frame && frame >= stop_frame) {
        logm("stop at frame %u\n", frame, 0, 0, 0);
        finish();
        if (child_process) TerminateProcess(child_process, 0);
        TerminateProcess(GetCurrentProcess(), 0);
    }
    if (liquid_from) liquid_snapshot(frame);
}

typedef struct { void *orig; unsigned idx; unsigned is_frame; const char *name; unsigned kind; } export_hook;
enum { EXPORT_LOGIC_END = 1, EXPORT_RENDER_BEGIN = 2 };
static export_hook exports[256];
static unsigned nexports;

/* TH175REC_THREAD_LOG=FROM,TO: the thread entering each avs_* export and the swap
 * chain's Present in frames FROM..TO, in order (recorder.log "tl" lines). */
static unsigned thread_log_from, thread_log_to;
static volatile LONG thread_log_seq;
/* Under the render sync the same events always go to a ring in memory, written to
 * recorder.log ("tr" lines) when a pass's frame skips one (thread_log_dump): the
 * rare passes labelled one frame late (fh-kanako-easy 38,896) are then on record. */
#define TL_RING 2048u
static struct { unsigned seq, frame, tid, idx, ms, logic, pass; const char *what; } tl_ring[TL_RING];
static void thread_log(const char *what, unsigned idx) {
    unsigned seq = (unsigned)__atomic_add_fetch(&thread_log_seq, 1, __ATOMIC_SEQ_CST);
    unsigned ms = GetTickCount();   /* the DLL's own import: not the wrapped one */
    if (render_sync) {
        unsigned i = seq % TL_RING;
        tl_ring[i].seq = seq; tl_ring[i].frame = frame; tl_ring[i].tid = (unsigned)GetCurrentThreadId();
        tl_ring[i].idx = idx; tl_ring[i].ms = ms; tl_ring[i].logic = logic_ended; tl_ring[i].pass = pass_frame; tl_ring[i].what = what;
    }
    if (!thread_log_from || frame < thread_log_from || frame > thread_log_to) return;
    char line[200]; DWORD w;
    unsigned n = fmt(line, sizeof line, "tl %u f%u t%u %s %u @%u\n", seq, frame, (unsigned)GetCurrentThreadId(), what, idx, ms);
    if (log_h != INVALID_HANDLE_VALUE) WriteFile(log_h, line, n, &w, NULL);
}
static unsigned thread_log_dumps;
static void thread_log_dump(const char *why, unsigned a, unsigned b) {
    if (log_h == INVALID_HANDLE_VALUE || thread_log_dumps++ >= 4) return;
    char line[240]; DWORD w;
    unsigned n = fmt(line, sizeof line, "render sync: %s: pass labelled %u after %u (tr: seq frame thread event idx @ms logic_ended pass_frame)\n", why, a, b);
    WriteFile(log_h, line, n, &w, NULL);
    unsigned last = (unsigned)thread_log_seq;
    for (unsigned k = last > TL_RING - 1 ? last - (TL_RING - 1) : 1; k <= last; ++k) {
        unsigned i = k % TL_RING;
        if (tl_ring[i].seq != k || !tl_ring[i].what) continue;
        n = fmt(line, sizeof line, "tr %u f%u t%u %s %u @%u l%u p%u\n", tl_ring[i].seq, tl_ring[i].frame, tl_ring[i].tid,
                tl_ring[i].what, tl_ring[i].idx, tl_ring[i].ms, tl_ring[i].logic, tl_ring[i].pass);
        WriteFile(log_h, line, n, &w, NULL);
    }
}

__attribute__((used)) void __cdecl export_pre(export_hook *e) {
    if (e->is_frame) frame_tick();
    if (e->kind == EXPORT_LOGIC_END) logic_ended = frame;
    else if (e->kind == EXPORT_RENDER_BEGIN) { pass_frame = logic_ended; if (logic_ended) pass_seen = 1; }
    thread_log(e->name, e->idx);
    if (e->idx == vspace_interactive_idx) vspace_pending();
    if (!tracing) return;
    EnterCriticalSection(&lock);
    t_u8(TAG_EXPORT); t_u16(e->idx);
    LeaveCriticalSection(&lock);
}

static void *sq_init_orig;
static long WINAPI sq_init_wrap(void *kernel) {
    long r = ((long (WINAPI *)(void *))sq_init_orig)(kernel);
    logm("lang_squirrel init returned %x\n", (unsigned)r, 0, 0, 0);
    install_sqapi_hooks();
    return r;
}

/* steam_api.avs only drives Steam Input and registers no script natives.
 * Replacing its entry points keeps runs independent of the Steam client. */
static long WINAPI steam_stub_init(void *kernel) { return 0; }
static long WINAPI steam_stub0(void) { return 0; }

static void hook_exports(int m) {
    unsigned base = mods[m].base;
    unsigned pe = *(unsigned *)(base + 0x3c);
    unsigned erva = *(unsigned *)(base + pe + 24 + 96);
    if (!erva) return;
    unsigned n = *(unsigned *)(base + erva + 24);
    unsigned *funcs = (unsigned *)(base + *(unsigned *)(base + erva + 28));
    unsigned *names = (unsigned *)(base + *(unsigned *)(base + erva + 32));
    unsigned short *ords = (unsigned short *)(base + *(unsigned *)(base + erva + 36));
    int is_sq = str_eq(mods[m].name, "lang_squirrel3.1.avs");
    for (unsigned i = 0; i < n && nexports < 256; ++i) {
        const char *name = (const char *)(base + names[i]);
        if (memcmp(name, "avs_", 4)) continue;
        unsigned *slot = &funcs[ords[i]];
        void *orig = (void *)(base + *slot);
        if ((liquid_from || liquid_frame_sync) && str_eq(mods[m].name, "liquid.avs") && str_eq(name, "avs_interactive")) {
            if (*slot == 0x1700 && mods[m].size == 0x102000 && *(unsigned *)(base + 0x18218) == base + 0x1c30)
                liquid_base = base;
            else logm("liquid diagnostics: unsupported module layout\n", 0, 0, 0, 0);
            if (liquid_frame_sync && (!liquid_base || !liquid_install_frame_sync())) {
                logm("liquid frame sync: unsupported event or module layout\n", 0, 0, 0, 0);
                ExitProcess(20);
            }
        }
        void *target;
        if (no_steam && str_eq(mods[m].name, "steam_api.avs")) {
            target = str_eq(name, "avs_initialize_instance") ? (void *)steam_stub_init : (void *)steam_stub0;
            logs("steam_api.avs %s stubbed\n", name, 0, 0);
        } else if (is_sq && str_eq(name, "avs_initialize_instance")) {
            sq_init_orig = orig; target = (void *)sq_init_wrap;
        } else {
            export_hook *e = &exports[nexports];
            e->orig = orig; e->idx = nexports; e->name = name;
            e->kind = str_eq(name, "avs_post_interactive") ? EXPORT_LOGIC_END : str_eq(name, "avs_pre_render") ? EXPORT_RENDER_BEGIN : 0;
            e->is_frame = is_sq && str_eq(name, "avs_pre_interactive");
            if (str_eq(mods[m].name, "vspace.avs") && str_eq(name, "avs_interactive")) {
                if (*slot == 0x1660 && vspace_install(base)) { if (vspace_log) vspace_interactive_idx = nexports; }
                else logm("vspace: unsupported module layout (no entity bounds in replays, no diagnostics)\n", 0, 0, 0, 0);
            }
            unsigned char *t = arena_take(20);
            if (!t) return;
            /* pushad; push e; call export_pre; add esp,4; popad; jmp [e->orig] */
            t[0] = 0x60; t[1] = 0x68; put32(t + 2, (unsigned)e);
            t[6] = 0xE8; put32(t + 7, (unsigned)export_pre - (unsigned)(t + 11));
            t[11] = 0x83; t[12] = 0xC4; t[13] = 0x04; t[14] = 0x61;
            t[15] = 0xFF; t[16] = 0x25; put32(t + 17, (unsigned)&e->orig);
            target = t;
            EnterCriticalSection(&lock);
            t_u8(TAG_EXPORT_DEF); t_u16(nexports); t_u8((unsigned)m); t_str(name, 40);
            LeaveCriticalSection(&lock);
            ++nexports;
        }
        DWORD old;
        VirtualProtect(slot, 4, PAGE_READWRITE, &old);
        *slot = (unsigned)target - base;
        VirtualProtect(slot, 4, old, &old);
    }
}

/* ---------------------------------------------------------------- import wrappers */

enum {
    F_QPC, F_QPF, F_GTC, F_GTC64, F_SYSFT, F_SYSFTP, F_LOCALTIME, F_SYSTIME, F_TGT,
    F_GAKS, F_GKS, F_GFW, F_GCP, F_GCI, F_XIGS, F_CREATETHREAD, F_HEAPFREE, F_EXIT, F_TERMINATE, F_MODGPA,
    F_DI8CREATE, F_CREATEFILEW, F_CREATEFILEA, F_DELETEFILEW, F_DELETEFILEA, F_MOVEFILEEXW, F_MOVEFILEA,
    F_GFAW, F_GFAA, F_GFAEXW, F_D3D11CDS, F_COUNT
};
static void *real[F_COUNT];

static unsigned caller_mod(void *ra) { return module_of((unsigned)ra); }

static void t_time(unsigned f, void *ra, unsigned long long v) {
    if (!tracing) return;
    EnterCriticalSection(&lock);
    unsigned th = thread_index();
    t_u8(TAG_TIME); t_u8(f); t_u8(th); t_u8(caller_mod(ra)); t_u64(v);
    LeaveCriticalSection(&lock);
}
static void t_input(unsigned f, void *ra, unsigned arg, unsigned res) {
    if (!tracing) return;
    EnterCriticalSection(&lock);
    unsigned th = thread_index();
    t_u8(TAG_INPUT); t_u8(f); t_u8(th); t_u8(caller_mod(ra)); t_u32(arg); t_u32(res);
    LeaveCriticalSection(&lock);
}

static unsigned random_mod = 255;
static BOOL WINAPI hk_QPC(LARGE_INTEGER *p) {
    BOOL r = ((BOOL (WINAPI *)(LARGE_INTEGER *))real[F_QPC])(p);
    /* random.avs reads QPC only to seed generators created without a seed. */
    if ((pins & PIN_RANDOM) && random_mod != 255 && caller_mod(__builtin_return_address(0)) == random_mod)
        p->QuadPart = 0x12345678ll + (long long)frame * 1000;
    t_time(F_QPC, __builtin_return_address(0), (unsigned long long)p->QuadPart);
    return r;
}
static BOOL WINAPI hk_QPF(LARGE_INTEGER *p) {
    BOOL r = ((BOOL (WINAPI *)(LARGE_INTEGER *))real[F_QPF])(p);
    t_time(F_QPF, __builtin_return_address(0), (unsigned long long)p->QuadPart);
    return r;
}
static DWORD WINAPI hk_GTC(void) {
    DWORD r = ((DWORD (WINAPI *)(void))real[F_GTC])();
    t_time(F_GTC, __builtin_return_address(0), r);
    return r;
}
static ULONGLONG WINAPI hk_GTC64(void) {
    ULONGLONG r = ((ULONGLONG (WINAPI *)(void))real[F_GTC64])();
    t_time(F_GTC64, __builtin_return_address(0), r);
    return r;
}
static void WINAPI hk_SYSFT(FILETIME *p) {
    ((void (WINAPI *)(FILETIME *))real[F_SYSFT])(p);
    t_time(F_SYSFT, __builtin_return_address(0), ((unsigned long long)p->dwHighDateTime << 32) | p->dwLowDateTime);
}
static void WINAPI hk_SYSFTP(FILETIME *p) {
    ((void (WINAPI *)(FILETIME *))real[F_SYSFTP])(p);
    t_time(F_SYSFTP, __builtin_return_address(0), ((unsigned long long)p->dwHighDateTime << 32) | p->dwLowDateTime);
}
static unsigned long long pack_st(const SYSTEMTIME *s) {
    return ((unsigned long long)s->wYear << 48) | ((unsigned long long)s->wMonth << 44) | ((unsigned long long)s->wDay << 38) |
           ((unsigned long long)s->wHour << 32) | ((unsigned long long)s->wMinute << 24) | ((unsigned long long)s->wSecond << 16) | s->wMilliseconds;
}
static void WINAPI hk_LOCALTIME(SYSTEMTIME *p) { ((void (WINAPI *)(SYSTEMTIME *))real[F_LOCALTIME])(p); t_time(F_LOCALTIME, __builtin_return_address(0), pack_st(p)); }
static void WINAPI hk_SYSTIME(SYSTEMTIME *p) { ((void (WINAPI *)(SYSTEMTIME *))real[F_SYSTIME])(p); t_time(F_SYSTIME, __builtin_return_address(0), pack_st(p)); }
/* Speed of scripted runs (replays and --input): game.exe paces its logic
 * thread with timeGetTime (about 67 calls a frame, notes/21), so that thread
 * alone reads a virtual clock running `speed` times as fast; script time is
 * pinned separately (PIN_CLOCK), so the game plays out the same. Another
 * game.exe thread watches the logic thread and terminates the process when
 * the time it reads jumps, so it keeps the real clock. Changing the speed or
 * resuming from a pause rebases the virtual clock, which never jumps. */
static unsigned speed = 1, speed_base = 1, speed_set = 1, speed_want = 1;
static DWORD tgt_real_base, tgt_virtual_base;
static int tgt_based;
static DWORD virtual_time(DWORD now) {
    if (!tgt_based) { tgt_real_base = tgt_virtual_base = now; speed_set = speed; tgt_based = 1; }
    if (speed != speed_set) {
        tgt_virtual_base += (now - tgt_real_base) * speed_set;
        tgt_real_base = now; speed_set = speed;
    }
    return tgt_virtual_base + (now - tgt_real_base) * speed_set;
}
/* The logic thread's clock under the render sync. It advances only by the real time
 * between two reads (times --speed) from the last value it gave, so a hold (it does
 * not advance) never makes it jump afterwards. Between frames it moves at most 12 ms
 * per read: the frame timer polls it, and a step shorter than a frame (16.7 ms) can
 * pass a due time but never two, even when a wake-up comes late (at --speed 8 two real
 * milliseconds are a whole frame) or the timer waits several frames (after its
 * catch-up limit, 00419910). So a frame starts less than 12 ms after it fell due; its
 * start is read without moving the clock, and while its logic runs the clock stays
 * within 4 ms of that, short of the next frame's due time, until the hold after
 * avs_post_interactive. With 17 ms here the next frame could fall due while a slow
 * frame's logic ran (a loaded machine, draw captures): the timer then ran it during
 * the pass of the held one, the engine wakes the renderer only when it is idle, so
 * that frame got no pass and the hold waited out its timeout (notes/30).
 * Between frames only the timer's own read (AVS::Time 00417ad0 called from 00419910)
 * moves the clock: the timer reads the clock once and runs every frame due by then,
 * and the poll loop around it (00417e30) reads the clock again before its Sleep(1).
 * When that read also moved the clock, two steps (24 ms) lay between two reads of
 * the timer, it found two frames due and ran them back to back; the pass of the
 * first then carried the second's number (about 3 in a million frames, notes/30).
 * The real time between other reads is kept for the timer's next read.
 * Even so a frame was once run back to back with the one before (fh3 toutetu-furthest
 * 47,606, which the step bounds above should rule out), so after the startup frames
 * the timer's read is also bounded by the timer's own schedule: the timer object
 * (esi in 00419910) has the base time (+0x08), the scheduled time (+0x10), a
 * nanosecond remainder (+0x18) and the interval (+0x50, 16 ms + 666,666,667 ns at
 * +0x58); the next frame falls due when now + remainder / 10^9 - base - scheduled
 * reaches the interval. The read gives at most 4 ms past that, so the timer finds one
 * frame due, and with the frame's own 4 ms the hold stays 8 ms past it, short of the
 * next (16 or 17 ms on). */
#define RENDER_SYNC_TICK_CAP_MS 4u
#define RENDER_SYNC_STEP_MS 12u
#define RENDER_SYNC_TIMEOUT_MS 5000u
#define RENDER_SYNC_STARTUP_MS 100u
#define RENDER_SYNC_PASS_TIMEOUT_MS 30000u
static DWORD lc_value, lc_real;   /* last value given, and the real time of that read */
static int lc_started;
static unsigned render_sync_startup;   /* frames held before the first pass, not presented */
static unsigned held_frame;       /* frame the logic clock stands still after (0: running) */
static unsigned released_frame;   /* last frame held (not held again after a timeout) */
static DWORD held_since;
static int lc_timer_read;         /* this read is the frame timer's (hk_TGT) */
static unsigned char *timer_obj;  /* game.exe's frame timer, from its first read */
#define RENDER_SYNC_STARTUP_FRAMES 20u   /* the loading frames keep the timer's own catch-up */
#define RENDER_SYNC_DUE_LATE_MS 4u
/* The clock value at which the timer's next frame falls due (00419910). */
static int timer_due(DWORD *due) {
    if (!timer_obj) return 0;
    unsigned long long base = *(unsigned long long *)(timer_obj + 0x08), sched = *(unsigned long long *)(timer_obj + 0x10);
    unsigned long long ns = *(unsigned long long *)(timer_obj + 0x18), interval = *(unsigned long long *)(timer_obj + 0x50);
    if (ns >> 32) return 0;
    *due = (DWORD)(base + sched + interval - (unsigned)ns / 1000000000u);
    return 1;
}
static DWORD logic_clock(DWORD now, int advance) {
    if (!lc_started) { lc_value = virtual_time(now); lc_real = now; lc_started = 1; return lc_value; }
    if (advance && frame && logic_ended == frame && !lc_timer_read) return lc_value;
    DWORD elapsed = now - lc_real;
    lc_real = now;
    if (advance && (int)elapsed > 0) {
        DWORD step = elapsed * (speed ? speed : 1), v, due;
        if (frame && logic_ended == frame) {
            v = lc_value + (step > RENDER_SYNC_STEP_MS ? RENDER_SYNC_STEP_MS : step);
            if (frame > RENDER_SYNC_STARTUP_FRAMES && timer_due(&due) && (int)(v - due) > (int)RENDER_SYNC_DUE_LATE_MS)
                v = due + RENDER_SYNC_DUE_LATE_MS;
        } else {
            v = lc_value + step;
            if (frame_start_virtual && (int)(v - frame_start_virtual) > (int)RENDER_SYNC_TICK_CAP_MS)
                v = frame_start_virtual + RENDER_SYNC_TICK_CAP_MS;
        }
        if ((int)(v - lc_value) > 0) lc_value = v;
    }
    return lc_value;
}
/* Stands still after a frame's logic until its pass is presented. */
static DWORD render_sync_clock(DWORD now) {
    /* Frames that were already due ran past a hold (the startup's loading frames,
     * which the frame timer runs back to back): hold the latest one instead. */
    if (held_frame && logic_ended == frame && frame > held_frame) {
        thread_log("overtaken", held_frame);
        if (frame > RENDER_SYNC_STARTUP_FRAMES) thread_log_dump("frame overtaken", frame, held_frame);
        held_frame = 0;
    }
    if (held_frame) {
        /* Before the renderer has started a pass (loading) nothing will be presented;
         * the short hold only keeps the clock from running ahead of the frames. */
        /* Once the pass of the held frame has begun it is waited for (up to 30 s): draw
         * captures read back during it, and a covered window can block Present for many
         * seconds (DXGI_STATUS_OCCLUDED). Releasing then would let the next frame run
         * during that pass, and the next frame would get no pass of its own. */
        DWORD limit = !pass_seen ? RENDER_SYNC_STARTUP_MS : pass_frame >= held_frame ? RENDER_SYNC_PASS_TIMEOUT_MS : RENDER_SYNC_TIMEOUT_MS;
        int timed_out = now - held_since > limit;
        if (presented_frame < held_frame && !timed_out) return logic_clock(now, 0);
        if (presented_frame < held_frame && !pass_seen) ++render_sync_startup;
        else if (presented_frame < held_frame && render_sync_missed++ < 20)
            logm("render sync: frame %u not presented within %u ms (last presented %u)\n", held_frame, limit, presented_frame, 0);
        thread_log("release", presented_frame);
        logic_clock(now, 0);   /* the held time does not count */
        released_frame = held_frame; held_frame = 0;
    }
    if (frame && logic_ended == frame && presented_frame < frame && released_frame != frame) {
        held_frame = frame; held_since = now;
        ++render_sync_waits;
        DWORD v = logic_clock(now, 0);
        thread_log("hold", v);
        return v;
    }
    return logic_clock(now, 1);
}

static DWORD render_sync_now(void) {
    return real[F_TGT] ? logic_clock(((DWORD (WINAPI *)(void))real[F_TGT])(), !held_frame) : 0;
}
/* A frame's start: read without moving the clock (see logic_clock). */
static DWORD render_sync_start(void) {
    return real[F_TGT] ? logic_clock(((DWORD (WINAPI *)(void))real[F_TGT])(), 0) : 0;
}

/* The frame timer 00419910 reads the clock through AVS::Time 00417ad0 (push ebp; mov
 * ebp,esp; call [timeGetTime]; xor edx,edx; pop ebp; ret): when this call returns into
 * 00417ad0, its frame holds the address it returns to. */
static int timer_read(void *ra, void **frame_ptr, unsigned esi) {
    if ((unsigned)ra != game_base + 0x17ad9) return 0;
    void **time_frame = (void **)frame_ptr[0];   /* 00417ad0's ebp, saved by our prologue */
    unsigned caller = (unsigned)time_frame[1] - game_base;
    if (caller < 0x19910 || caller >= 0x19c10) return 0;
    /* The schedule read at 00419994 (esi = the timer, its +0x24 the AVS::Time object). */
    if (!timer_obj && caller == 0x19997) {
        unsigned **time_obj = *(unsigned ***)(esi + 0x24);
        if (time_obj && (*time_obj)[3] == game_base + 0x17ad0) {
            timer_obj = (unsigned char *)esi;
            logm("render sync: frame timer at %x, interval %u ms %u ns\n", esi, *(unsigned *)(esi + 0x50), *(unsigned *)(esi + 0x58), 0);
        }
    }
    return 1;
}

static DWORD WINAPI hk_TGT(void) {
    unsigned esi;   /* the caller's esi, untouched by our prologue and 00417ad0 */
    __asm__ volatile("movl %%esi, %0" : "=m"(esi) : : "memory");
    DWORD now = ((DWORD (WINAPI *)(void))real[F_TGT])(), r = now;
    if (synthetic && vm_thread && GetCurrentThreadId() == vm_thread) {
        if (render_sync) {
            lc_timer_read = timer_read(__builtin_return_address(0), (void **)__builtin_frame_address(0), esi);
            r = render_sync_clock(now);
            if (lc_timer_read) {   /* the timer's view, for thread_log_dump */
                static DWORD last_timer_value; DWORD due;
                if (r != last_timer_value) { last_timer_value = r; thread_log("timer", r); if (timer_due(&due)) thread_log("due", due); }
            }
            lc_timer_read = 0;
        } else r = virtual_time(now);
    }
    t_time(F_TGT, __builtin_return_address(0), r);
    return r;
}

/* Player controls while a replay plays (its own keys come from the replay, so
 * the real keyboard is free), read only with the game window in front: P
 * pauses and resumes, Tab held plays at 4 times the --speed (at most 16). A
 * pause holds the logic thread at the start of a frame; the window and the
 * last picture stay up. */
static int paused, p_was_down;
static unsigned test_pause_at, test_pause_ms;   /* TH175REC_TEST_PAUSE=frame,ms: a pause without a keyboard (tests) */
static void playback_controls(void) {
    if (!playback || !main_hwnd || !real[F_GAKS] || !real[F_GFW] || !real[F_TGT]) return;
    short (WINAPI *key)(int) = (short (WINAPI *)(int))real[F_GAKS];
    HWND (WINAPI *front)(void) = (HWND (WINAPI *)(void))real[F_GFW];
    DWORD (WINAPI *clock)(void) = (DWORD (WINAPI *)(void))real[F_TGT];
    DWORD held_at = 0, test_until = 0;
    if (test_pause_at && frame == test_pause_at) test_until = clock() + test_pause_ms;
    for (;;) {
        int focus = front() == main_hwnd, p = focus && key('P') < 0;
        if (test_until) p = (paused ? clock() >= test_until : 1) && !p_was_down;
        if (p && !p_was_down) {
            paused = !paused;
            if (paused) held_at = virtual_time(clock());
            else { tgt_real_base = clock(); tgt_virtual_base = held_at; speed_set = speed; }
            logm(paused ? "playback paused at frame %u\n" : "playback resumed at frame %u\n", frame, 0, 0, 0);
        }
        p_was_down = test_until ? 0 : p;
        if (!paused) break;
        Sleep(15);
    }
    unsigned fast = speed_base * 4 > 16 ? 16 : speed_base * 4;
    speed_want = front() == main_hwnd && key(0x09) < 0 ? fast : speed_base;
}

static short WINAPI hk_GAKS(int vk) {
    void *ra = __builtin_return_address(0);
    short r = synthetic ? (short)(held[vk & 0xFF] ? 0x8000 : 0) : ((short (WINAPI *)(int))real[F_GAKS])(vk);
    if (input_mod != 255 && caller_mod(ra) == input_mod) r = (short)raw_input(vk & 0xff, (unsigned short)r);
    t_input(F_GAKS, ra, (unsigned)vk, (unsigned short)r);
    cap_key((unsigned)vk, r);
    return r;
}
static short WINAPI hk_GKS(int vk) {
    void *ra = __builtin_return_address(0);
    short r = synthetic ? (short)(held[vk & 0xFF] ? 0x8000 : 0) : ((short (WINAPI *)(int))real[F_GKS])(vk);
    if (input_mod != 255 && caller_mod(ra) == input_mod) r = (short)raw_input(KEYSTATE_CHANNEL + (vk & 0xff), (unsigned short)r);
    t_input(F_GKS, ra, (unsigned)vk, (unsigned short)r);
    cap_key((unsigned)vk, r);
    return r;
}
static HWND WINAPI hk_GFW(void) {
    void *ra = __builtin_return_address(0);
    HWND r = ((HWND (WINAPI *)(void))real[F_GFW])();
    if (synthetic && main_hwnd) r = unfocused ? NULL : main_hwnd;
    int input = input_mod != 255 && caller_mod(ra) == input_mod;
    if (input) {
        unsigned focused = raw_input(FOCUS_CHANNEL, r == main_hwnd);
        if (synthetic && raw_enabled) r = focused ? main_hwnd : NULL;
    }
    t_input(F_GFW, ra, 0, r == main_hwnd);
    if (capturing && r != main_hwnd && input) {
        cap_unfocus_frame = frame + 1;
        cap_mark(VK_UNFOCUS, frame);
    }
    return r;
}
static int pin_cursor(void) { return synthetic || (pins & PIN_CURSOR); }
static BOOL WINAPI hk_GCP(POINT *p) {
    BOOL r = ((BOOL (WINAPI *)(POINT *))real[F_GCP])(p);
    if (pin_cursor()) { p->x = 0; p->y = 0; r = 1; }
    t_input(F_GCP, __builtin_return_address(0), (unsigned)p->x, (unsigned)p->y);
    return r;
}
static BOOL WINAPI hk_GCI(CURSORINFO *p) {
    BOOL r = ((BOOL (WINAPI *)(CURSORINFO *))real[F_GCI])(p);
    if (pin_cursor()) { p->flags = 0; p->hCursor = NULL; p->ptScreenPos.x = 0; p->ptScreenPos.y = 0; r = 1; }
    t_input(F_GCI, __builtin_return_address(0), p->flags, (unsigned)p->ptScreenPos.x);
    return r;
}
static DWORD WINAPI hk_XIGS(DWORD idx, void *state) {
    DWORD r;
    if (!synthetic) r = ((DWORD (WINAPI *)(DWORD, void *))real[F_XIGS])(idx, state);
    else if (idx < 4 && pad_on[idx]) { memcpy(state, pad_state[idx], 16); r = 0; }
    else r = 1167u;   /* ERROR_DEVICE_NOT_CONNECTED */
    t_input(F_XIGS, __builtin_return_address(0), idx, r);
    if (r == 0 && tracing) {
        EnterCriticalSection(&lock);
        t_u8(TAG_BLOB); t_u8(F_XIGS); t_u16(16); t_raw(state, 16);
        LeaveCriticalSection(&lock);
    }
    cap_pad(idx, r, state);
    return r;
}
static HANDLE WINAPI hk_CreateThread(void *sa, SIZE_T st, LPTHREAD_START_ROUTINE fn, void *arg, DWORD fl, DWORD *tid) {
    DWORD id = 0;
    HANDLE h = ((HANDLE (WINAPI *)(void *, SIZE_T, LPTHREAD_START_ROUTINE, void *, DWORD, DWORD *))real[F_CREATETHREAD])(sa, st, fn, arg, fl, &id);
    if (tid) *tid = id;
    unsigned m = module_of((unsigned)fn);
    EnterCriticalSection(&lock);
    t_u8(TAG_THREAD); t_u32(id); t_u8(m); t_u32(m == 255 ? (unsigned)fn : (unsigned)fn - mods[m].base); t_u8(caller_mod(__builtin_return_address(0)));
    LeaveCriticalSection(&lock);
    logm("thread %u start mod %u fn %x\n", id, m, (unsigned)fn, 0);
    return h;
}

static BOOL WINAPI hk_HeapFree(HANDLE heap, DWORD flags, void *p) {
    if (p && obj_keys) { EnterCriticalSection(&lock); obj_forget((unsigned)p); LeaveCriticalSection(&lock); }
    return ((BOOL (WINAPI *)(HANDLE, DWORD, void *))real[F_HEAPFREE])(heap, flags, p);
}

/* Closing the window ends the game without DLL_PROCESS_DETACH reaching us,
 * so flush on every exit path the game and its plugins import. */
static void WINAPI hk_ExitProcess(UINT code) {
    logm("ExitProcess %u at frame %u\n", code, frame, 0, 0);
    finish();
    ((void (WINAPI *)(UINT))real[F_EXIT])(code);
}
static BOOL WINAPI hk_TerminateProcess(HANDLE h, UINT code) {
    if (h == (HANDLE)(LONG)-1) { logm("TerminateProcess(self) %u at frame %u\n", code, frame, 0, 0); finish(); }
    return ((BOOL (WINAPI *)(HANDLE, UINT))real[F_TERMINATE])(h, code);
}

/* Work submitted to the Windows thread pool (STL std::async / parallel
 * algorithms), counted per calling module. */
static void *real_submit_tpw;
static unsigned tpw_submits[64];
static void WINAPI hk_SubmitThreadpoolWork(void *work) {
    unsigned m = caller_mod(__builtin_return_address(0));
    if (m < 64) ++tpw_submits[m];
    ((void (WINAPI *)(void *))real_submit_tpw)(work);
}

/* Plugins' own GetProcAddress (CRT/STL lazy binding). */
static FARPROC WINAPI hk_ModGPA(HMODULE h, LPCSTR name) {
    FARPROC r = ((FARPROC (WINAPI *)(HMODULE, LPCSTR))real[F_MODGPA])(h, name);
    if (r && ((unsigned)name >> 16) != 0 && str_eq(name, "SubmitThreadpoolWork")) {
        if (!real_submit_tpw) real_submit_tpw = (void *)r;
        return (FARPROC)hk_SubmitThreadpoolWork;
    }
    return r;
}

/* ---------------------------------------------------------------- DirectInput */

/* input.avs enumerates DirectInput game controllers (class 4) besides
 * XInput. Their state is read through COM and is not recorded, so with
 * PIN_NODINPUT the enumeration reports none: only keyboard and XInput play. */
typedef long (WINAPI *enum_fn)(void *self, DWORD type, void *cb, void *ref, DWORD flags);
typedef int (WINAPI *enum_cb)(const void *inst, void *ref);
static enum_fn real_enum;
static enum_cb user_cb;
static unsigned dinput_hidden;
static int is_game_controller(DWORD devtype) { unsigned t = devtype & 0xFF; return (t >= 0x14 && t <= 0x18) || t == 0x1C; }
static int WINAPI filter_cb(const void *inst, void *ref) {
    DWORD devtype = 0; memcpy(&devtype, (const unsigned char *)inst + 36, 4);
    if (is_game_controller(devtype)) { ++dinput_hidden; return 1; }   /* DIENUM_CONTINUE */
    return user_cb(inst, ref);
}
static long WINAPI hk_EnumDevices(void *self, DWORD type, void *cb, void *ref, DWORD flags) {
    if (!(pins & PIN_NODINPUT)) return real_enum(self, type, cb, ref, flags);
    if (type == 4 || is_game_controller(type)) { ++dinput_hidden; return 0; }
    user_cb = (enum_cb)cb;
    return real_enum(self, type, (void *)filter_cb, ref, flags);
}
#include "dinput_diagnostic.h"
static long WINAPI hk_DI8Create(HINSTANCE inst, DWORD ver, const void *riid, void **out, void *outer) {
    long r = ((long (WINAPI *)(HINSTANCE, DWORD, const void *, void **, void *))real[F_DI8CREATE])(inst, ver, riid, out, outer);
    /* Without the nodinput pin: a replay plays its recorded controllers (none if it
     * has no DINP chunk), a recording records them, anything else sees the real ones. */
    if (r >= 0 && out && *out && !(pins & PIN_NODINPUT)) {
        if (playback) { di_playing = 1; di8_install(*out); logm("dinput: playing %u recorded controllers\n", di_ndev, 0, 0, 0); }
        else if (capturing) { di_recording = 1; di8_install(*out); logm("dinput: recording controllers\n", 0, 0, 0, 0); }
        else if (dinput_log) {
            logm("dinput: DirectInput8Create version %x -> %x\n", ver, (unsigned)r, 0, 0);
            dinput_guid_log("dinput:   interface", riid);
            dinput_log_install(*out);
        }
    }
    if (r >= 0 && out && *out && (pins & PIN_NODINPUT)) {
        void **vt = *(void ***)*out;
        if (vt[4] != (void *)hk_EnumDevices) {
            DWORD old;
            if (!real_enum) real_enum = (enum_fn)vt[4];
            VirtualProtect(&vt[4], 4, PAGE_READWRITE, &old);
            vt[4] = (void *)hk_EnumDevices;
            VirtualProtect(&vt[4], 4, old, &old);
        }
        logm("dinput: DirectInput8Create %x, game controllers hidden\n", (unsigned)r, 0, 0, 0);
    }
    return r;
}

/* ---------------------------------------------------------------- save redirect */

/* During playback the game's save.dat/system.dat (and any temporary file
 * named after them) live in TH175REC_SAVEDIR, a copy made from the replay,
 * so watching a replay never changes the player's own save. */
static unsigned redirects, save_lookups;
static const char *save_leaf_w(const WCHAR *p, char *leaf, unsigned cap) {
    if (!p) return NULL;
    const WCHAR *b = p;
    for (; *p; ++p) if (*p == '\\' || *p == '/' || *p == ':') b = p + 1;
    unsigned k = 0;
    for (; b[k] && k + 1 < cap; ++k) { if (b[k] > 126) return NULL; leaf[k] = (char)b[k]; }
    leaf[k] = 0;
    return leaf;
}
static const char *save_leaf_a(const char *p, char *leaf, unsigned cap) {
    if (!p) return NULL;
    const char *b = p;
    for (; *p; ++p) if (*p == '\\' || *p == '/' || *p == ':') b = p + 1;
    unsigned k = 0;
    for (; b[k] && k + 1 < cap; ++k) { if ((unsigned char)b[k] > 126) return NULL; leaf[k] = b[k]; }
    leaf[k] = 0;
    return leaf;
}
static int is_save_leaf(const char *leaf) {
    if (!leaf) return 0;
    if (str_ieq_n(leaf, "save.dat", 8) || str_ieq_n(leaf, "system.dat", 10)) return 1;
    if (save_lookups < 40 && (str_ieq_n(leaf, "save", 4) || str_ieq_n(leaf, "system", 6))) { ++save_lookups; logs("redirect: left %s alone\n", leaf, 0, 0); }
    return 0;
}
/* Returns the redirected wide path in out, or NULL to pass through. */
static const WCHAR *redirect_w(const WCHAR *path, WCHAR *out, unsigned cap) {
    char leaf[80];
    if (!save_dir[0] || !is_save_leaf(save_leaf_w(path, leaf, sizeof leaf))) return NULL;
    save_path(out, cap, leaf);
    if (redirects++ < 40) logw("redirect: %S\n", out, 0);
    return out;
}
static const WCHAR *redirect_a(const char *path, WCHAR *out, unsigned cap) {
    char leaf[80];
    if (!save_dir[0] || !is_save_leaf(save_leaf_a(path, leaf, sizeof leaf))) return NULL;
    save_path(out, cap, leaf);
    if (redirects++ < 40) logw("redirect: %S\n", out, 0);
    return out;
}
typedef HANDLE (WINAPI *createfilew_fn)(LPCWSTR, DWORD, DWORD, void *, DWORD, DWORD, HANDLE);
typedef HANDLE (WINAPI *createfilea_fn)(LPCSTR, DWORD, DWORD, void *, DWORD, DWORD, HANDLE);
static HANDLE WINAPI hk_CreateFileW(LPCWSTR name, DWORD acc, DWORD share, void *sa, DWORD disp, DWORD fl, HANDLE tmpl) {
    WCHAR alt[700]; const WCHAR *r = redirect_w(name, alt, 700);
    return ((createfilew_fn)real[F_CREATEFILEW])(r ? r : name, acc, share, sa, disp, fl, tmpl);
}
static HANDLE WINAPI hk_CreateFileA(LPCSTR name, DWORD acc, DWORD share, void *sa, DWORD disp, DWORD fl, HANDLE tmpl) {
    WCHAR alt[700]; const WCHAR *r = redirect_a(name, alt, 700);
    if (r) return ((createfilew_fn)real[F_CREATEFILEW])(r, acc, share, sa, disp, fl, tmpl);
    return ((createfilea_fn)real[F_CREATEFILEA])(name, acc, share, sa, disp, fl, tmpl);
}
static BOOL WINAPI hk_DeleteFileW(LPCWSTR name) {
    WCHAR alt[700]; const WCHAR *r = redirect_w(name, alt, 700);
    return ((BOOL (WINAPI *)(LPCWSTR))real[F_DELETEFILEW])(r ? r : name);
}
static BOOL WINAPI hk_DeleteFileA(LPCSTR name) {
    WCHAR alt[700]; const WCHAR *r = redirect_a(name, alt, 700);
    if (r) return ((BOOL (WINAPI *)(LPCWSTR))real[F_DELETEFILEW])(r);
    return ((BOOL (WINAPI *)(LPCSTR))real[F_DELETEFILEA])(name);
}
static BOOL WINAPI hk_MoveFileExW(LPCWSTR a, LPCWSTR b, DWORD fl) {
    WCHAR x[700], y[700]; const WCHAR *ra = redirect_w(a, x, 700), *rb = redirect_w(b, y, 700);
    return ((BOOL (WINAPI *)(LPCWSTR, LPCWSTR, DWORD))real[F_MOVEFILEEXW])(ra ? ra : a, rb ? rb : b, fl);
}
static BOOL WINAPI hk_MoveFileA(LPCSTR a, LPCSTR b) {
    WCHAR x[700], y[700]; const WCHAR *ra = redirect_a(a, x, 700), *rb = redirect_a(b, y, 700);
    if (!ra && !rb) return ((BOOL (WINAPI *)(LPCSTR, LPCSTR))real[F_MOVEFILEA])(a, b);
    WCHAR wa[700], wb[700];
    if (!ra) { wcopy_ascii(wa, 700, NULL, a); ra = wa; }
    if (!rb) { wcopy_ascii(wb, 700, NULL, b); rb = wb; }
    return ((BOOL (WINAPI *)(LPCWSTR, LPCWSTR, DWORD))real[F_MOVEFILEEXW])(ra, rb, MOVEFILE_COPY_ALLOWED);
}
static DWORD WINAPI hk_GetFileAttributesW(LPCWSTR name) {
    WCHAR alt[700]; const WCHAR *r = redirect_w(name, alt, 700);
    return ((DWORD (WINAPI *)(LPCWSTR))real[F_GFAW])(r ? r : name);
}
static DWORD WINAPI hk_GetFileAttributesA(LPCSTR name) {
    WCHAR alt[700]; const WCHAR *r = redirect_a(name, alt, 700);
    if (r) return ((DWORD (WINAPI *)(LPCWSTR))real[F_GFAW])(r);
    return ((DWORD (WINAPI *)(LPCSTR))real[F_GFAA])(name);
}
static BOOL WINAPI hk_GetFileAttributesExW(LPCWSTR name, int level, void *info) {
    WCHAR alt[700]; const WCHAR *r = redirect_w(name, alt, 700);
    return ((BOOL (WINAPI *)(LPCWSTR, int, void *))real[F_GFAEXW])(r ? r : name, level, info);
}

/* need: 0 always, 1 only with a save redirect, 2 only with PIN_NODINPUT */
#include "frame_capture.h"

/* need: 0 always, 1 with a save redirect, 2 with DirectInput hidden, 3 with captures requested */
static const struct { const char *dll, *name; unsigned f; void *hook; int need; } wrapped[] = {
    {"kernel32.dll", "GetProcAddress", F_MODGPA, (void *)hk_ModGPA, 0},
    {"kernel32.dll", "ExitProcess", F_EXIT, (void *)hk_ExitProcess, 0},
    {"kernel32.dll", "TerminateProcess", F_TERMINATE, (void *)hk_TerminateProcess, 0},
    {"kernel32.dll", "HeapFree", F_HEAPFREE, (void *)hk_HeapFree, 0},
    {"kernel32.dll", "QueryPerformanceCounter", F_QPC, (void *)hk_QPC, 0},
    {"kernel32.dll", "QueryPerformanceFrequency", F_QPF, (void *)hk_QPF, 0},
    {"kernel32.dll", "GetTickCount", F_GTC, (void *)hk_GTC, 0},
    {"kernel32.dll", "GetTickCount64", F_GTC64, (void *)hk_GTC64, 0},
    {"kernel32.dll", "GetSystemTimeAsFileTime", F_SYSFT, (void *)hk_SYSFT, 0},
    {"kernel32.dll", "GetSystemTimePreciseAsFileTime", F_SYSFTP, (void *)hk_SYSFTP, 0},
    {"kernel32.dll", "GetLocalTime", F_LOCALTIME, (void *)hk_LOCALTIME, 0},
    {"kernel32.dll", "GetSystemTime", F_SYSTIME, (void *)hk_SYSTIME, 0},
    {"kernel32.dll", "CreateThread", F_CREATETHREAD, (void *)hk_CreateThread, 0},
    {"kernel32.dll", "CreateFileW", F_CREATEFILEW, (void *)hk_CreateFileW, 1},
    {"kernel32.dll", "CreateFileA", F_CREATEFILEA, (void *)hk_CreateFileA, 1},
    {"kernel32.dll", "DeleteFileW", F_DELETEFILEW, (void *)hk_DeleteFileW, 1},
    {"kernel32.dll", "DeleteFileA", F_DELETEFILEA, (void *)hk_DeleteFileA, 1},
    {"kernel32.dll", "MoveFileExW", F_MOVEFILEEXW, (void *)hk_MoveFileExW, 1},
    {"kernel32.dll", "MoveFileA", F_MOVEFILEA, (void *)hk_MoveFileA, 1},
    {"kernel32.dll", "GetFileAttributesW", F_GFAW, (void *)hk_GetFileAttributesW, 1},
    {"kernel32.dll", "GetFileAttributesA", F_GFAA, (void *)hk_GetFileAttributesA, 1},
    {"kernel32.dll", "GetFileAttributesExW", F_GFAEXW, (void *)hk_GetFileAttributesExW, 1},
    {"winmm.dll", "timeGetTime", F_TGT, (void *)hk_TGT, 0},
    {"user32.dll", "GetAsyncKeyState", F_GAKS, (void *)hk_GAKS, 0},
    {"user32.dll", "GetKeyState", F_GKS, (void *)hk_GKS, 0},
    {"user32.dll", "GetForegroundWindow", F_GFW, (void *)hk_GFW, 0},
    {"user32.dll", "GetCursorPos", F_GCP, (void *)hk_GCP, 0},
    {"user32.dll", "GetCursorInfo", F_GCI, (void *)hk_GCI, 0},
    {"xinput1_3.dll", (const char *)2, F_XIGS, (void *)hk_XIGS, 0},
    {"dinput8.dll", "DirectInput8Create", F_DI8CREATE, (void *)hk_DI8Create, 0},
    {"d3d11.dll", "D3D11CreateDeviceAndSwapChain", F_D3D11CDS, (void *)hk_D3D11CreateDeviceAndSwapChain, 3},
};
#define NWRAPPED (sizeof wrapped / sizeof wrapped[0])
static int wrap_wanted(unsigned i) {
    return wrapped[i].need == 0 || (wrapped[i].need == 1 && save_dir[0]) || (wrapped[i].need == 2 && (pins & PIN_NODINPUT))
        || (wrapped[i].need == 3 && (capture_count || draw_capture_frame || thread_log_from || render_sync));
}

/* ---------------------------------------------------------------- mapper hooks */

static FARPROC (WINAPI *real_GPA)(HMODULE, LPCSTR);
static HMODULE (WINAPI *real_LLA)(LPCSTR);
static LPVOID (WINAPI *real_VA)(void *, SIZE_T, DWORD, DWORD);
static HWND (WINAPI *real_CWEA)(DWORD, LPCSTR, LPCSTR, DWORD, int, int, int, int, HWND, void *, HINSTANCE, void *);
static BOOL (WINAPI *real_CPA)(LPCSTR, char *, void *, void *, BOOL, DWORD, void *, LPCSTR, void *, PROCESS_INFORMATION *);

static struct { HMODULE h; char name[40]; } dlls[64];
static int ndlls;
static unsigned map_base, map_size, map_seen;

static int in_mapper(void *ra) { unsigned a = (unsigned)ra - game_base; return a >= 0x14020 && a < 0x14640; }

static const char *basename_of(const char *p) {
    const char *b = p;
    for (; *p; ++p) if (*p == '\\' || *p == '/') b = p + 1;
    return b;
}

static HMODULE WINAPI hk_LLA(LPCSTR name) {
    HMODULE h = real_LLA(name);
    if (in_mapper(__builtin_return_address(0)) && h) {
        int i; for (i = 0; i < ndlls && dlls[i].h != h; ++i) {}
        if (i == ndlls && ndlls < 64) {
            const char *b = basename_of(name); unsigned k = 0;
            while (b[k] && k < 39) { dlls[i].name[k] = b[k]; ++k; }
            dlls[i].name[k] = 0; dlls[i].h = h; ++ndlls;
        }
    }
    return h;
}

static LPVOID WINAPI hk_VA(void *addr, SIZE_T size, DWORD type, DWORD prot) {
    LPVOID r = real_VA(addr, size, type, prot);
    if (r && in_mapper(__builtin_return_address(0)) && type == MEM_RESERVE) { map_base = (unsigned)r; map_size = size; }
    return r;
}

static void on_module_mapped(void) {
    unsigned base = map_base;
    unsigned pe = *(unsigned *)(base + 0x3c);
    unsigned erva = *(unsigned *)(base + pe + 24 + 96);
    const char *name = erva ? (const char *)(base + *(unsigned *)(base + erva + 12)) : "?";
    int m = add_module(base, map_size, name);
    if (m == 255) return;
    if (str_eq(name, "lang_squirrel3.1.avs")) sq_base = base;
    if (str_eq(name, "random.avs")) random_mod = (unsigned)m;
    if (str_eq(name, "composition.avs")) comp_mod = (unsigned)m;
    if (str_eq(name, "input.avs")) input_mod = (unsigned)m;
    hook_exports(m);
}

static FARPROC WINAPI hk_GPA(HMODULE h, LPCSTR name) {
    FARPROC r = real_GPA(h, name);
    if (!in_mapper(__builtin_return_address(0)) || !r) return r;
    if (map_base && map_base != map_seen) { map_seen = map_base; on_module_mapped(); }
    const char *dll = "?";
    for (int i = 0; i < ndlls; ++i) if (dlls[i].h == h) { dll = dlls[i].name; break; }
    int ordinal = ((unsigned)name >> 16) == 0;
    for (unsigned i = 0; i < NWRAPPED; ++i) {
        if (!str_ieq(dll, wrapped[i].dll) || !wrap_wanted(i)) continue;
        int match = ordinal ? ((unsigned)wrapped[i].name >> 16) == 0 && (unsigned)wrapped[i].name == (unsigned)name
                            : ((unsigned)wrapped[i].name >> 16) != 0 && str_eq(wrapped[i].name, name);
        if (!match) continue;
        if (!real[wrapped[i].f]) real[wrapped[i].f] = r;
        return (FARPROC)wrapped[i].hook;
    }
    return r;
}

static HWND WINAPI hk_CWEA(DWORD ex, LPCSTR cls, LPCSTR title, DWORD style, int x, int y, int w, int hgt, HWND parent, void *menu, HINSTANCE inst, void *param) {
    HWND r = real_CWEA(ex, cls, title, style, x, y, w, hgt, parent, menu, inst, param);
    if (!parent && !main_hwnd) { main_hwnd = r; logm("main window %x\n", (unsigned)r, 0, 0, 0); }
    return r;
}

static BOOL WINAPI hk_CPA(LPCSTR app, char *cmd, void *pa, void *ta, BOOL inh, DWORD fl, void *env, LPCSTR dir, void *si, PROCESS_INFORMATION *pi) {
    BOOL r = real_CPA(app, cmd, pa, ta, inh, fl, env, dir, si, pi);
    if (r && pi) { child_process = pi->hProcess; logs("child process %s pid %u\n", cmd ? cmd : "?", pi->dwProcessId, 0); }
    return r;
}

static int patch_iat(unsigned base, const char *dll, const char *fn, void *hook, void **orig) {
    unsigned pe = *(unsigned *)(base + 0x3c);
    unsigned irva = *(unsigned *)(base + pe + 24 + 104);
    for (unsigned *d = (unsigned *)(base + irva); d[3]; d += 5) {
        if (!str_ieq((const char *)(base + d[3]), dll)) continue;
        unsigned *names = (unsigned *)(base + (d[0] ? d[0] : d[4]));
        unsigned *iat = (unsigned *)(base + d[4]);
        for (unsigned i = 0; names[i]; ++i) {
            if (names[i] & 0x80000000u) continue;
            if (!str_eq((const char *)(base + names[i] + 2), fn)) continue;
            DWORD old;
            VirtualProtect(&iat[i], 4, PAGE_READWRITE, &old);
            if (orig && !*orig) *orig = (void *)iat[i];
            iat[i] = (unsigned)hook;
            VirtualProtect(&iat[i], 4, old, &old);
            return 1;
        }
    }
    return 0;
}

/* ---------------------------------------------------------------- lifecycle */

static void write_status(int replay_bytes) {
    HANDLE h = open_out(L"status.txt");
    if (h == INVALID_HANDLE_VALUE) return;
    char line[900]; unsigned n; DWORD w;
    n = fmt(line, sizeof line, "frames %u\n", frame); WriteFile(h, line, n, &w, NULL);
    if (capturing) { n = fmt(line, sizeof line, "replay %u %S\n", (unsigned)replay_bytes, record_path); WriteFile(h, line, n, &w, NULL); }
    if (playback) {
        n = fmt(line, sizeof line, "playback %u %u\n", frame, replay_frames); WriteFile(h, line, n, &w, NULL);
        n = fmt(line, sizeof line, "sync %u %u %u\n", sync_checked, sync_bad_count, sync_bad_frame); WriteFile(h, line, n, &w, NULL);
    }
    CloseHandle(h);
}

static int finished;
static void finish_impl(int take_lock) {
    if (finished) return;
    finished = 1;
    /* At process exit another thread may have died holding the lock. */
    if (take_lock) EnterCriticalSection(&lock);
    t_flush();
    if (trace_h != INVALID_HANDLE_VALUE) { FlushFileBuffers(trace_h); CloseHandle(trace_h); trace_h = INVALID_HANDLE_VALUE; }
    if (take_lock) LeaveCriticalSection(&lock);
    int replay_bytes = capturing ? write_replay(0, take_lock) : 0;
    logm("finish: frames %u natives %u exports %u trace bytes %u\n", frame, nnatives, nexports, (unsigned)total_bytes);
    logm("finish: objects %u arena %u sqapi %x\n", obj_next - 1, arena_used, (unsigned)sqapi, 0);
    if (raw_enabled) logm("finish: %u missed exact key or focus changes, %u pending\n",
                          raw_missed, nraw_inputs - raw_consumed, 0, 0);
    for (unsigned k = 0; k < NSTREAMS; ++k) {
        if (streams[k].fed || streams[k].pinned) logs("finish: %s fed %u recorded, pinned %u\n", stream_natives[k].name, streams[k].fed, streams[k].pinned);
        if (captured[k].n) logs("finish: %s captured %u results\n", stream_natives[k].name, captured[k].n, 0);
    }
    if (capturing) logm("finish: captured %u key runs, %u pad changes, %u sync hashes, replay written %u times\n", ncap_keys, ncap_pads, nsync_rec, replay_writes);
    if (playback) logm("finish: playback %u of %u frames, sync checked %u, mismatched %u\n", frame, replay_frames, sync_checked, sync_bad_count);
    if (dinput_hidden) logm("finish: hid %u DirectInput game controller enumerations\n", dinput_hidden, 0, 0, 0);
    if (di_recording || di_playing) logs("finish: DirectInput %s %u controllers, %u results\n", di_recording ? "recorded" : "played", di_ndev, di_nentries);
    for (unsigned d = 0; (di_recording || di_playing) && d < di_ndev; ++d)
        logm("finish: DirectInput device %u calls: Acquire %u, Poll %u, GetDeviceState %u\n", d, di_calls[d][7], di_calls[d][25], di_calls[d][9]);
    if (liquid_frame_sync) logm("liquid frame sync: %u frame barriers, %u lifecycle or queue barriers\n",
                                liquid_frame_barriers, liquid_extra_barriers, 0, 0);
    if (render_sync) logm("render sync: last presented frame %u, %u waits, %u timed out (%u before the first pass)\n",
                          presented_frame, render_sync_waits, render_sync_missed, render_sync_startup);
    if (render_sync) logm("render sync: %u frame hashes\n", hash_written, 0, 0, 0);
    if (hash_out != INVALID_HANDLE_VALUE) CloseHandle(hash_out);
    logm("finish: %u resource loads run inline, %u save file redirects\n", sync_loads, redirects, 0, 0);
    for (int i = 0; i < nmods && i < 64; ++i) {
        if (pool_submits[i]) logs("finish: kernel pool tasks from %s: %u\n", mods[i].name, pool_submits[i], 0);
        if (tpw_submits[i]) logs("finish: SubmitThreadpoolWork from %s: %u\n", mods[i].name, tpw_submits[i], 0);
    }
    logm("finish: settled delayload %u times, waited %u ms, pinned globals %u, clock %u\n", settle_waits, settle_ms, skipframe_overrides, clock_overrides);
    write_status(replay_bytes);
    if (log_h != INVALID_HANDLE_VALUE) { FlushFileBuffers(log_h); }
    if (liquid_file != INVALID_HANDLE_VALUE) { CloseHandle(liquid_file); liquid_file = INVALID_HANDLE_VALUE; }
    vspace_finish();
    if (capture_count) logm("capture: %u frames written, %u failed\n", capture_written, capture_failed, 0, 0);
}
static void finish(void) { finish_impl(1); }

static unsigned env_uint(LPCSTR name, unsigned base, unsigned def) {
    char num[32];
    DWORD n = GetEnvironmentVariableA(name, num, 32);
    if (!n || n >= 32) return def;
    unsigned x = 0;
    for (char *c = num; *c; ++c) { int d = hex_digit(*c); if (d < 0 || (unsigned)d >= base) break; x = x * base + (unsigned)d; }
    return x;
}
static int env_path(LPCWSTR name, WCHAR *out, unsigned cap) {
    DWORD n = GetEnvironmentVariableW(name, out, cap);
    if (!n || n >= cap) { out[0] = 0; return 0; }
    return 1;
}

static void init(void) {
    InitializeCriticalSection(&lock);
    InitializeCriticalSection(&cap_lock);
    if (!env_path(L"TH175REC_DIR", outdir, 590)) return;
    log_h = open_out(L"recorder.log");
    GetLocalTime(&start_time);
    /* Unset means on, as in the environment interface of notes/21; the launcher always sets it. */
    tracing = env_uint("TH175REC_TRACE", 10, 1) != 0;
    no_steam = env_uint("TH175REC_NOSTEAM", 10, 0) == 1;
    pins = env_uint("TH175REC_PINS", 16, PIN_DEFAULT);
    if (env_uint("TH175REC_SETTLE", 10, 1) == 0) pins &= ~(PIN_LOADS | PIN_CLOCK | PIN_FPS | PIN_RANDOM | PIN_GLOBALS | PIN_AUDIO);
    stop_frame = env_uint("TH175REC_FRAMES", 10, 0);
    render_sync = env_uint("TH175REC_RENDER_SYNC", 10, 0) != 0;
    frame_hashes = render_sync && env_uint("TH175REC_FRAME_HASHES", 10, 0) != 0;
    {
        char spec[40]; DWORD n = GetEnvironmentVariableA("TH175REC_THREAD_LOG", spec, sizeof spec);
        if (n && n < sizeof spec) {
            const char *q = spec;
            while (*q >= '0' && *q <= '9') thread_log_from = thread_log_from * 10 + (unsigned)(*q++ - '0');
            if (*q == ',') ++q;
            while (*q >= '0' && *q <= '9') thread_log_to = thread_log_to * 10 + (unsigned)(*q++ - '0');
            if (thread_log_to < thread_log_from) thread_log_to = thread_log_from;
        }
    }
    liquid_from = env_uint("TH175REC_LIQUID_FROM", 10, 0);
    liquid_frame_sync = env_uint("TH175REC_LIQUID_FRAME_SYNC", 10, 0) != 0;
    vspace_log = env_uint("TH175REC_VSPACE_LOG", 10, 0) != 0;
    dinput_log = env_uint("TH175REC_DINPUT_LOG", 10, 0) != 0;
    speed = env_uint("TH175REC_SPEED", 10, 1);
    if (speed < 1) speed = 1; else if (speed > 16) speed = 16;
    speed_base = speed_want = speed;
    { char v[32]; DWORD n = GetEnvironmentVariableA("TH175REC_TEST_PAUSE", v, sizeof v);
      if (n && n < sizeof v) { unsigned a = 0, b = 0, i = 0; while (v[i] >= '0' && v[i] <= '9') a = a * 10 + (unsigned)(v[i++] - '0'); if (v[i] == ',') { ++i; while (v[i] >= '0' && v[i] <= '9') b = b * 10 + (unsigned)(v[i++] - '0'); } test_pause_at = a; test_pause_ms = b; } }
    if (speed != 1) logm("speed %u\n", speed, 0, 0, 0);
    vspace_query_from = env_uint("TH175REC_VSPACE_QUERY_FROM", 10, 0);
    {
        char spec[128];
        DWORD n = GetEnvironmentVariableA("TH175REC_VSPACE_WATCH", spec, sizeof spec);
        for (const char *s = n && n < sizeof spec ? spec : ""; *s && vspace_watch_n < 4;) {
            unsigned v = 0;
            while (*s >= '0' && *s <= '9') v = v * 10 + (unsigned)(*s++ - '0');
            vspace_watch_id[vspace_watch_n++] = v;
            while (*s && *s != ',') ++s;
            if (*s == ',') ++s;
        }
    }
    vspace_query_to = env_uint("TH175REC_VSPACE_QUERY_TO", 10, 0);
    {
        static char spec[4096];
        DWORD n = GetEnvironmentVariableA("TH175REC_CAPTURE", spec, sizeof spec);
        if (n && n < sizeof spec) capture_parse(spec);
        n = GetEnvironmentVariableA("TH175REC_CAPTURE_DRAWS", spec, sizeof spec);
        if (n && n < sizeof spec) draw_frames_parse(spec);
    }
    if (liquid_from) liquid_start();
    env_path(L"TH175REC_SAVEDIR", save_dir, 590);
    capturing = env_path(L"TH175REC_RECORD", record_path, 590);

    tbuf = tracing ? VirtualAlloc(NULL, TBUF, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE) : NULL;
    arena = VirtualAlloc(NULL, ARENA, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    natives = VirtualAlloc(NULL, MAX_NATIVES * sizeof(native_entry), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (tracing) {
        obj_keys = VirtualAlloc(NULL, OBJ_SLOTS * 4, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        obj_ids = VirtualAlloc(NULL, OBJ_SLOTS * 4, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    }
    if (!arena || !natives || (tracing && (!tbuf || !obj_keys || !obj_ids))) { logm("init: allocation failed\n", 0, 0, 0, 0); tracing = capturing = 0; return; }
    if (tracing) trace_h = open_out(L"trace.bin");

    t_raw("TH175REC", 8); t_u32(1);
    thread_index();
    game_base = (unsigned)GetModuleHandleW(NULL);
    unsigned pe = *(unsigned *)(game_base + 0x3c);
    game_size = *(unsigned *)(game_base + pe + 24 + 56);
    add_module(game_base, game_size, "game.exe");

    WCHAR path[600];
    if (env_path(L"TH175REC_REPLAY", path, 600)) {
        if (!load_replay(path)) { logm("init: cannot load replay\n", 0, 0, 0, 0); ExitProcess(19); }
        else if (!stop_frame) stop_frame = replay_frames;
        if (replay_flags & RF_LIQUID_SYNC) {
            if (!liquid_frame_sync) logm("replay: recorded with the liquid frame sync, playing with it\n", 0, 0, 0, 0);
            liquid_frame_sync = 1;
        }
    } else if (env_path(L"TH175REC_INPUT", path, 600)) {
        /* Input scripts carry no DirectInput: controllers stay hidden unless the
         * pins are given explicitly (then real ones play and are recorded). */
        char given[16];
        load_input_script(path);
        if (!GetEnvironmentVariableA("TH175REC_PINS", given, sizeof given)) pins |= PIN_NODINPUT;
    }
    /* While recording, frame sync makes the live liquid reproducible: the replay
     * can later be re-simulated without its liquid streams (notes/27). */
    if (liquid_frame_sync && playback) {
        for (unsigned k = 0; k < NSTREAMS; ++k) {
            const char *name = stream_natives[k].name;
            if (streams[k].n && str_len(name) >= 8 && !memcmp(name, "_liquid_", 8)) {
                logs("liquid frame sync: remove replay result stream %s\n", name, 0, 0);
                ExitProcess(20);
            }
        }
    }
    if (capturing) {
        char info[1200];
        DWORD n = GetEnvironmentVariableA("TH175REC_GAME", info, sizeof info);
        if (!n || n >= sizeof info) info[0] = 0;
        parse_game_info(info);
        snapshot_saves();
    }

    HMODULE k32 = GetModuleHandleA("kernel32.dll"), u32 = GetModuleHandleA("user32.dll"), wmm = GetModuleHandleA("winmm.dll");
    for (unsigned i = 0; i < NWRAPPED; ++i) {
        if (((unsigned)wrapped[i].name >> 16) == 0) continue;
        HMODULE h = str_ieq(wrapped[i].dll, "kernel32.dll") ? k32 : str_ieq(wrapped[i].dll, "user32.dll") ? u32 : str_ieq(wrapped[i].dll, "winmm.dll") ? wmm : NULL;
        if (h && !real[wrapped[i].f]) real[wrapped[i].f] = GetProcAddress(h, wrapped[i].name);
    }
    int ok = 1;
    ok &= patch_iat(game_base, "KERNEL32.dll", "GetProcAddress", (void *)hk_GPA, (void **)&real_GPA);
    ok &= patch_iat(game_base, "KERNEL32.dll", "LoadLibraryA", (void *)hk_LLA, (void **)&real_LLA);
    ok &= patch_iat(game_base, "KERNEL32.dll", "VirtualAlloc", (void *)hk_VA, (void **)&real_VA);
    ok &= patch_iat(game_base, "USER32.dll", "CreateWindowExA", (void *)hk_CWEA, (void **)&real_CWEA);
    ok &= patch_iat(game_base, "KERNEL32.dll", "CreateProcessA", (void *)hk_CPA, (void **)&real_CPA);
    for (unsigned i = 0; i < NWRAPPED; ++i) {
        /* game.exe's own GetProcAddress slot belongs to the mapper hook. */
        if (((unsigned)wrapped[i].name >> 16) == 0 || wrapped[i].f == F_MODGPA || !wrap_wanted(i)) continue;
        const char *dll = str_ieq(wrapped[i].dll, "kernel32.dll") ? "KERNEL32.dll" : str_ieq(wrapped[i].dll, "user32.dll") ? "USER32.dll"
                        : str_ieq(wrapped[i].dll, "winmm.dll") ? "WINMM.dll" : NULL;
        if (dll && patch_iat(game_base, dll, wrapped[i].name, wrapped[i].hook, NULL)) logs("game.exe import %s wrapped\n", wrapped[i].name, 0, 0);
    }
    if (pins & PIN_LOADS) hook_thread_pool();
    logm("init: game base %x size %x mapper hooks %u synthetic %u\n", game_base, game_size, (unsigned)ok, (unsigned)synthetic);
    logm("init: stop frame %u pins %x no steam %u trace %u\n", stop_frame, pins, (unsigned)no_steam, (unsigned)tracing);
    logm("init: record %u playback %u save redirect %u\n", (unsigned)capturing, (unsigned)playback, save_dir[0] != 0, 0);
    if (capturing) logw("init: replay file %S\n", record_path, 0);
    if (save_dir[0]) logw("init: saves in %S\n", save_dir, 0);
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, void *reserved) {
    if (reason == DLL_PROCESS_ATTACH) { DisableThreadLibraryCalls(h); init(); }
    else if (reason == DLL_PROCESS_DETACH) finish_impl(reserved == NULL);
    return 1;
}
