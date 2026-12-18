/* th175rec.exe: launcher for the th175 replay mod (notes/25-replay-mod.md).
 *
 * Put th175rec.exe and th175rec.dll next to game.exe and run th175rec.exe:
 *   th175rec.exe                 play and record replays\th175_<date>.th175r
 *   th175rec.exe FILE.th175r     watch a replay (or drop the file on the exe)
 * Developer options are listed by --help. Started with no arguments while
 * TH175REC_DIR is set, it keeps the environment interface of notes/21.
 *
 * The launcher starts game.exe suspended, holds it at its entry point after
 * the Windows loader has finished, injects th175rec.dll and lets the game
 * run. The entry point is parked with a two-byte `jmp $` and restored before
 * the game executes any of its own code, so the watchdog child sees pristine
 * code. Settings reach the DLL as TH175REC_* environment variables. */
#include "util.h"
#include "replay.h"

static HANDLE logfile = INVALID_HANDLE_VALUE;
static int batch;

static void say(const char *f, ...) {
    char line[2048];
    __builtin_va_list ap; __builtin_va_start(ap, f);
    unsigned n = vfmt(line, sizeof line, f, ap);
    __builtin_va_end(ap);
    DWORD w;
    WriteFile(GetStdHandle(STD_ERROR_HANDLE), line, n, &w, NULL);
    if (logfile != INVALID_HANDLE_VALUE) WriteFile(logfile, line, n, &w, NULL);
}

/* A message for the player: console, log and (unless --batch) a dialog. */
static void tell(unsigned icon, const char *f, ...) {
    char text[1600];
    __builtin_va_list ap; __builtin_va_start(ap, f);
    unsigned n = vfmt(text, sizeof text, f, ap);
    __builtin_va_end(ap);
    say("th175rec: %s\n", text);
    if (batch) return;
    WCHAR w[1600];
    for (unsigned i = 0; i <= n; ++i) w[i] = (WCHAR)(unsigned char)text[i];
    MessageBoxW(NULL, w, L"th175 replay", icon);
}

static void usage(void) {
    say("usage: th175rec.exe [options] [replay.th175r]\n"
        "  (no file)          play normally and record replays\\th175_<date>.th175r\n"
        "  replay.th175r      watch a replay (same as --play)\n"
        "  --play FILE        watch FILE\n"
        "  --record FILE      write the replay to FILE\n"
        "  --no-record        do not write a replay\n"
        "  --trace DIR        developer: write the full trace and logs to DIR\n"
        "  --log-dir DIR      where launcher.log, recorder.log and status.txt go (default replays)\n"
        "  --frames N         stop after N frames (playback: default the replay's length)\n"
        "  --speed N          playback: run N times as fast (1-16; the game plays the same)\n"
        "  --input FILE       developer: synthetic input script (tools/rectrace.py input)\n"
        "  --pins HEX         developer: determinism pins for a recording (default %x)\n"
        "  --steam            keep steam_api.avs (needs Steam running; Steam Input is not recorded)\n"
        "  --game-dir DIR     folder of game.exe (default: this program's folder)\n"
        "  --batch            no dialogs\n", PIN_DEFAULT);
}

/* ---------------------------------------------------------------- command line */

static WCHAR argpool[16384];
static WCHAR *argv[64];
static int argc;

/* CommandLineToArgvW rules: quotes group, 2n backslashes + quote = n
 * backslashes and a quote toggle, 2n+1 = n backslashes and a literal quote. */
