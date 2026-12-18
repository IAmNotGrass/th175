/* Optional frame-exact screenshots of the original (TH175REC_CAPTURE).
 *
 * graphics_dx11.avs creates its device and swap chain with
 * D3D11CreateDeviceAndSwapChain. The wrapper patches the swap chain's Present
 * (vtable slot 8); when the recorder's frame number is in the requested set,
 * the back buffer is copied to a staging texture before it is presented and
 * written to frame-NNNNNN.cap in the run folder:
 *   "THCAP001", frame, width, height, DXGI format, row bytes, then the rows
 *   top to bottom as the texture stores them (4 bytes per pixel).
 * TH175REC_CAPTURE is a comma list of frames or ranges "a-b" or "a-b/step".
 * The game does not present every recorder frame (it skips drawing when it
 * falls behind), so each requested frame is captured at the first Present at
 * or after it; the file name is the frame actually presented.
 *
 * TH175REC_CAPTURE_DRAWS=F[,F2...] (up to 16 frames, ascending) captures
 * one whole pass draw by draw for each of them: at the first
 * Present at or after frame F the next pass is armed, and after each Draw or
 * DrawIndexed of the immediate context (vtable 13 and 12) the render target
 * bound at that moment (OMGetRenderTargets, 89) is written to
 * draw-FFFFFF-NNNN.cap (NNNN = the draw's index in the pass); at the pass's own
 * Present the back buffer goes to draw-FFFFFF-final.cap. recorder.log lists
 * each draw: index, target size and format, vertex or index count. The host's
 * `--trace-frame` gives the same per-command pictures (notes/28).
 * Next to each picture, draw-FFFFFF-NNNN.geo holds what the draw read:
 *   "THGEO001", then u32 kind (0 Draw, 1 DrawIndexed), count, start, base
 *   vertex, vertex stride, vertex offset, index format (DXGI), index offset,
 *   sampler 0 filter, address U, address V, then the viewport (6 floats), then
 *   sections {u32 tag, u32 bytes, data}: 'IDX ' the indices drawn, 'VTX ' u32
 *   first vertex then the vertices from the smallest to the largest one used,
 *   'VSC0' and 'PSC0' constant buffer 0 of the vertex and pixel shader,
 *   'PSID' u32 the pixel shader (ps-NNN.dxbc / .asm, below; ~0 unknown),
 *   'SMP0' / 'SMP1' sampler 0 / 1 (D3D11_SAMPLER_DESC as 13 u32) when bound.
 * recorder.log notes input textures with more than one mip level or slice;
 * the .cap holds mip 0 and -tK-mMM.cap each further level.
 * The pixel shader's textures 0 and 1 go to draw-FFFFFF-NNNN-t0.cap / -t1.cap.
 * Everything here only reads; a failed capture is logged and skipped.
 *
 * A faster playback (--speed) makes the engine skip drawing, so the recorder
 * plays at 1x from CAPTURE_LEAD frames before each requested frame until it is
 * captured (capture_near), and at the requested speed in between. */
typedef struct { DWORD a; WORD b, c; BYTE d[8]; } capture_guid;
typedef struct {
    UINT Width, Height, MipLevels, ArraySize, Format, SampleCount, SampleQuality, Usage, BindFlags, CPUAccessFlags, MiscFlags;
} capture_tex_desc;
typedef struct { void *pData; UINT RowPitch, DepthPitch; } capture_mapped;
typedef long (WINAPI *capture_present_fn)(void *, UINT, UINT);

enum { CAPTURE_RANGES = 256 };
static struct { unsigned from, to, step; } capture_ranges[CAPTURE_RANGES];
static unsigned capture_count, capture_written, capture_failed, capture_last;
static capture_present_fn capture_present_real;
static const capture_guid IID_Texture2D = {0x6f15aaf2, 0xd208, 0x4e89, {0x9a, 0xb4, 0x48, 0x95, 0x35, 0xd3, 0x4f, 0x9c}};

#define COM(obj, slot, type) ((type)((*(void ***)(obj))[slot]))
#define COM_RELEASE(obj) do { if (obj) COM(obj, 2, unsigned long (WINAPI *)(void *))(obj); } while (0)

static void capture_parse(const char *s) {
    while (*s && capture_count < CAPTURE_RANGES) {
        unsigned a = 0, b, step = 1;
        while (*s >= '0' && *s <= '9') a = a * 10 + (unsigned)(*s++ - '0');
        b = a;
        if (*s == '-') { ++s; b = 0; while (*s >= '0' && *s <= '9') b = b * 10 + (unsigned)(*s++ - '0'); }
        if (*s == '/') { ++s; step = 0; while (*s >= '0' && *s <= '9') step = step * 10 + (unsigned)(*s++ - '0'); }
        if (a && b >= a && step) {
            capture_ranges[capture_count].from = a; capture_ranges[capture_count].to = b;
            capture_ranges[capture_count].step = step; ++capture_count;
        }
        while (*s && *s != ',') ++s;
        if (*s == ',') ++s;
    }
}

