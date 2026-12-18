/* DirectInput game controllers in replays (notes/25, `DINP` chunk).
 *
 * input.avs creates IDirectInput8A, enumerates attached game controllers once
 * (EnumDevices class 4) and, in the callback, creates each device, sets the
 * DIJOYSTATE format, non-exclusive background cooperation and a -1000..1000
 * range on X and Y, acquires it and reads its info and a first state; every
 * frame it then calls Acquire, Poll and GetDeviceState (an 80-byte DIJOYSTATE).
 *
 * Recording keeps each enumerated device's DIDEVICEINSTANCE and, per device and
 * method, numbers the calls and stores a call's result (HRESULT and the bytes it
 * returned) only when it differs from that method's previous one. Playback
 * enumerates the recorded devices and hands input.avs fake devices that answer
 * call n of a method with the last stored result at or before n, so the game
 * sees exactly what it saw while recording and real controllers stay out. */
enum { DI_MAX_DEV = 16, DI_INST_MAX = 1024, DI_METHODS = 32, DI_CHUNK_VERSION = 1 };
typedef struct { unsigned char inst[DI_INST_MAX]; unsigned size; void *object; } di_device;
typedef struct { unsigned dev, method, call; long hr; unsigned off, len; } di_entry;
static di_device di_devs[DI_MAX_DEV];
static unsigned di_ndev;
static di_entry *di_entries;
static unsigned di_nentries, di_entries_cap;
static unsigned char *di_data;
static unsigned di_ndata, di_data_cap;
static unsigned di_calls[DI_MAX_DEV][DI_METHODS];
static int di_last[DI_MAX_DEV][DI_METHODS];       /* recording: last entry per device and method, -1 none */
static int di_recording, di_playing;               /* recording: DirectInput is being captured; playing: fakes */
static unsigned di_unanswered;

static int di_find_guid(const void *guid) {
    for (unsigned i = 0; i < di_ndev; ++i) if (!memcmp(di_devs[i].inst + 4, guid, 16)) return (int)i;
    return -1;
}
static int di_find_object(const void *object) {
    for (unsigned i = 0; i < di_ndev; ++i) if (di_devs[i].object == object) return (int)i;
    return -1;
}
static int di_add_device(const void *inst, unsigned size) {
    if (di_ndev >= DI_MAX_DEV || size < 20 || size > DI_INST_MAX) return -1;
    di_device *d = &di_devs[di_ndev];
    memcpy(d->inst, inst, size); d->size = size; d->object = NULL;
    for (unsigned m = 0; m < DI_METHODS; ++m) di_last[di_ndev][m] = -1;
    return (int)di_ndev++;
}
static int di_store(unsigned dev, unsigned method, unsigned call, long hr, const void *data, unsigned len) {
    if (!grow((void **)&di_entries, &di_entries_cap, di_nentries, di_nentries + 1, sizeof(di_entry))) return -1;
    if (len && !grow((void **)&di_data, &di_data_cap, di_ndata, di_ndata + len, 1)) return -1;
    di_entry *e = &di_entries[di_nentries];
    e->dev = dev; e->method = method; e->call = call; e->hr = hr; e->off = di_ndata; e->len = len;
    if (len) { memcpy(di_data + di_ndata, data, len); di_ndata += len; }
    return (int)di_nentries++;
}
/* Recording: call `call` of `method` on device `dev` returned hr and data. */
static void di_capture(unsigned dev, unsigned method, long hr, const void *data, unsigned len) {
    EnterCriticalSection(&cap_lock);
    unsigned call = di_calls[dev][method]++;
    int last = di_last[dev][method];
    if (last < 0 || di_entries[last].hr != hr || di_entries[last].len != len || (len && memcmp(di_data + di_entries[last].off, data, len))) {
        int at = di_store(dev, method, call, hr, data, len);
        if (at >= 0) di_last[dev][method] = at;
    }
    LeaveCriticalSection(&cap_lock);
}
/* Playback: the stored result for the next call of method on dev (NULL if none).
 * Each (device, method) has its entries' indices in call order (dinp_index). */