static void split_args(const WCHAR *p) {
    unsigned k = 0;
    if (*p == '"') { ++p; while (*p && *p != '"') ++p; if (*p) ++p; }
    else while (*p && *p != ' ' && *p != '\t') ++p;
    for (;;) {
        while (*p == ' ' || *p == '\t') ++p;
        if (!*p || argc >= 63 || k + 2 >= sizeof argpool / 2) break;
        argv[argc++] = &argpool[k];
        int quoted = 0;
        while (*p && (quoted || (*p != ' ' && *p != '\t'))) {
            unsigned bs = 0;
            while (*p == '\\') { ++bs; ++p; }
            if (*p == '"') {
                for (unsigned i = 0; i < bs / 2 && k + 2 < sizeof argpool / 2; ++i) argpool[k++] = '\\';
                if (bs & 1) argpool[k++] = '"';
                else if (quoted && p[1] == '"') { argpool[k++] = '"'; ++p; }
                else quoted = !quoted;
                ++p;
            } else {
                for (unsigned i = 0; i < bs && k + 2 < sizeof argpool / 2; ++i) argpool[k++] = '\\';
                if (*p && k + 2 < sizeof argpool / 2) argpool[k++] = *p++;
            }
        }
        argpool[k++] = 0;
    }
}

static int warg_is(const WCHAR *a, const char *s) {
    while (*a && *s && *a == (WCHAR)(unsigned char)*s) ++a, ++s;
    return !*a && !*s;
}
static unsigned wparse(const WCHAR *s, unsigned base) {
    unsigned x = 0;
    for (; *s; ++s) { int d = *s < 128 ? hex_digit((char)*s) : -1; if (d < 0 || (unsigned)d >= base) break; x = x * base + (unsigned)d; }
    return x;
}
static int full_path(const WCHAR *in, WCHAR *out, unsigned cap) {
    DWORD n = GetFullPathNameW(in, cap, out, NULL);
    return n && n < cap;
}
static int exists(const WCHAR *p) { return GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES; }
static void join(WCHAR *out, unsigned cap, const WCHAR *dir, const char *leaf) {
    WCHAR tmp[700];
    unsigned n = wstr_len(dir);
    wcopy(tmp, 700, dir, (n && (dir[n - 1] == '\\' || dir[n - 1] == '/')) ? NULL : L"\\");
    wcopy_ascii(out, cap, tmp, leaf);
}
static void setenv_w(const char *name, const WCHAR *value) {
    WCHAR n[64]; wcopy_ascii(n, 64, NULL, name);
    SetEnvironmentVariableW(n, value);
}
static void setenv_a(const char *name, const char *value) {
    WCHAR v[1400]; wcopy_ascii(v, 1400, NULL, value);
    setenv_w(name, value ? v : NULL);
}

/* ---------------------------------------------------------------- game files */

static const char *const game_files[] = { "game.exe", "data.cga", "data.cgb" };
#define NGAME (sizeof game_files / sizeof game_files[0])
static struct { int ok; unsigned size; unsigned char sha[32]; } local[NGAME];