/* The smallest requested frame greater than `after`, or 0 when none is left. */
static unsigned capture_next_after(unsigned after) {
    unsigned best = 0;
    for (unsigned i = 0; i < capture_count; ++i) {
        unsigned from = capture_ranges[i].from, to = capture_ranges[i].to, step = capture_ranges[i].step, f;
        if (after < from) f = from;
        else { f = from + ((after - from) / step + 1) * step; if (f > to || f < from) continue; }
        if (!best || f < best) best = f;
    }
    return best;
}
static unsigned capture_pending = ~0u;   /* next requested frame; ~0 until first computed */
static int capture_wanted(unsigned f) {
    if (capture_pending == ~0u) capture_pending = capture_next_after(0);
    if (!capture_pending || f < capture_pending) return 0;
    capture_pending = capture_next_after(f);
    return 1;
}

static void capture_write_named(const WCHAR *leaf, unsigned f, const capture_tex_desc *desc, const capture_mapped *m) {
    HANDLE h = open_out(leaf);
    if (h == INVALID_HANDLE_VALUE) { ++capture_failed; return; }
    unsigned head[7] = {0, 0, f, desc->Width, desc->Height, desc->Format, desc->Width * 4};
    memcpy(head, "THCAP001", 8);
    DWORD w;
    int ok = WriteFile(h, head, sizeof head, &w, NULL) && w == sizeof head;
    for (UINT y = 0; ok && y < desc->Height; ++y)
        ok = WriteFile(h, (const BYTE *)m->pData + (SIZE_T)y * m->RowPitch, desc->Width * 4, &w, NULL) && w == desc->Width * 4;
    CloseHandle(h);
    if (ok) ++capture_written; else ++capture_failed;
}
static void capture_write(unsigned f, const capture_tex_desc *desc, const capture_mapped *m) {
    WCHAR leaf[24] = {'f', 'r', 'a', 'm', 'e', '-'};
    for (int i = 11, v = (int)f; i >= 6; --i, v /= 10) leaf[i] = (WCHAR)('0' + v % 10);
    leaf[12] = '.'; leaf[13] = 'c'; leaf[14] = 'a'; leaf[15] = 'p'; leaf[16] = 0;
    capture_write_named(leaf, f, desc, m);
}
/* draw-FFFFFF-NNNN.cap, or draw-FFFFFF-final.cap for index ~0. */
static void capture_draw_leaf(WCHAR *leaf, unsigned f, unsigned index) {
    const char *head = "draw-";
    int k = 0;
    while (head[k]) { leaf[k] = (WCHAR)head[k]; ++k; }
    for (int i = k + 5, v = (int)f; i >= k; --i, v /= 10) leaf[i] = (WCHAR)('0' + v % 10);
    k += 6; leaf[k++] = '-';
    if (index == ~0u) { const char *t = "final"; while (*t) leaf[k++] = (WCHAR)*t++; }
    else { for (int i = k + 3, v = (int)index; i >= k; --i, v /= 10) leaf[i] = (WCHAR)('0' + v % 10); k += 4; }
    leaf[k++] = '.'; leaf[k++] = 'c'; leaf[k++] = 'a'; leaf[k++] = 'p'; leaf[k] = 0;
}

static int capture_texture_mip(void *tex, const WCHAR *leaf, unsigned f, capture_tex_desc *out_desc, UINT mip);
/* Copy a 2D texture (resolving a multisampled one) to staging and write it.
 * `leaf` NULL: frame-FFFFFF.cap. Returns 1 if written. */