static unsigned *di_list[DI_MAX_DEV][DI_METHODS], di_list_n[DI_MAX_DEV][DI_METHODS], di_cursor[DI_MAX_DEV][DI_METHODS];
static int dinp_index(void) {
    for (unsigned i = 0; i < di_nentries; ++i) ++di_list_n[di_entries[i].dev][di_entries[i].method];
    for (unsigned d = 0; d < di_ndev; ++d) for (unsigned m = 0; m < DI_METHODS; ++m) if (di_list_n[d][m]) {
        di_list[d][m] = VirtualAlloc(NULL, di_list_n[d][m] * 4, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (!di_list[d][m]) return 0;
        di_list_n[d][m] = 0;
    }
    for (unsigned i = 0; i < di_nentries; ++i) { const di_entry *e = &di_entries[i]; di_list[e->dev][e->method][di_list_n[e->dev][e->method]++] = i; }
    return 1;
}
static const di_entry *di_answer(unsigned dev, unsigned method) {
    unsigned call = di_calls[dev][method]++, n = di_list_n[dev][method], *list = di_list[dev][method];
    unsigned *at = &di_cursor[dev][method];
    while (*at + 1 < n && di_entries[list[*at + 1]].call <= call) ++*at;
    const di_entry *found = n && di_entries[list[*at]].call <= call ? &di_entries[list[*at]] : NULL;
    if (!found && di_unanswered++ < 16) logm("dinput: no recorded result for device %u method %u call %u\n", dev, method, call, 0);
    return found;
}

/* --dinput-log while recording or playing: every change of the state a device
 * hands input.avs, so a recording's and its playback's logs can be compared. */
static unsigned char di_logged[DI_MAX_DEV][80];
static void di_log_state(unsigned dev, long hr, const void *data, unsigned len) {
    if (!dinput_log || dev >= DI_MAX_DEV || len < 80 || !memcmp(di_logged[dev], data, 80)) return;
    const DWORD *w = (const DWORD *)data;
    memcpy(di_logged[dev], data, 80);
    logm("dinput: state device %u frame %u hr %x axes", dev, frame, (unsigned)hr, 0);
    logm(" %x %x %x", w[0], w[1], w[2], 0);
    logm(" pov %x buttons %08x %08x\n", w[8], w[12], w[13], 0);
}

/* ---- recording: wrappers around the real device methods */
static void *di_real[DI_METHODS];
#define DI_REAL(i, type) ((type)di_real[i])
static long WINAPI dr3_GetCapabilities(void *s, void *caps) {
    long r = DI_REAL(3, long (WINAPI *)(void *, void *))(s, caps);
    int d = di_find_object(s);
    if (d >= 0) { DWORD n; memcpy(&n, caps, 4); di_capture(d, 3, r, caps, n <= 256 ? n : 0); }
    return r;
}
static long WINAPI dr5_GetProperty(void *s, const void *guid, void *hdr) {
    long r = DI_REAL(5, long (WINAPI *)(void *, const void *, void *))(s, guid, hdr);
    int d = di_find_object(s);
    if (d >= 0) { DWORD n; memcpy(&n, hdr, 4); di_capture(d, 5, r, hdr, n <= 256 ? n : 0); }
    return r;
}
static long WINAPI dr6_SetProperty(void *s, const void *guid, const void *hdr) {
    long r = DI_REAL(6, long (WINAPI *)(void *, const void *, const void *))(s, guid, hdr);
    int d = di_find_object(s);
    if (d >= 0) di_capture(d, 6, r, NULL, 0);
    return r;
}
static long WINAPI dr7_Acquire(void *s) {
    long r = DI_REAL(7, long (WINAPI *)(void *))(s);
    int d = di_find_object(s);
    if (d >= 0) di_capture(d, 7, r, NULL, 0);
    return r;
}
static long WINAPI dr8_Unacquire(void *s) {
    long r = DI_REAL(8, long (WINAPI *)(void *))(s);
    int d = di_find_object(s);
    if (d >= 0) di_capture(d, 8, r, NULL, 0);
    return r;
}
static long WINAPI dr9_GetDeviceState(void *s, DWORD size, void *data) {
    long r = DI_REAL(9, long (WINAPI *)(void *, DWORD, void *))(s, size, data);
    int d = di_find_object(s);
    if (d >= 0) { di_capture(d, 9, r, data, r >= 0 && size <= 1024 ? size : 0); if (r >= 0) di_log_state(d, r, data, size); }
    return r;
}
static long WINAPI dr10_GetDeviceData(void *s, DWORD objsize, void *rg, DWORD *inout, DWORD flags) {
    long r = DI_REAL(10, long (WINAPI *)(void *, DWORD, void *, DWORD *, DWORD))(s, objsize, rg, inout, flags);
    int d = di_find_object(s);
    if (d >= 0) {
        unsigned char tmp[4 + 64 * 32];
        DWORD n = inout ? *inout : 0;
        unsigned bytes = rg && r >= 0 && n * objsize <= sizeof tmp - 4 ? n * objsize : 0;
        memcpy(tmp, &n, 4);
        if (bytes) memcpy(tmp + 4, rg, bytes);
        di_capture(d, 10, r, tmp, 4 + bytes);
    }
    return r;
}
static long WINAPI dr11_SetDataFormat(void *s, const void *fmt) {
    long r = DI_REAL(11, long (WINAPI *)(void *, const void *))(s, fmt);
    int d = di_find_object(s);
    if (d >= 0) di_capture(d, 11, r, NULL, 0);
    return r;
}
static long WINAPI dr12_SetEventNotification(void *s, HANDLE e) {
    long r = DI_REAL(12, long (WINAPI *)(void *, HANDLE))(s, e);
    int d = di_find_object(s);
    if (d >= 0) di_capture(d, 12, r, NULL, 0);
    return r;
}
static long WINAPI dr13_SetCooperativeLevel(void *s, HWND w, DWORD flags) {
    long r = DI_REAL(13, long (WINAPI *)(void *, HWND, DWORD))(s, w, flags);
    int d = di_find_object(s);
    if (d >= 0) di_capture(d, 13, r, NULL, 0);
    return r;
}
static long WINAPI dr14_GetObjectInfo(void *s, void *info, DWORD obj, DWORD how) {
    long r = DI_REAL(14, long (WINAPI *)(void *, void *, DWORD, DWORD))(s, info, obj, how);
    int d = di_find_object(s);
    if (d >= 0) { DWORD n; memcpy(&n, info, 4); di_capture(d, 14, r, info, n <= DI_INST_MAX ? n : 0); }
    return r;
}
static long WINAPI dr15_GetDeviceInfo(void *s, void *inst) {
    long r = DI_REAL(15, long (WINAPI *)(void *, void *))(s, inst);
    int d = di_find_object(s);
    if (d >= 0) { DWORD n; memcpy(&n, inst, 4); di_capture(d, 15, r, inst, n <= DI_INST_MAX ? n : 0); }
    return r;
}
static long WINAPI dr25_Poll(void *s) {
    long r = DI_REAL(25, long (WINAPI *)(void *))(s);
    int d = di_find_object(s);
    if (d >= 0) di_capture(d, 25, r, NULL, 0);
    return r;
}
static void *const di_record_hooks[DI_METHODS] = {
    [3] = (void *)dr3_GetCapabilities, [5] = (void *)dr5_GetProperty, [6] = (void *)dr6_SetProperty,
    [7] = (void *)dr7_Acquire, [8] = (void *)dr8_Unacquire, [9] = (void *)dr9_GetDeviceState,
    [10] = (void *)dr10_GetDeviceData, [11] = (void *)dr11_SetDataFormat, [12] = (void *)dr12_SetEventNotification,
    [13] = (void *)dr13_SetCooperativeLevel, [14] = (void *)dr14_GetObjectInfo, [15] = (void *)dr15_GetDeviceInfo,
    [25] = (void *)dr25_Poll,
};

/* ---- playback: fake devices */
typedef struct { void **vtbl; unsigned dev; long refs; } di_fake;
static const di_entry *di_play(void *s, unsigned method) { return di_answer(((di_fake *)s)->dev, method); }
static void di_copy_out(const di_entry *e, void *out, unsigned room) {
    if (e && e->len && out) memcpy(out, di_data + e->off, e->len < room ? e->len : room);
}
/* The recorded HRESULT, E_FAIL when the recording has nothing. A function, not a macro:
 * DI_HR(di_play(...)) must ask for the next result once (a macro used its argument twice,
 * so every Acquire, Poll, ... took two call numbers and playback ran ahead). */
static long DI_HR(const di_entry *e) { return e ? e->hr : (long)0x80004005; }
static long WINAPI df0_QueryInterface(void *s, const void *iid, void **out) { (void)iid; if (out) *out = s; ++((di_fake *)s)->refs; return 0; }
static unsigned long WINAPI df1_AddRef(void *s) { return (unsigned long)++((di_fake *)s)->refs; }
static unsigned long WINAPI df2_Release(void *s) { return (unsigned long)--((di_fake *)s)->refs; }   /* fakes live for the process */
static long WINAPI df3_GetCapabilities(void *s, void *caps) {
    const di_entry *e = di_play(s, 3); DWORD n; memcpy(&n, caps, 4); di_copy_out(e, caps, n); return DI_HR(e);
}
static long WINAPI df4_EnumObjects(void *s, void *cb, void *ref, DWORD flags) {
    (void)s; (void)cb; (void)ref; (void)flags;
    logm("dinput: EnumObjects on a recorded device is not replayed\n", 0, 0, 0, 0);
    return 0x80004001;   /* E_NOTIMPL */
}
static long WINAPI df5_GetProperty(void *s, const void *guid, void *hdr) {
    (void)guid; const di_entry *e = di_play(s, 5); DWORD n; memcpy(&n, hdr, 4); di_copy_out(e, hdr, n); return DI_HR(e);
}
static long WINAPI df6_SetProperty(void *s, const void *guid, const void *hdr) { (void)guid; (void)hdr; return DI_HR(di_play(s, 6)); }
static long WINAPI df7_Acquire(void *s) { return DI_HR(di_play(s, 7)); }
static long WINAPI df8_Unacquire(void *s) { return DI_HR(di_play(s, 8)); }
static long WINAPI df9_GetDeviceState(void *s, DWORD size, void *data) {
    const di_entry *e = di_play(s, 9); di_copy_out(e, data, size);
    if (e && e->hr >= 0) di_log_state(((di_fake *)s)->dev, e->hr, data, size);
    return DI_HR(e);
}
static long WINAPI df10_GetDeviceData(void *s, DWORD objsize, void *rg, DWORD *inout, DWORD flags) {
    (void)flags; const di_entry *e = di_play(s, 10);
    if (e && e->len >= 4) {
        DWORD n; memcpy(&n, di_data + e->off, 4);
        DWORD room = inout ? *inout : 0;
        if (n > room) n = room;
        if (rg && n) memcpy(rg, di_data + e->off + 4, (e->len - 4) < n * objsize ? e->len - 4 : n * objsize);
        if (inout) *inout = n;
    } else if (inout) *inout = 0;
    return DI_HR(e);
}
static long WINAPI df11_SetDataFormat(void *s, const void *fmt) { (void)fmt; return DI_HR(di_play(s, 11)); }
static long WINAPI df12_SetEventNotification(void *s, HANDLE e) { (void)e; return DI_HR(di_play(s, 12)); }
static long WINAPI df13_SetCooperativeLevel(void *s, HWND w, DWORD flags) { (void)w; (void)flags; return DI_HR(di_play(s, 13)); }
static long WINAPI df14_GetObjectInfo(void *s, void *info, DWORD obj, DWORD how) {
    (void)obj; (void)how; const di_entry *e = di_play(s, 14); DWORD n; memcpy(&n, info, 4); di_copy_out(e, info, n); return DI_HR(e);
}
static long WINAPI df15_GetDeviceInfo(void *s, void *inst) {
    const di_entry *e = di_play(s, 15); DWORD n; memcpy(&n, inst, 4); di_copy_out(e, inst, n); return DI_HR(e);
}
static long WINAPI df25_Poll(void *s) { return DI_HR(di_play(s, 25)); }
/* Methods input.avs never calls (effects, action maps, ...): not implemented. */
static long WINAPI df_unused1(void *s, void *a) { (void)s; (void)a; return 0x80004001; }
static long WINAPI df_unused2(void *s, void *a, void *b) { (void)s; (void)a; (void)b; return 0x80004001; }
static long WINAPI df_unused3(void *s, void *a, void *b, void *c) { (void)s; (void)a; (void)b; (void)c; return 0x80004001; }
static long WINAPI df_unused4(void *s, void *a, void *b, void *c, void *d) { (void)s; (void)a; (void)b; (void)c; (void)d; return 0x80004001; }
/* IDirectInputDevice8W: argument counts decide the stdcall cleanup, so each
 * unused slot gets a stub with its method's argument count. */
static void *di_fake_vtbl[32] = {
    (void *)df0_QueryInterface, (void *)df1_AddRef, (void *)df2_Release, (void *)df3_GetCapabilities,
    (void *)df4_EnumObjects, (void *)df5_GetProperty, (void *)df6_SetProperty, (void *)df7_Acquire,
    (void *)df8_Unacquire, (void *)df9_GetDeviceState, (void *)df10_GetDeviceData, (void *)df11_SetDataFormat,
    (void *)df12_SetEventNotification, (void *)df13_SetCooperativeLevel, (void *)df14_GetObjectInfo, (void *)df15_GetDeviceInfo,
    (void *)df_unused2 /* RunControlPanel(hwnd, flags) */, (void *)df_unused3 /* Initialize(inst, ver, guid) */,
    (void *)df_unused4 /* CreateEffect(guid, eff, out, outer) */, (void *)df_unused3 /* EnumEffects(cb, ref, type) */,
    (void *)df_unused2 /* GetEffectInfo(info, guid) */, (void *)df_unused1 /* GetForceFeedbackState(out) */,
    (void *)df_unused1 /* SendForceFeedbackCommand(flags) */, (void *)df_unused3 /* EnumCreatedEffectObjects(cb, ref, flags) */,
    (void *)df_unused1 /* Escape(esc) */, (void *)df25_Poll,
    (void *)df_unused4 /* SendDeviceData(size, data, inout, flags) */, (void *)df_unused4 /* EnumEffectsInFile(file, cb, ref, flags) */,
    (void *)df_unused4 /* WriteEffectToFile(file, n, eff, flags) */, (void *)df_unused3 /* BuildActionMap(fmt, user, flags) */,
    (void *)df_unused3 /* SetActionMap(fmt, user, flags) */, (void *)df_unused1 /* GetImageInfo(header) */,
};
static di_fake di_fakes[DI_MAX_DEV];

/* ---- IDirectInput8 wrappers for recording and playback */
typedef long (WINAPI *di8_create_device_fn)(void *, const void *, void **, void *);
typedef long (WINAPI *di8_enum_fn)(void *, DWORD, void *, void *, DWORD);
static di8_create_device_fn di8_create_device_real;
static di8_enum_fn di8_enum_real;
static int (WINAPI *di8_user_cb)(const void *, void *);
static int di_is_controller(DWORD devtype) { unsigned t = devtype & 0xFF; return (t >= 0x14 && t <= 0x18) || t == 0x1C; }
static int di_is_controller_class(DWORD type) { return type == 4 || di_is_controller(type); }
static int WINAPI di8_record_cb(const void *inst, void *ref) {
    DWORD size, type;
    memcpy(&size, inst, 4); memcpy(&type, (const unsigned char *)inst + 36, 4);
    if (di_is_controller(type) && di_find_guid((const unsigned char *)inst + 4) < 0) {
        EnterCriticalSection(&cap_lock);
        int d = di_add_device(inst, size);
        LeaveCriticalSection(&cap_lock);
        if (d >= 0) { if (size >= 1100) logw("dinput: recording device %s\n", (const WCHAR *)((const unsigned char *)inst + 40), 0);
                      else logs("dinput: recording device %s\n", (const char *)inst + 40, 0, 0); }
    }
    return di8_user_cb(inst, ref);
}
static int WINAPI di8_play_filter_cb(const void *inst, void *ref) {
    DWORD type; memcpy(&type, (const unsigned char *)inst + 36, 4);
    return di_is_controller(type) ? 1 : di8_user_cb(inst, ref);
}
static long WINAPI di8_enum_hook(void *self, DWORD type, void *cb, void *ref, DWORD flags) {
    di8_user_cb = (int (WINAPI *)(const void *, void *))cb;
    if (di_recording) return di8_enum_real(self, type, (void *)di8_record_cb, ref, flags);
    /* Playback: the recorded controllers, then any real non-controller devices. */
    if (type == 0 || di_is_controller_class(type))
        for (unsigned i = 0; i < di_ndev; ++i) if (!di8_user_cb(di_devs[i].inst, ref)) return 0;
    if (di_is_controller_class(type)) return 0;
    return di8_enum_real(self, type, (void *)di8_play_filter_cb, ref, flags);
}
static long WINAPI di8_create_device_hook(void *self, const void *guid, void **out, void *outer) {
    int d = di_find_guid(guid);
    if (di_playing && d >= 0) {
        di_fake *f = &di_fakes[d];
        f->vtbl = di_fake_vtbl; f->dev = (unsigned)d; f->refs = 1;
        di_devs[d].object = f;
        *out = f;
        return 0;
    }
    long r = di8_create_device_real(self, guid, out, outer);
    if (di_recording && r >= 0 && d >= 0 && out && *out) {
        di_devs[d].object = *out;
        void **vt = *(void ***)*out;
        for (int i = 0; i < DI_METHODS; ++i) if (di_record_hooks[i] && vt[i] != di_record_hooks[i]) {
            DWORD old;
            if (!di_real[i]) di_real[i] = vt[i];
            VirtualProtect(&vt[i], 4, PAGE_READWRITE, &old); vt[i] = di_record_hooks[i]; VirtualProtect(&vt[i], 4, old, &old);
        }
    }
    return r;
}
static void di8_install(void *di) {
    void **vt = *(void ***)di;
    DWORD old;
    if (vt[3] != (void *)di8_create_device_hook) {
        di8_create_device_real = (di8_create_device_fn)vt[3];
        VirtualProtect(&vt[3], 4, PAGE_READWRITE, &old); vt[3] = (void *)di8_create_device_hook; VirtualProtect(&vt[3], 4, old, &old);
    }
    if (vt[4] != (void *)di8_enum_hook) {
        di8_enum_real = (di8_enum_fn)vt[4];
        VirtualProtect(&vt[4], 4, PAGE_READWRITE, &old); vt[4] = (void *)di8_enum_hook; VirtualProtect(&vt[4], 4, old, &old);
    }
}

/* ---- DINP chunk: u32 version 1, u32 devices, each u32 size + DIDEVICEINSTANCE
 * bytes; u32 entries, each u8 device, u8 method, var call - previous call of the
 * same device and method, u32 HRESULT, var length, bytes. */
static void dinp_put(buf_t *b) {
    unsigned at = b_chunk(b, T_DINP);
    b_u32(b, DI_CHUNK_VERSION); b_u32(b, di_ndev);
    for (unsigned i = 0; i < di_ndev; ++i) { b_u32(b, di_devs[i].size); b_raw(b, di_devs[i].inst, di_devs[i].size); }
    b_u32(b, di_nentries);
    static unsigned prev[DI_MAX_DEV][DI_METHODS];
    memset(prev, 0, sizeof prev);
    for (unsigned i = 0; i < di_nentries; ++i) {
        const di_entry *e = &di_entries[i];
        b_u8(b, e->dev); b_u8(b, e->method);
        b_var(b, e->call - prev[e->dev][e->method]); prev[e->dev][e->method] = e->call;
        b_u32(b, (unsigned)e->hr); b_var(b, e->len);
        if (e->len) b_raw(b, di_data + e->off, e->len);
    }
    b_chunk_end(b, at);
}
static int dinp_get(rd_t *c) {
    if (r_u32(c) != DI_CHUNK_VERSION) return 0;
    unsigned n = r_u32(c);
    if (n > DI_MAX_DEV) return 0;
    for (unsigned i = 0; i < n && !c->bad; ++i) {
        unsigned size = r_u32(c);
        const unsigned char *p = size <= DI_INST_MAX ? r_take(c, size) : NULL;
        if (!p || di_add_device(p, size) < 0) return 0;
    }
    unsigned entries = r_u32(c);
    static unsigned prev[DI_MAX_DEV][DI_METHODS];
    memset(prev, 0, sizeof prev);
    for (unsigned i = 0; i < entries && !c->bad; ++i) {
        unsigned dev = r_u8(c), method = r_u8(c);
        if (dev >= di_ndev || method >= DI_METHODS) return 0;
        unsigned call = prev[dev][method] + r_var(c); prev[dev][method] = call;
        long hr = (long)r_u32(c);
        unsigned len = r_var(c);
        const unsigned char *data = len ? r_take(c, len) : NULL;
        if ((len && !data) || di_store(dev, method, call, hr, data, len) < 0) return 0;
    }
    return !c->bad && dinp_index();
}