static int hash_file(const WCHAR *path, unsigned *size, unsigned char out[32]) {
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    static unsigned char *chunk;
    if (!chunk) chunk = VirtualAlloc(NULL, 1u << 20, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    sha256_t s; sha256_init(&s);
    unsigned total = 0; DWORD got = 0; int ok = chunk != NULL;
    while (ok && ReadFile(h, chunk, 1u << 20, &got, NULL) && got) { sha256_update(&s, chunk, got); total += got; }
    CloseHandle(h);
    sha256_final(&s, out);
    *size = total;
    return ok;
}

/* Hashing the three files reads 360 MB (about 2.4 s). th175rec-hashes.txt in
 * the game folder keeps each file's size, last-write time and SHA-256; a file
 * whose size and time are unchanged is not read again. Delete the file to
 * force a full rehash. Lines: "<name> <size> <write time, 100 ns> <sha256 hex>". */
static int file_stamp(const WCHAR *path, unsigned long long *size, unsigned long long *time) {
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (!GetFileAttributesExW(path, GetFileExInfoStandard, &a)) return 0;
    *size = (unsigned long long)a.nFileSizeHigh << 32 | a.nFileSizeLow;
    *time = (unsigned long long)a.ftLastWriteTime.dwHighDateTime << 32 | a.ftLastWriteTime.dwLowDateTime;
    return 1;
}
static unsigned long long parse_u64(const char **q) {
    unsigned long long v = 0;
    while (**q == ' ') ++*q;
    while (**q >= '0' && **q <= '9') v = v * 10 + (unsigned)(*(*q)++ - '0');
    return v;
}
/* The cached hash of `name` for this size and time, if any. */
static int cached_hash(const buf_t *cache, const char *name, unsigned long long size, unsigned long long time, unsigned char out[32]) {
    unsigned n = str_len(name);
    for (unsigned at = 0; at < cache->n;) {
        const char *line = (const char *)cache->p + at;
        unsigned len = 0;
        while (at + len < cache->n && line[len] != '\n') ++len;
        at += len + 1;
        if (len <= n || memcmp(line, name, n) || line[n] != ' ') continue;
        const char *q = line + n;
        if (parse_u64(&q) != size || parse_u64(&q) != time) continue;
        while (*q == ' ') ++q;
        if (q + 64 > line + len) continue;
        int ok = 1;
        for (unsigned i = 0; i < 32 && ok; ++i) {
            int hi = hex_digit(q[i * 2]), lo = hex_digit(q[i * 2 + 1]);
            if (hi < 0 || lo < 0) ok = 0; else out[i] = (unsigned char)(hi << 4 | lo);
        }
        if (ok) return 1;
    }
    return 0;
}

static void hash_game(const WCHAR *game_dir, char *info, unsigned cap) {
    unsigned k = 0, t0 = GetTickCount(), reused = 0;
    info[0] = 0;
    WCHAR cache_path[700]; join(cache_path, 700, game_dir, "th175rec-hashes.txt");
    buf_t cache = { 0 }, fresh = { 0 };
    if (read_file(cache_path, &cache) != 1) cache.n = 0;
    for (unsigned i = 0; i < NGAME; ++i) {
        WCHAR p[700]; join(p, 700, game_dir, game_files[i]);
        unsigned long long size = 0, time = 0;
        int stamped = file_stamp(p, &size, &time);
        if (stamped && size < (1ull << 32) && cached_hash(&cache, game_files[i], size, time, local[i].sha)) {
            local[i].ok = 1; local[i].size = (unsigned)size; ++reused;
        } else local[i].ok = hash_file(p, &local[i].size, local[i].sha);
        if (!local[i].ok) { say("th175rec: %s not found\n", game_files[i]); continue; }
        if (stamped) {
            char hex[65], line[200]; hex_encode(hex, local[i].sha, 32);
            unsigned n = fmt(line, sizeof line, "%s %u%09u %u%09u %s\n", game_files[i],
                             (unsigned)(size / 1000000000u), (unsigned)(size % 1000000000u),
                             (unsigned)(time / 1000000000u), (unsigned)(time % 1000000000u), hex);
            b_raw(&fresh, line, n);
        }
        char hex[65]; hex_encode(hex, local[i].sha, 32);
        k += fmt(info + k, cap - k, "%s%s %u %s", k ? ";" : "", game_files[i], local[i].size, hex);
        say("th175rec: %s %u bytes sha256 %s\n", game_files[i], local[i].size, hex);
    }
    if (fresh.n && (fresh.n != cache.n || memcmp(fresh.p, cache.p, fresh.n))) write_file(cache_path, fresh.p, fresh.n);
    buf_free(&cache); buf_free(&fresh);
    say("th175rec: hashed the game in %u ms (%u of 3 from th175rec-hashes.txt)\n", GetTickCount() - t0, reused);
}

/* ---------------------------------------------------------------- playback checks */

static buf_t replay;

static int name_is(const unsigned char *p, unsigned n, const char *s) { return str_len(s) == n && !memcmp(p, s, n); }

/* Check the replay against this game and lay out its starting save in
 * sandbox. Returns NULL or the reason it cannot be played. */
static const char *prepare_playback(const WCHAR *path, const WCHAR *game_dir, const WCHAR *sandbox, char *detail, unsigned cap) {
    detail[0] = 0;
    int r = read_file(path, &replay);
    if (r != 1) return "cannot read the replay file";
    const char *why = replay_check(replay.p, replay.n);
    if (why) return why;
    rd_t file = { replay.p, replay.n, 12, 0 }, c;
    unsigned tag, frames = 0, pins = 0, flags = 0, have_game = 0, have_save = 0;
    while (replay_chunk(&file, &tag, &c)) {
        if (tag == T_INFO) {
            unsigned ver = r_u32(&c); pins = r_u32(&c); frames = r_u32(&c); flags = r_u32(&c);
            unsigned y = r_u16(&c), mo = r_u16(&c), d = r_u16(&c), h = r_u16(&c), mi = r_u16(&c), s = r_u16(&c);
            say("th175rec: replay recorded %u-%02u-%02u %02u:%02u:%02u by recorder %u, %u frames (%u:%02u), pins %x, flags %x\n",
                y, mo, d, h, mi, s, ver, frames, frames / 3600, frames / 60 % 60, pins, flags);
            if (flags & RF_PARTIAL) say("th175rec: the recording was cut short (the game did not exit normally)\n");
            if (flags & RF_STEAM) say("th175rec: recorded with Steam Input active; controller input through Steam is missing\n");
        } else if (tag == T_GAME) {
            unsigned n = r_u32(&c);
            have_game = 1;
            for (unsigned i = 0; i < n && !c.bad; ++i) {
                unsigned nl = r_u16(&c);
                const unsigned char *nm = r_take(&c, nl);
                unsigned size = r_u32(&c); r_u32(&c);
                const unsigned char *sha = r_take(&c, 32);
                if (c.bad) break;
                unsigned j = 0;
                while (j < NGAME && !name_is(nm, nl, game_files[j])) ++j;
                if (j == NGAME) continue;   /* a file this launcher does not know about */
                if (!local[j].ok) { fmt(detail, cap, "%s is missing here", game_files[j]); return "this game folder is incomplete"; }
                if (local[j].size != size || memcmp(local[j].sha, sha, 32)) {
                    fmt(detail, cap, "%s differs from the one the replay was recorded with", game_files[j]);
                    return "the replay was recorded with a different version of the game";
                }
            }
        } else if (tag == T_SAVE) {
            unsigned n = r_u32(&c);
            have_save = 1;
            CreateDirectoryW(sandbox, NULL);
            for (unsigned i = 0; i < n && !c.bad; ++i) {
                unsigned nl = r_u16(&c);
                const unsigned char *nm = r_take(&c, nl);
                unsigned size = r_u32(&c);
                const unsigned char *sha = r_take(&c, 32);
                unsigned embedded = r_u8(&c);
                const unsigned char *data = embedded && size != SAVE_ABSENT ? r_take(&c, size) : NULL;
                if (c.bad) break;
                const char *leaf = name_is(nm, nl, "save.dat") ? "save.dat" : name_is(nm, nl, "system.dat") ? "system.dat" : NULL;
                if (!leaf) return "the replay names an unexpected save file";
                WCHAR dst[700]; join(dst, 700, sandbox, leaf);
                DeleteFileW(dst);
                if (size == SAVE_ABSENT) { say("th175rec: start save %s: none\n", leaf); continue; }
                unsigned char h[32];
                if (embedded) {
                    sha256(data, size, h);
                    if (memcmp(h, sha, 32)) { fmt(detail, cap, "%s", leaf); return "the replay's embedded save is damaged"; }
                    if (!write_file(dst, data, size)) return "cannot write the playback save copy";
                } else {
                    /* Only a hash: the player's own save must be the same one. */
                    buf_t mine = { 0 };
                    WCHAR src[700]; join(src, 700, game_dir, leaf);
                    if (read_file(src, &mine) != 1) { fmt(detail, cap, "%s", leaf); return "the replay needs a save file this game folder does not have"; }
                    sha256(mine.p, mine.n, h);
                    int same = mine.n == size && !memcmp(h, sha, 32);
                    if (same && !write_file(dst, mine.p, mine.n)) same = 0;
                    buf_free(&mine);
                    if (!same) { fmt(detail, cap, "%s", leaf); return "the replay starts from a different save than this game folder's"; }
                }
                say("th175rec: start save %s: %u bytes\n", leaf, size);
            }
        }
        if (c.bad) return "the replay file is damaged";
    }
    if (!have_game) return "the replay has no game version";
    if (!have_save) return "the replay has no starting save";
    return NULL;
}

/* ---------------------------------------------------------------- status */

typedef struct { unsigned frames, replay_bytes, played, total, sync_checked, sync_bad, sync_frame; int have_replay, have_play; } status_t;

static void read_status(const WCHAR *log_dir, status_t *st) {
    memset(st, 0, sizeof *st);
    WCHAR p[700]; join(p, 700, log_dir, "status.txt");
    buf_t b = { 0 };
    if (read_file(p, &b) != 1) return;
    b.p[b.n] = 0;
    char *s = (char *)b.p;
    for (char *line = s; *line;) {
        char *end = line; while (*end && *end != '\n') ++end;
        unsigned v[3] = { 0, 0, 0 }, nv = 0;
        char *q = line; while (q < end && *q != ' ') ++q;
        unsigned klen = (unsigned)(q - line);
        while (q < end && nv < 3) {
            while (q < end && *q == ' ') ++q;
            if (q >= end || *q < '0' || *q > '9') break;
            while (q < end && *q >= '0' && *q <= '9') v[nv] = v[nv] * 10 + (unsigned)(*q++ - '0');
            ++nv;
        }
        if (klen == 6 && !memcmp(line, "frames", 6)) st->frames = v[0];
        else if (klen == 6 && !memcmp(line, "replay", 6)) { st->replay_bytes = v[0]; st->have_replay = 1; }
        else if (klen == 8 && !memcmp(line, "playback", 8)) { st->played = v[0]; st->total = v[1]; st->have_play = 1; }
        else if (klen == 4 && !memcmp(line, "sync", 4)) { st->sync_checked = v[0]; st->sync_bad = v[1]; st->sync_frame = v[2]; }
        line = *end ? end + 1 : end;
    }
    buf_free(&b);
}

/* ---------------------------------------------------------------- launch */

static unsigned image_base(PROCESS_INFORMATION *pi) {
    /* game.exe is DYNAMICBASE: on Windows it need not load at 0x400000. The
     * initial thread of a new process has the PEB in ebx; PEB+8 is the image base. */
    CONTEXT ctx; memset(&ctx, 0, sizeof ctx); ctx.ContextFlags = CONTEXT_INTEGER;
    unsigned base = 0; SIZE_T got = 0; unsigned char mz[2] = { 0, 0 };
    if (GetThreadContext(pi->hThread, &ctx) && ctx.Ebx &&
        ReadProcessMemory(pi->hProcess, (void *)(ctx.Ebx + 8), &base, 4, &got) && got == 4 &&
        ReadProcessMemory(pi->hProcess, (void *)base, mz, 2, &got) && mz[0] == 'M' && mz[1] == 'Z') return base;
    say("th175rec: PEB lookup failed, assuming 0x400000\n");
    return 0x400000;
}

static int launch(const WCHAR *game_exe, const WCHAR *game_dir, const WCHAR *dll, DWORD *exit_code) {
    WCHAR cmd[720]; WCHAR q[2] = { '"', 0 };
    WCHAR tmp[710]; wcopy(tmp, 710, q, game_exe); wcopy(cmd, 720, tmp, q);
    STARTUPINFOW si; memset(&si, 0, sizeof si); si.cb = sizeof si;
    PROCESS_INFORMATION pi;
    if (!CreateProcessW(game_exe, cmd, NULL, NULL, 0, CREATE_SUSPENDED, NULL, game_dir, &si, &pi)) {
        say("th175rec: CreateProcess failed %u\n", (unsigned)GetLastError()); return 11;
    }
    say("th175rec: game pid %u tid %u\n", (unsigned)pi.dwProcessId, (unsigned)pi.dwThreadId);

    unsigned base = image_base(&pi);
    unsigned char hdr[0x400]; SIZE_T got = 0;
    if (!ReadProcessMemory(pi.hProcess, (void *)base, hdr, sizeof hdr, &got) || hdr[0] != 'M' || hdr[1] != 'Z') {
        say("th175rec: cannot read the image at %x (read %u)\n", base, (unsigned)got);
        TerminateProcess(pi.hProcess, 1); return 12;
    }
    unsigned pe = *(unsigned *)(hdr + 0x3c);
    unsigned ep = base + *(unsigned *)(hdr + pe + 24 + 16);
    unsigned char orig[2], spin[2] = { 0xEB, 0xFE };
    DWORD oldprot;
    if (!ReadProcessMemory(pi.hProcess, (void *)ep, orig, 2, &got) ||
        !VirtualProtectEx(pi.hProcess, (void *)ep, 2, PAGE_EXECUTE_READWRITE, &oldprot) ||
        !WriteProcessMemory(pi.hProcess, (void *)ep, spin, 2, &got)) {
        say("th175rec: cannot park entry %x\n", ep);
        TerminateProcess(pi.hProcess, 1); return 13;
    }
    FlushInstructionCache(pi.hProcess, (void *)ep, 2);
    ResumeThread(pi.hThread);

    int parked = 0;
    for (int i = 0; i < 6000 && !parked; ++i) {
        Sleep(5);
        SuspendThread(pi.hThread);
        CONTEXT ctx; memset(&ctx, 0, sizeof ctx); ctx.ContextFlags = CONTEXT_CONTROL;
        if (GetThreadContext(pi.hThread, &ctx) && ctx.Eip == ep) parked = 1;
        else ResumeThread(pi.hThread);
    }
    if (!parked) { say("th175rec: entry %x never reached\n", ep); TerminateProcess(pi.hProcess, 1); return 14; }
    say("th175rec: image %x, parked at entry %x\n", base, ep);

    SIZE_T bytes = (wstr_len(dll) + 1) * 2;
    void *remote = VirtualAllocEx(pi.hProcess, NULL, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!remote || !WriteProcessMemory(pi.hProcess, remote, dll, bytes, &got)) {
        say("th175rec: remote alloc failed\n"); TerminateProcess(pi.hProcess, 1); return 15;
    }
    LPTHREAD_START_ROUTINE ll = (LPTHREAD_START_ROUTINE)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW");
    HANDLE th = CreateRemoteThread(pi.hProcess, NULL, 0, ll, remote, 0, NULL);
    if (!th || WaitForSingleObject(th, 60000) != 0) {
        say("th175rec: injection thread failed\n"); TerminateProcess(pi.hProcess, 1); return 16;
    }
    DWORD loaded = 0; GetExitCodeThread(th, &loaded); CloseHandle(th);
    if (!loaded) { say("th175rec: LoadLibraryW returned 0 (is th175rec.dll next to th175rec.exe?)\n"); TerminateProcess(pi.hProcess, 1); return 17; }
    say("th175rec: recorder loaded at %x\n", (unsigned)loaded);

    if (!WriteProcessMemory(pi.hProcess, (void *)ep, orig, 2, &got)) {
        say("th175rec: cannot restore entry\n"); TerminateProcess(pi.hProcess, 1); return 18;
    }
    VirtualProtectEx(pi.hProcess, (void *)ep, 2, oldprot, &oldprot);
    FlushInstructionCache(pi.hProcess, (void *)ep, 2);
    ResumeThread(pi.hThread);

    WaitForSingleObject(pi.hProcess, INFINITE);
    GetExitCodeProcess(pi.hProcess, exit_code);
    say("th175rec: game exited %x\n", (unsigned)*exit_code);
    return 0;
}

/* ---------------------------------------------------------------- main */

void __stdcall start(void) {
    split_args(GetCommandLineW());
    WCHAR exe_dir[600], game_dir[600], play[600], record[600], trace_dir[600], log_dir[600], input[600], pins_s[32];
    play[0] = record[0] = trace_dir[0] = log_dir[0] = input[0] = pins_s[0] = game_dir[0] = 0;
    unsigned frames = 0, speed = 1; int no_record = 0, steam = 0, bad = 0;

    DWORD n = GetModuleFileNameW(NULL, exe_dir, 560);
    while (n && exe_dir[n - 1] != '\\' && exe_dir[n - 1] != '/') --n;
    exe_dir[n] = 0;

    /* Environment mode (the interface of notes/21, used by run_recorder_windows.py):
     * no arguments and TH175REC_DIR already set. The TH175REC_* variables pass
     * through untouched; game.exe is taken from the current directory, logs go
     * to TH175REC_DIR, and nothing is hashed or recorded unless asked for there. */
    if (!argc && GetEnvironmentVariableW(L"TH175REC_DIR", log_dir, 600) && log_dir[0]) {
        WCHAR p[700], cwd_exe[] = { 'g', 'a', 'm', 'e', '.', 'e', 'x', 'e', 0 }, dll[700];
        batch = 1;
        join(p, 700, log_dir, "launcher.log");
        logfile = CreateFileW(p, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        say("th175rec: environment mode, logs in %S\n", log_dir);
        join(dll, 700, exe_dir, "th175rec.dll");
        WCHAR full[700], here[700];
        if (!full_path(cwd_exe, full, 700) || !full_path(L".", here, 700)) ExitProcess(10);
        DWORD code = 0;
        int err = launch(full, here, dll, &code);
        ExitProcess(err ? (UINT)err : code);
    }

    for (int i = 0; i < argc; ++i) {
        const WCHAR *a = argv[i], *v = i + 1 < argc ? argv[i + 1] : NULL;
        WCHAR *dst = NULL;
        if (warg_is(a, "--play")) dst = play;
        else if (warg_is(a, "--record")) dst = record;
        else if (warg_is(a, "--trace")) dst = trace_dir;
        else if (warg_is(a, "--log-dir")) dst = log_dir;
        else if (warg_is(a, "--input")) dst = input;
        else if (warg_is(a, "--game-dir")) dst = game_dir;
        else if (warg_is(a, "--frames") && v) { frames = wparse(v, 10); ++i; continue; }
        else if (warg_is(a, "--speed") && v) { speed = wparse(v, 10); ++i; continue; }
        else if (warg_is(a, "--pins") && v) { wcopy(pins_s, 32, v, NULL); ++i; continue; }
        else if (warg_is(a, "--no-record")) { no_record = 1; continue; }
        else if (warg_is(a, "--steam")) { steam = 1; continue; }
        else if (warg_is(a, "--batch")) { batch = 1; continue; }
        else if (warg_is(a, "--help") || warg_is(a, "-h") || warg_is(a, "/?")) { usage(); ExitProcess(0); }
        else if (a[0] == '-' && a[1] == '-') { say("th175rec: unknown option %S\n", a); bad = 1; continue; }
        else if (!play[0]) { if (!full_path(a, play, 600)) bad = 1; continue; }
        else { say("th175rec: unexpected argument %S\n", a); bad = 1; continue; }
        if (!v || !full_path(v, dst, 600)) { say("th175rec: %S needs a path\n", a); bad = 1; }
        ++i;
    }
    if (bad) { usage(); ExitProcess(2); }
    if (!game_dir[0]) wcopy(game_dir, 600, exe_dir, NULL);

    WCHAR game_exe[700], replays[700], sandbox[700], dll[700], p[700];
    join(game_exe, 700, game_dir, "game.exe");
    join(replays, 700, game_dir, "replays");
    join(sandbox, 700, replays, "playback");
    join(dll, 700, exe_dir, "th175rec.dll");
    if (!exists(game_exe)) { tell(MB_ICONERROR, "game.exe was not found. Put th175rec.exe and th175rec.dll in the game folder (next to game.exe)."); ExitProcess(3); }
    if (!exists(dll)) { tell(MB_ICONERROR, "th175rec.dll was not found next to th175rec.exe."); ExitProcess(3); }
    SetCurrentDirectoryW(game_dir);
    CreateDirectoryW(replays, NULL);
    if (trace_dir[0]) wcopy(log_dir, 600, trace_dir, NULL);
    if (!log_dir[0]) wcopy(log_dir, 600, replays, NULL);
    CreateDirectoryW(log_dir, NULL);
    join(p, 700, log_dir, "launcher.log");
    logfile = CreateFileW(p, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    join(p, 700, log_dir, "status.txt");
    DeleteFileW(p);

    static char game_info[1200];
    hash_game(game_dir, game_info, sizeof game_info);

    if (play[0]) {
        char detail[300];
        say("th175rec: playing %S\n", play);
        const char *why = prepare_playback(play, game_dir, sandbox, detail, sizeof detail);
        if (why) { tell(MB_ICONERROR, "Cannot play this replay: %s%s%s.", why, detail[0] ? ": " : "", detail); ExitProcess(4); }
        setenv_w("TH175REC_REPLAY", play);
        setenv_w("TH175REC_SAVEDIR", sandbox);
        if (!record[0]) no_record = 1;   /* watching does not record unless asked */
    } else {
        setenv_w("TH175REC_REPLAY", NULL);
        setenv_w("TH175REC_SAVEDIR", NULL);
    }
    if (!no_record) {
        if (!record[0]) {
            SYSTEMTIME t; GetLocalTime(&t);
            char leaf[64];
            fmt(leaf, sizeof leaf, "th175_%04u%02u%02u_%02u%02u%02u.th175r", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
            join(record, 600, replays, leaf);
        }
        setenv_w("TH175REC_RECORD", record);
        setenv_a("TH175REC_GAME", game_info);
        say("th175rec: recording to %S\n", record);
    } else setenv_w("TH175REC_RECORD", NULL);

    char num[32];
    setenv_w("TH175REC_DIR", log_dir);
    setenv_a("TH175REC_TRACE", trace_dir[0] ? "1" : "0");
    fmt(num, sizeof num, "%u", frames); setenv_a("TH175REC_FRAMES", num);
    fmt(num, sizeof num, "%u", speed ? speed : 1); setenv_a("TH175REC_SPEED", num);
    setenv_w("TH175REC_INPUT", input[0] ? input : NULL);
    setenv_w("TH175REC_PINS", pins_s[0] ? pins_s : NULL);
    setenv_w("TH175REC_SETTLE", NULL);
    setenv_a("TH175REC_NOSTEAM", steam ? "0" : "1");
    /* Keeps steam_api.dll from relaunching the game through Steam. */
    WCHAR appid[16];
    if (!GetEnvironmentVariableW(L"SteamAppId", appid, 16)) { setenv_a("SteamAppId", "1440500"); setenv_a("SteamGameId", "1440500"); }

    DWORD code = 0;
    int err = launch(game_exe, game_dir, dll, &code);
    if (err) { tell(MB_ICONERROR, "Could not start the game with the replay mod (error %u); see %S\\launcher.log.", (unsigned)err, log_dir); ExitProcess((UINT)err); }

    status_t st; read_status(log_dir, &st);
    if (st.have_play) {
        if (st.sync_bad)
            tell(MB_ICONWARNING, "Replay finished at frame %u of %u, but it went out of sync at frame %u: from there the game no longer follows the recording.",
                 st.played, st.total, st.sync_frame);
        else if (st.played < st.total)
            tell(MB_ICONINFORMATION, "Replay stopped at frame %u of %u (%u sync checks passed).", st.played, st.total, st.sync_checked);
        else
            say("th175rec: replay finished: %u frames, %u sync checks passed\n", st.played, st.sync_checked);
    }
    if (!no_record) {
        if (st.have_replay && st.replay_bytes) say("th175rec: replay saved: %S (%u frames, %u bytes)\n", record, st.frames, st.replay_bytes);
        else if (exists(record)) say("th175rec: replay saved at a checkpoint: %S\n", record);
        else tell(MB_ICONWARNING, "No replay was written; see %S\\recorder.log.", log_dir);
    }
    ExitProcess(code);
}