static int capture_texture(void *tex, const WCHAR *leaf, unsigned f, capture_tex_desc *out_desc) {
    return capture_texture_mip(tex, leaf, f, out_desc, 0);
}
/* Mip level `mip` of a single-sample texture (the .cap header gives that level's size). */
static int capture_texture_mip(void *tex, const WCHAR *leaf, unsigned f, capture_tex_desc *out_desc, UINT mip) {
    void *dev = NULL, *ctx = NULL, *resolved = NULL, *staging = NULL;
    capture_tex_desc desc;
    int written = 0;
    COM(tex, 10, void (WINAPI *)(void *, capture_tex_desc *))(tex, &desc);
    if (out_desc) *out_desc = desc;
    COM(tex, 3, void (WINAPI *)(void *, void **))(tex, &dev);
    if (!dev) goto done;
    COM(dev, 40, void (WINAPI *)(void *, void **))(dev, &ctx);
    if (!ctx) goto done;
    void *source = tex;
    if (desc.SampleCount > 1) {
        /* A multisampled target is resolved into a plain texture first. */
        capture_tex_desc plain = desc;
        plain.SampleCount = 1; plain.SampleQuality = 0; plain.Usage = 0; plain.BindFlags = 0; plain.CPUAccessFlags = 0; plain.MiscFlags = 0;
        if (COM(dev, 5, long (WINAPI *)(void *, const capture_tex_desc *, const void *, void **))(dev, &plain, NULL, &resolved) < 0) goto done;
        COM(ctx, 57, void (WINAPI *)(void *, void *, UINT, void *, UINT, UINT))(ctx, resolved, 0, tex, 0, desc.Format);
        source = resolved;
    }
    if (mip) {
        if (desc.SampleCount > 1 || mip >= desc.MipLevels) goto done;
        desc.Width = desc.Width >> mip ? desc.Width >> mip : 1;
        desc.Height = desc.Height >> mip ? desc.Height >> mip : 1;
    }
    capture_tex_desc stage = desc;
    stage.MipLevels = 1; stage.ArraySize = 1; stage.SampleCount = 1; stage.SampleQuality = 0;
    stage.Usage = 3; /* D3D11_USAGE_STAGING */ stage.BindFlags = 0; stage.CPUAccessFlags = 0x20000; /* READ */ stage.MiscFlags = 0;
    if (COM(dev, 5, long (WINAPI *)(void *, const capture_tex_desc *, const void *, void **))(dev, &stage, NULL, &staging) < 0) goto done;
    /* Mip 0 of the first array slice: CopyResource needs the same mip and array
     * count on both sides and silently copies nothing otherwise. */
    COM(ctx, 46, void (WINAPI *)(void *, void *, UINT, UINT, UINT, UINT, void *, UINT, const void *))(ctx, staging, 0, 0, 0, 0, source, mip, NULL);
    capture_mapped m;
    if (COM(ctx, 14, long (WINAPI *)(void *, void *, UINT, UINT, UINT, capture_mapped *))(ctx, staging, 0, 1 /* READ */, 0, &m) < 0) goto done;
    if (leaf) capture_write_named(leaf, f, &desc, &m); else capture_write(f, &desc, &m);
    COM(ctx, 15, void (WINAPI *)(void *, void *, UINT))(ctx, staging, 0);
    written = 1;
done:
    COM_RELEASE(staging); COM_RELEASE(resolved); COM_RELEASE(ctx); COM_RELEASE(dev);
    return written;
}

static void capture_back_buffer(void *chain, unsigned f) {
    void *tex = NULL;
    capture_tex_desc desc;
    if (COM(chain, 9, long (WINAPI *)(void *, UINT, const capture_guid *, void **))(chain, 0, &IID_Texture2D, &tex) < 0 || !tex
        || !capture_texture(tex, NULL, f, &desc)) {
        ++capture_failed;
        logm("capture: frame %u failed\n", f, 0, 0, 0);
    } else if (capture_written == 1) logm("capture: back buffer %ux%u format %u samples %u\n", desc.Width, desc.Height, desc.Format, desc.SampleCount);
    COM_RELEASE(tex);
}

/* ---- pixel shaders (with TH175REC_CAPTURE_DRAWS): ID3D11Device::CreatePixelShader
 * (vtable 15) is wrapped; every shader the game creates is written as ps-NNN.dxbc
 * and, through the D3DDisassemble of the d3dcompiler the process uses, ps-NNN.asm.
 * Each draw's .geo then names its pixel shader ('PSID'). */
enum { PS_MAX = 512 };
static void *ps_objects[PS_MAX];
static unsigned ps_count;
typedef long (WINAPI *create_ps_fn)(void *, const void *, SIZE_T, void *, void **);
static create_ps_fn create_ps_real;
static void ps_leaf(WCHAR *leaf, unsigned n, const char *ext) {
    int k = 0;
    leaf[k++] = 'p'; leaf[k++] = 's'; leaf[k++] = '-';
    for (int i = k + 2, v = (int)n; i >= k; --i, v /= 10) leaf[i] = (WCHAR)('0' + v % 10);
    k += 3; leaf[k++] = '.';
    while (*ext) leaf[k++] = (WCHAR)*ext++;
    leaf[k] = 0;
}
static void ps_dump(unsigned n, const void *code, SIZE_T size) {
    WCHAR leaf[24];
    DWORD w;
    ps_leaf(leaf, n, "dxbc");
    HANDLE h = open_out(leaf);
    if (h != INVALID_HANDLE_VALUE) { WriteFile(h, code, (DWORD)size, &w, NULL); CloseHandle(h); }
    HMODULE c = GetModuleHandleA("d3dcompiler_47.dll");
    if (!c) c = GetModuleHandleA("d3dcompiler_43.dll");
    if (!c) c = LoadLibraryA("d3dcompiler_47.dll");   /* graphics_dx11 compiles through d3dx11_43 */
    typedef long (WINAPI *disasm_fn)(const void *, SIZE_T, UINT, const char *, void **);
    disasm_fn disasm = c ? (disasm_fn)(void *)GetProcAddress(c, "D3DDisassemble") : NULL;
    void *blob = NULL;
    long hr = disasm ? disasm(code, size, 0, NULL, &blob) : -1;
    if (n == 0) logm("pixel shaders: d3dcompiler %x, D3DDisassemble %x, result %x\n", (unsigned)(size_t)c, (unsigned)(size_t)disasm, (unsigned)hr, 0);
    if (hr >= 0 && blob) {
        const void *text = COM(blob, 3, const void *(WINAPI *)(void *))(blob);
        SIZE_T bytes = COM(blob, 4, SIZE_T (WINAPI *)(void *))(blob);
        ps_leaf(leaf, n, "asm");
        h = open_out(leaf);
        if (h != INVALID_HANDLE_VALUE) { WriteFile(h, text, (DWORD)bytes, &w, NULL); CloseHandle(h); }
        COM_RELEASE(blob);
    }
}
static long WINAPI create_ps_hook(void *dev, const void *code, SIZE_T size, void *linkage, void **out) {
    long r = create_ps_real(dev, code, size, linkage, out);
    if (r >= 0 && out && *out && ps_count < PS_MAX) {
        ps_objects[ps_count] = *out;
        ps_dump(ps_count, code, size);
        logm("pixel shader %u: %u bytes\n", ps_count, (unsigned)size, 0, 0);
        ++ps_count;
    }
    return r;
}
static unsigned ps_index(void *shader) {
    for (unsigned i = ps_count; i-- > 0;) if (ps_objects[i] == shader) return i;
    return ~0u;
}

