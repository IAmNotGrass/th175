/* Freestanding helpers shared by the launcher and the recorder DLL. */
#pragma once
#include "win32.h"

int _fltused = 1;

void *memset(void *d, int c, unsigned n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
void *memcpy(void *d, const void *s, unsigned n) { unsigned char *p = d; const unsigned char *q = s; while (n--) *p++ = *q++; return d; }
int memcmp(const void *a, const void *b, unsigned n) {
    const unsigned char *p = a, *q = b;
    for (; n; --n, ++p, ++q) if (*p != *q) return *p - *q;
    return 0;
}

static unsigned str_len(const char *s) { unsigned n = 0; while (s[n]) ++n; return n; }
static unsigned wstr_len(const WCHAR *s) { unsigned n = 0; while (s[n]) ++n; return n; }
static int str_ieq(const char *a, const char *b) {
    for (;; ++a, ++b) {
        char x = *a, y = *b;
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y) return 0;
        if (!x) return 1;
    }
}
static int str_ieq_n(const char *a, const char *b, unsigned n) {
    for (unsigned i = 0; i < n; ++i) {
        char x = a[i], y = b[i];
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y) return 0;
    }
    return 1;
}
static int str_eq(const char *a, const char *b) { while (*a && *a == *b) ++a, ++b; return *a == *b; }

/* Tiny formatter: %s %d %u %x %08x %c %S(wide). Returns length written (without NUL). */
typedef struct { char *p; unsigned cap, n; } fmtbuf;
static void fb_put(fmtbuf *b, char c) { if (b->n + 1 < b->cap) b->p[b->n] = c; b->n++; }
static void fb_uint(fmtbuf *b, unsigned v, unsigned base, int width, char pad) {
    char t[16]; int k = 0;
    do { unsigned d = v % base; t[k++] = (char)(d < 10 ? '0' + d : 'a' + d - 10); v /= base; } while (v);
    while (k < width) t[k++] = pad;
    while (k) fb_put(b, t[--k]);
}
static unsigned vfmt(char *out, unsigned cap, const char *f, __builtin_va_list ap) {
    fmtbuf b = { out, cap, 0 };
    for (; *f; ++f) {
        if (*f != '%') { fb_put(&b, *f); continue; }
        ++f; int width = 0; char pad = ' ';
        if (*f == '0') { pad = '0'; ++f; }
        while (*f >= '0' && *f <= '9') width = width * 10 + (*f++ - '0');
        switch (*f) {
        case 's': { const char *s = __builtin_va_arg(ap, const char *); if (!s) s = "(null)"; while (*s) fb_put(&b, *s++); break; }
        case 'S': { const WCHAR *s = __builtin_va_arg(ap, const WCHAR *); while (s && *s) fb_put(&b, (char)(*s < 128 ? *s : '?')), ++s; break; }
        case 'd': { int v = __builtin_va_arg(ap, int); if (v < 0) { fb_put(&b, '-'); v = -v; } fb_uint(&b, (unsigned)v, 10, width, pad); break; }
        case 'u': fb_uint(&b, __builtin_va_arg(ap, unsigned), 10, width, pad); break;
        case 'x': fb_uint(&b, __builtin_va_arg(ap, unsigned), 16, width, pad); break;
        case 'c': fb_put(&b, (char)__builtin_va_arg(ap, int)); break;
        default: fb_put(&b, *f); break;
        }
    }
    if (cap) out[b.n < cap ? b.n : cap - 1] = 0;
    return b.n < cap ? b.n : cap - 1;
}
static unsigned fmt(char *out, unsigned cap, const char *f, ...) {
    __builtin_va_list ap; __builtin_va_start(ap, f);
    unsigned n = vfmt(out, cap, f, ap);
    __builtin_va_end(ap);
    return n;
}