/* ---- one pass, draw by draw (TH175REC_CAPTURE_DRAWS) */
typedef struct { UINT ByteWidth, Usage, BindFlags, CPUAccessFlags, MiscFlags, StructureByteStride; } capture_buf_desc;
typedef struct { void *buf, *staging; capture_mapped m; UINT size; } capture_buf_copy;
/* Copy a buffer to a staging buffer and map it (m.pData NULL on failure). */
static void capture_buffer(void *dev, void *ctx, void *buf, capture_buf_copy *c) {
    capture_buf_desc d;
    c->buf = buf; c->staging = NULL; c->m.pData = NULL; c->size = 0;
    if (!buf) return;
    COM(buf, 10, void (WINAPI *)(void *, capture_buf_desc *))(buf, &d);
    c->size = d.ByteWidth;
    d.Usage = 3; d.BindFlags = 0; d.CPUAccessFlags = 0x20000; d.MiscFlags = 0; d.StructureByteStride = 0;
    if (COM(dev, 3, long (WINAPI *)(void *, const capture_buf_desc *, const void *, void **))(dev, &d, NULL, &c->staging) < 0) { c->staging = NULL; return; }
    COM(ctx, 47, void (WINAPI *)(void *, void *, void *))(ctx, c->staging, buf);
    if (COM(ctx, 14, long (WINAPI *)(void *, void *, UINT, UINT, UINT, capture_mapped *))(ctx, c->staging, 0, 1, 0, &c->m) < 0) c->m.pData = NULL;
}
static void capture_buffer_done(void *ctx, capture_buf_copy *c) {
    if (c->m.pData) COM(ctx, 15, void (WINAPI *)(void *, void *, UINT))(ctx, c->staging, 0);
    COM_RELEASE(c->staging); COM_RELEASE(c->buf);
}
static void geo_section(HANDLE h, const char *tag, const void *data, UINT bytes, const UINT *prefix) {
    DWORD w; UINT head[2];
    memcpy(head, tag, 4); head[1] = bytes + (prefix ? 4 : 0);
    WriteFile(h, head, 8, &w, NULL);
    if (prefix) WriteFile(h, prefix, 4, &w, NULL);
    if (bytes) WriteFile(h, data, bytes, &w, NULL);
}
static void capture_geometry(void *ctx, unsigned f, unsigned index, int indexed, UINT count, UINT start, int base) {
    void *dev = NULL, *vb = NULL, *ib = NULL, *vsc = NULL, *psc = NULL, *sampler = NULL;
    UINT stride = 0, voff = 0, ifmt = 0, ioff = 0, nvp = 1;
    float vp[6] = {0};
    UINT sdesc[13] = {0};   /* D3D11_SAMPLER_DESC: Filter, AddressU, AddressV, ... */
    COM(ctx, 3, void (WINAPI *)(void *, void **))(ctx, &dev);
    if (!dev) return;
    COM(ctx, 79, void (WINAPI *)(void *, UINT, UINT, void **, UINT *, UINT *))(ctx, 0, 1, &vb, &stride, &voff);
    COM(ctx, 80, void (WINAPI *)(void *, void **, UINT *, UINT *))(ctx, &ib, &ifmt, &ioff);
    COM(ctx, 72, void (WINAPI *)(void *, UINT, UINT, void **))(ctx, 0, 1, &vsc);
    COM(ctx, 77, void (WINAPI *)(void *, UINT, UINT, void **))(ctx, 0, 1, &psc);
    void *samplers[2] = {NULL, NULL};
    UINT sdesc1[13] = {0};
    COM(ctx, 75, void (WINAPI *)(void *, UINT, UINT, void **))(ctx, 0, 2, samplers);
    sampler = samplers[0];
    COM(ctx, 95, void (WINAPI *)(void *, UINT *, float *))(ctx, &nvp, vp);
    if (sampler) COM(sampler, 7, void (WINAPI *)(void *, UINT *))(sampler, sdesc);
    if (samplers[1]) COM(samplers[1], 7, void (WINAPI *)(void *, UINT *))(samplers[1], sdesc1);
    COM_RELEASE(sampler); COM_RELEASE(samplers[1]);
    capture_buf_copy cv, ci, cvs, cps;
    capture_buffer(dev, ctx, vb, &cv);
    capture_buffer(dev, ctx, indexed ? ib : NULL, &ci);
    if (!indexed) COM_RELEASE(ib);
    capture_buffer(dev, ctx, vsc, &cvs);
    capture_buffer(dev, ctx, psc, &cps);
    WCHAR leaf[40];
    capture_draw_leaf(leaf, f, index);
    for (int k = 0; leaf[k]; ++k) if (leaf[k] == '.') { leaf[k + 1] = 'g'; leaf[k + 2] = 'e'; leaf[k + 3] = 'o'; }
    HANDLE h = open_out(leaf);
    if (h != INVALID_HANDLE_VALUE) {
        UINT head[14] = {0, 0, (UINT)indexed, count, start, (UINT)base, stride, voff, ifmt, ioff, sdesc[0], sdesc[1], sdesc[2], 0};
        DWORD w;
        memcpy(head, "THGEO001", 8);
        WriteFile(h, head, 13 * 4, &w, NULL);
        WriteFile(h, vp, sizeof vp, &w, NULL);
        UINT vmin = start, vmax = start + count - 1;
        if (indexed) {
            UINT isize = ifmt == 57 ? 2 : 4;
            const unsigned char *idx = ci.m.pData ? (const unsigned char *)ci.m.pData + ioff + start * isize : NULL;
            if (idx && ioff + (start + count) * isize <= ci.size) {
                vmin = ~0u; vmax = 0;
                for (UINT k = 0; k < count; ++k) {
                    UINT v = isize == 2 ? ((const unsigned short *)idx)[k] : ((const UINT *)idx)[k];
                    if (v < vmin) vmin = v;
                    if (v > vmax) vmax = v;
                }
                geo_section(h, "IDX ", idx, count * isize, NULL);
                vmin += (UINT)base; vmax += (UINT)base;
            } else geo_section(h, "IDX ", NULL, 0, NULL);
        }
        if (cv.m.pData && stride && voff + (vmax + 1) * stride <= cv.size)
            geo_section(h, "VTX ", (const unsigned char *)cv.m.pData + voff + vmin * stride, (vmax - vmin + 1) * stride, &vmin);
        if (cvs.m.pData) geo_section(h, "VSC0", cvs.m.pData, cvs.size, NULL);
        if (cps.m.pData) geo_section(h, "PSC0", cps.m.pData, cps.size, NULL);
        {
            void *ps = NULL;
            COM(ctx, 74, void (WINAPI *)(void *, void **, void **, UINT *))(ctx, &ps, NULL, NULL);
            UINT id = ps ? ps_index(ps) : ~0u;
            COM_RELEASE(ps);
            geo_section(h, "PSID", &id, 4, NULL);
        }
        if (sdesc[0] || sdesc[1]) geo_section(h, "SMP0", sdesc, sizeof sdesc, NULL);
        if (sdesc1[0] || sdesc1[1]) geo_section(h, "SMP1", sdesc1, sizeof sdesc1, NULL);
        CloseHandle(h);
    }
    /* The pixel shader's first two textures, as they are when the draw reads them. */
    void *views[2] = {NULL, NULL};
    COM(ctx, 73, void (WINAPI *)(void *, UINT, UINT, void **))(ctx, 0, 2, views);
    for (int k = 0; k < 2; ++k) {
        void *res = NULL;
        if (views[k]) COM(views[k], 7, void (WINAPI *)(void *, void **))(views[k], &res);
        if (res) {
            WCHAR tleaf[48];
            int n = 0;
            capture_draw_leaf(tleaf, f, index);
            while (tleaf[n] && tleaf[n] != '.') ++n;
            tleaf[n++] = '-'; tleaf[n++] = 't'; tleaf[n++] = (WCHAR)('0' + k);
            tleaf[n++] = '.'; tleaf[n++] = 'c'; tleaf[n++] = 'a'; tleaf[n++] = 'p'; tleaf[n] = 0;
            capture_tex_desc td;
            capture_texture(res, tleaf, f, &td);
            if (td.MipLevels != 1 || td.ArraySize != 1)
                logm("draw %u: texture %u has %u mip levels", index, (unsigned)k, td.MipLevels, 0), logm(", %u array slices\n", td.ArraySize, 0, 0, 0);
            /* Every further mip level as -tK-mMM.cap. */
            for (UINT m = 1; m < td.MipLevels && m < 16; ++m) {
                WCHAR mleaf[56];
                int n = 0;
                while (tleaf[n] && tleaf[n] != '.') { mleaf[n] = tleaf[n]; ++n; }
                mleaf[n++] = '-'; mleaf[n++] = 'm'; mleaf[n++] = (WCHAR)('0' + m / 10); mleaf[n++] = (WCHAR)('0' + m % 10);
                mleaf[n++] = '.'; mleaf[n++] = 'c'; mleaf[n++] = 'a'; mleaf[n++] = 'p'; mleaf[n] = 0;
                capture_texture_mip(res, mleaf, f, NULL, m);
            }
        }
        COM_RELEASE(res); COM_RELEASE(views[k]);
    }
    capture_buffer_done(ctx, &cv); capture_buffer_done(ctx, &ci); capture_buffer_done(ctx, &cvs); capture_buffer_done(ctx, &cps);
    COM_RELEASE(dev);
}
static unsigned draw_capture_frame, draw_pass_frame, draw_index, draw_state;   /* state: 0 waiting, 1 armed, 2 done */
enum { DRAW_FRAMES = 16, CAPTURE_LEAD = 120 };
static unsigned draw_frames[DRAW_FRAMES], draw_frame_count, draw_frame_next;
static void draw_frames_parse(const char *s) {
    while (*s && draw_frame_count < DRAW_FRAMES) {
        unsigned v = 0;
        while (*s >= '0' && *s <= '9') v = v * 10 + (unsigned)(*s++ - '0');
        if (v && (!draw_frame_count || v > draw_frames[draw_frame_count - 1])) draw_frames[draw_frame_count++] = v;
        while (*s && *s != ',') ++s;
        if (*s == ',') ++s;
    }
    draw_capture_frame = draw_frame_count ? draw_frames[0] : 0;
}
/* 1 while frame f must play at 1x: a requested capture is at most CAPTURE_LEAD
 * frames ahead or still waiting for its Present, or a pass is being captured. */
static int capture_near(unsigned f) {
    if (draw_capture_frame && draw_state != 2 && f + CAPTURE_LEAD >= draw_capture_frame) return 1;
    if (capture_count) {
        unsigned p = capture_pending == ~0u ? capture_next_after(0) : capture_pending;
        if (p && f + CAPTURE_LEAD >= p) return 1;
    }
    return 0;
}
typedef void (WINAPI *draw_fn)(void *, UINT, UINT);
typedef void (WINAPI *draw_indexed_fn)(void *, UINT, UINT, int);
static draw_fn draw_real;
static draw_indexed_fn draw_indexed_real;
static void draw_capture_after(void *ctx, int indexed, UINT count, UINT start, int base) {
    capture_geometry(ctx, draw_pass_frame, draw_index, indexed, count, start, base);
    void *rtv = NULL, *tex = NULL;
    COM(ctx, 89, void (WINAPI *)(void *, UINT, void **, void **))(ctx, 1, &rtv, NULL);
    if (rtv) COM(rtv, 7, void (WINAPI *)(void *, void **))(rtv, &tex);
    capture_tex_desc desc = {0};
    WCHAR leaf[40];
    capture_draw_leaf(leaf, draw_pass_frame, draw_index);
    int ok = tex && capture_texture(tex, leaf, draw_pass_frame, &desc);
    logm("draw %u: target %ux%u format %u", draw_index, desc.Width, desc.Height, desc.Format);
    logm(" count %u\n", count, 0, 0, 0);
    if (!ok) ++capture_failed;
    ++draw_index;
    COM_RELEASE(tex); COM_RELEASE(rtv);
}
static void WINAPI draw_hook(void *ctx, UINT count, UINT start) {
    draw_real(ctx, count, start);
    if (draw_state == 1) draw_capture_after(ctx, 0, count, start, 0);
}
static void WINAPI draw_indexed_hook(void *ctx, UINT count, UINT start, int base) {
    draw_indexed_real(ctx, count, start, base);
    if (draw_state == 1) draw_capture_after(ctx, 1, count, start, base);
}

/* ---- per-frame hashes (TH175REC_FRAME_HASHES, with the render sync): each presented
 * back buffer, as frame-hashes.txt lines "<frame> <hash>": the logic frame whose
 * commands the pass drew, and MurmurHash3 x86_32 with seeds 0 and 0x9747b28c (16 hex
 * digits) over one u32 R | G << 8 | B << 16 per pixel, rows top to bottom. The host's
 * --frame-hashes writes the same (tools/frame_hashes.py compares them). */
static HANDLE hash_out = INVALID_HANDLE_VALUE;
static void *hash_staging;
static capture_tex_desc hash_desc;
static unsigned hash_written, hash_failed;
/* Reading mapped staging memory byte by byte runs at tens of MB/s when the driver
 * maps it write-combined; 16-byte streaming loads (SSE4.1 MOVNTDQA) read it at GB/s. */
typedef long long hash_v2di __attribute__((vector_size(16)));
__attribute__((target("sse4.1"))) static void copy_mapped(BYTE *dst, const BYTE *src, SIZE_T n) {
    SIZE_T i = 0;
    if (!((SIZE_T)src & 15))
        for (; i + 16 <= n; i += 16) {
            hash_v2di v = __builtin_nontemporal_load((const hash_v2di *)(src + i));
            __builtin_memcpy(dst + i, &v, 16);
        }
    for (; i < n; ++i) dst[i] = src[i];
}
static unsigned rotl32(unsigned x, int r) { return (x << r) | (x >> (32 - r)); }
static unsigned fmix32(unsigned h) { h ^= h >> 16; h *= 0x85ebca6bu; h ^= h >> 13; h *= 0xc2b2ae35u; h ^= h >> 16; return h; }
static void hash_back_buffer(void *chain, unsigned f) {
    void *tex = NULL, *dev = NULL, *ctx = NULL;
    capture_tex_desc desc;
    capture_mapped m;
    int ok = 0;
    if (COM(chain, 9, long (WINAPI *)(void *, UINT, const capture_guid *, void **))(chain, 0, &IID_Texture2D, &tex) < 0 || !tex) goto done;
    COM(tex, 10, void (WINAPI *)(void *, capture_tex_desc *))(tex, &desc);
    COM(tex, 3, void (WINAPI *)(void *, void **))(tex, &dev);
    if (!dev || desc.SampleCount > 1 || (desc.Format != 28 && desc.Format != 87)) goto done;   /* R8G8B8A8 / B8G8R8A8 UNORM */
    COM(dev, 40, void (WINAPI *)(void *, void **))(dev, &ctx);
    if (!ctx) goto done;
    if (hash_staging && (hash_desc.Width != desc.Width || hash_desc.Height != desc.Height || hash_desc.Format != desc.Format)) { COM_RELEASE(hash_staging); hash_staging = NULL; }
    if (!hash_staging) {
        capture_tex_desc stage = desc;
        stage.MipLevels = 1; stage.ArraySize = 1; stage.SampleCount = 1; stage.SampleQuality = 0;
        stage.Usage = 3; stage.BindFlags = 0; stage.CPUAccessFlags = 0x20000; stage.MiscFlags = 0;
        if (COM(dev, 5, long (WINAPI *)(void *, const capture_tex_desc *, const void *, void **))(dev, &stage, NULL, &hash_staging) < 0) { hash_staging = NULL; goto done; }
        hash_desc = desc;
    }
    COM(ctx, 47, void (WINAPI *)(void *, void *, void *))(ctx, hash_staging, tex);   /* CopyResource */
    if (COM(ctx, 14, long (WINAPI *)(void *, void *, UINT, UINT, UINT, capture_mapped *))(ctx, hash_staging, 0, 1, 0, &m) < 0) goto done;
    {
        /* Mapped staging memory may be uncached: copy it out in rows first. */
        SIZE_T row_bytes = (SIZE_T)desc.Width * 4, need = row_bytes * desc.Height;
        static BYTE *pixels; static SIZE_T pixels_cap;
        if (pixels_cap < need) {
            if (pixels) VirtualFree(pixels, 0, MEM_RELEASE);
            pixels = VirtualAlloc(NULL, need, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
            pixels_cap = pixels ? need : 0;
        }
        if (!pixels) { COM(ctx, 15, void (WINAPI *)(void *, void *, UINT))(ctx, hash_staging, 0); goto done; }
        for (UINT y = 0; y < desc.Height; ++y) copy_mapped(pixels + y * row_bytes, (const BYTE *)m.pData + (SIZE_T)y * m.RowPitch, row_bytes);
        COM(ctx, 15, void (WINAPI *)(void *, void *, UINT))(ctx, hash_staging, 0);
        unsigned h1 = 0, h2 = 0x9747b28cu, len = 0;
        int bgr = desc.Format == 87;
        for (UINT y = 0; y < desc.Height; ++y) {
            const BYTE *row = pixels + y * row_bytes;
            for (UINT x = 0; x < desc.Width; ++x, row += 4) {
                unsigned k = bgr ? (unsigned)row[2] | (unsigned)row[1] << 8 | (unsigned)row[0] << 16
                                 : (unsigned)row[0] | (unsigned)row[1] << 8 | (unsigned)row[2] << 16;
                k *= 0xcc9e2d51u; k = rotl32(k, 15); k *= 0x1b873593u;
                h1 ^= k; h1 = rotl32(h1, 13); h1 = h1 * 5 + 0xe6546b64u;
                h2 ^= k; h2 = rotl32(h2, 13); h2 = h2 * 5 + 0xe6546b64u;
                len += 4;
            }
        }
        h1 = fmix32(h1 ^ len); h2 = fmix32(h2 ^ len);
        if (hash_out == INVALID_HANDLE_VALUE) {
            static const WCHAR leaf[] = {'f', 'r', 'a', 'm', 'e', '-', 'h', 'a', 's', 'h', 'e', 's', '.', 't', 'x', 't', 0};
            hash_out = open_out(leaf);
        }
        char line[48]; DWORD w;
        unsigned n = fmt(line, sizeof line, "%u %08x%08x\n", f, h1, h2);
        ok = hash_out != INVALID_HANDLE_VALUE && WriteFile(hash_out, line, n, &w, NULL);
    }
done:
    if (ok) ++hash_written;
    else if (!hash_failed++) logm("frame hashes: frame %u failed\n", f, 0, 0, 0);
    COM_RELEASE(ctx); COM_RELEASE(dev); COM_RELEASE(tex);
}

static long WINAPI capture_present_hook(void *chain, UINT sync, UINT flags) {
    thread_log("Present", pass_frame);
    unsigned pass = pass_frame;
    if (render_sync) {
        /* Every logic frame gets one pass, in order: a label that skips one past the
         * loading frames means this pass was labelled late; keep the events behind it. */
        static unsigned last_label;
        if (pass > last_label + 1 && last_label > 200) thread_log_dump("frame skipped", pass, last_label);
        if (pass > last_label) last_label = pass;
        if (frame_hashes && pass) hash_back_buffer(chain, pass);
        /* Faster playback presents without waiting for the display. */
        if (speed > 1) sync = 0;
    }
    if (draw_state == 1) {
        WCHAR leaf[40]; void *tex = NULL; capture_tex_desc desc;
        capture_draw_leaf(leaf, draw_pass_frame, ~0u);
        if (COM(chain, 9, long (WINAPI *)(void *, UINT, const capture_guid *, void **))(chain, 0, &IID_Texture2D, &tex) >= 0 && tex)
            capture_texture(tex, leaf, draw_pass_frame, &desc);
        COM_RELEASE(tex);
        logm("draws: frame %u pass captured, %u draws\n", draw_pass_frame, draw_index, 0, 0);
        draw_state = 2;
        while (draw_frame_next + 1 < draw_frame_count && draw_frames[draw_frame_next + 1] <= draw_pass_frame) ++draw_frame_next;
        if (draw_frame_next + 1 < draw_frame_count) {
            draw_capture_frame = draw_frames[++draw_frame_next]; draw_state = 0;
            /* The next pass draws draw_pass_frame + 1: arm it now if that is wanted, or
             * consecutive frames would skip one (arming happens at the Present before). */
            if (render_sync && pass && pass + 1 >= draw_capture_frame) { draw_state = 1; draw_index = 0; draw_pass_frame = pass + 1; }
        }
    } else if (draw_state == 0 && draw_capture_frame && (render_sync && pass ? pass + 1 >= draw_capture_frame : frame >= draw_capture_frame)) {
        /* The next pass is captured; under the render sync it draws frame pass + 1. */
        draw_state = 1; draw_index = 0; draw_pass_frame = render_sync && pass ? pass + 1 : frame;
    }
    /* One capture per frame: the first Present of a wanted frame. Under the render
     * sync the frame is the one this pass drew (the logic thread can be past it at
     * startup, while the loading frames run back to back). */
    unsigned shown = render_sync && pass ? pass : frame;
    if (capture_last != shown && capture_wanted(shown)) {
        capture_last = shown;
        capture_back_buffer(chain, shown);
    }
    long r = capture_present_real(chain, sync, flags);
    thread_log("Present-returned", (unsigned)r);
    /* The render thread finishes its pass once Present has returned (it then lets the
     * logic thread wake it for the next one); the logic clock is released only now. */
    if (render_sync && pass > presented_frame) presented_frame = pass;
    return r;
}

static long WINAPI hk_D3D11CreateDeviceAndSwapChain(void *adapter, int driver, HMODULE soft, UINT flags, const int *levels, UINT nlevels,
                                                    UINT sdk, const void *chain_desc, void **chain, void **device, int *level, void **context) {
    long r = ((long (WINAPI *)(void *, int, HMODULE, UINT, const int *, UINT, UINT, const void *, void **, void **, int *, void **))
              real[F_D3D11CDS])(adapter, driver, soft, flags, levels, nlevels, sdk, chain_desc, chain, device, level, context);
    if (r >= 0 && chain && *chain) {
        void **vt = *(void ***)*chain;
        if (vt[8] != (void *)capture_present_hook) {
            DWORD old;
            if (!capture_present_real) capture_present_real = (capture_present_fn)vt[8];
            VirtualProtect(&vt[8], 4, PAGE_READWRITE, &old);
            vt[8] = (void *)capture_present_hook;
            VirtualProtect(&vt[8], 4, old, &old);
        }
        logm("capture: swap chain hooked, %u frame ranges\n", capture_count, 0, 0, 0);
    }
    if (r >= 0 && draw_capture_frame && device && *device) {
        void **vt = *(void ***)*device;
        if (vt[15] != (void *)create_ps_hook) {
            DWORD old;
            create_ps_real = (create_ps_fn)vt[15];
            VirtualProtect(&vt[15], 4, PAGE_READWRITE, &old);
            vt[15] = (void *)create_ps_hook;
            VirtualProtect(&vt[15], 4, old, &old);
        }
    }
    if (r >= 0 && draw_capture_frame && context && *context) {
        void **vt = *(void ***)*context;
        if (vt[13] != (void *)draw_hook) {
            DWORD old;
            draw_real = (draw_fn)vt[13]; draw_indexed_real = (draw_indexed_fn)vt[12];
            VirtualProtect(&vt[12], 8, PAGE_READWRITE, &old);
            vt[12] = (void *)draw_indexed_hook; vt[13] = (void *)draw_hook;
            VirtualProtect(&vt[12], 8, old, &old);
        }
        logm("capture: draws of the passes after %u frames from %u\n", draw_frame_count, draw_capture_frame, 0, 0);
    }
    return r;
}
