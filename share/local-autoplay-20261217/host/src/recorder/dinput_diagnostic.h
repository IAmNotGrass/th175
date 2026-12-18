/* DirectInput call log (TH175REC_DINPUT_LOG=1, needs the nodinput pin off):
 * which IDirectInput8 / IDirectInputDevice8 methods input.avs calls and with what,
 * to design recording and playback of DirectInput game controllers (notes/25).
 * Every wrapped call writes one recorder.log line; GetDeviceState lines are
 * written only when the returned bytes change. Read-only. */

typedef long (WINAPI *di_create_device_fn)(void *, const void *, void **, void *);
typedef long (WINAPI *di_enum_fn)(void *, DWORD, void *, void *, DWORD);
static di_create_device_fn di_create_device_real;
static di_enum_fn di_enum_real;
static void *dev_real[32];
static unsigned char dev_last_state[1024];
static unsigned dev_last_size, dev_state_calls;

static void dinput_guid_log(const char *what, const void *g) {
    unsigned d[4];
    if ((size_t)g < 0x10000) { logs("%s predefined %u\n", what, (unsigned)(size_t)g, 0); return; }
    memcpy(d, g, 16);
    logs("%s", what, 0, 0);
    logm(" %08x-%08x-%08x-%08x\n", d[0], d[1], d[2], d[3]);
}

static int (WINAPI *di_user_cb)(const void *, void *);
static int WINAPI di_enum_log_cb(const void *inst, void *ref) {
    const unsigned char *p = (const unsigned char *)inst;
    DWORD size, type;
    memcpy(&size, p, 4); memcpy(&type, p + 36, 4);
    logm("dinput: enum device size %u type %x\n", size, type, 0, 0);
    dinput_guid_log("dinput:   instance", p + 4);
    dinput_guid_log("dinput:   product", p + 20);
    if (size >= 1100) logw("dinput:   name %s\n", (const WCHAR *)(p + 40), 0); else logs("dinput:   name %s\n", (const char *)(p + 40), 0, 0);
    int r = di_user_cb(inst, ref);
    logm("dinput: enum callback returned %d\n", (unsigned)r, 0, 0, 0);
    return r;
}
static long WINAPI di_enum_hook(void *self, DWORD type, void *cb, void *ref, DWORD flags) {
    logm("dinput: EnumDevices type %x flags %x\n", type, flags, 0, 0);
    di_user_cb = (int (WINAPI *)(const void *, void *))cb;
    long r = di_enum_real(self, type, (void *)di_enum_log_cb, ref, flags);
    logm("dinput: EnumDevices -> %x\n", (unsigned)r, 0, 0, 0);
    return r;
}

/* Device methods (IDirectInputDevice8 vtable index in the name). */
static long WINAPI dev3_GetCapabilities(void *s, void *caps) {
    long r = ((long (WINAPI *)(void *, void *))dev_real[3])(s, caps);
    DWORD c[11]; memcpy(c, caps, sizeof c);
    logm("dinput: dev GetCapabilities -> %x size %u flags %x type %x", (unsigned)r, c[0], c[1], c[2]);
    logm(" axes %u buttons %u povs %u\n", c[3], c[4], c[5], 0);
    return r;
}
static unsigned dev_objects;
static int (WINAPI *dev_obj_user_cb)(const void *, void *);
static int WINAPI dev_obj_cb(const void *obj, void *ref) {
    const unsigned char *p = (const unsigned char *)obj;
    DWORD size, ofs, type, flags;
    memcpy(&size, p, 4); memcpy(&ofs, p + 20, 4); memcpy(&type, p + 24, 4); memcpy(&flags, p + 28, 4);
    logm("dinput:   object size %u ofs %u type %x flags %x\n", size, ofs, type, flags);
    ++dev_objects;
    return dev_obj_user_cb(obj, ref);
}
static long WINAPI dev4_EnumObjects(void *s, void *cb, void *ref, DWORD flags) {
    dev_objects = 0; dev_obj_user_cb = (int (WINAPI *)(const void *, void *))cb;
    long r = ((long (WINAPI *)(void *, void *, void *, DWORD))dev_real[4])(s, (void *)dev_obj_cb, ref, flags);
    logm("dinput: dev EnumObjects flags %x -> %x, %u objects\n", flags, (unsigned)r, dev_objects, 0);
    return r;
}
static long WINAPI dev5_GetProperty(void *s, const void *guid, void *hdr) {
    long r = ((long (WINAPI *)(void *, const void *, void *))dev_real[5])(s, guid, hdr);
    DWORD h[6]; memcpy(h, hdr, sizeof h);
    logm("dinput: dev GetProperty %u -> %x size %u", (unsigned)(size_t)guid, (unsigned)r, h[0], 0);
    logm(" obj %u how %u data %x %x\n", h[2], h[3], h[4], h[5]);
    return r;
}
static long WINAPI dev6_SetProperty(void *s, const void *guid, const void *hdr) {
    DWORD h[6]; memcpy(h, hdr, sizeof h);
    long r = ((long (WINAPI *)(void *, const void *, const void *))dev_real[6])(s, guid, hdr);
    logm("dinput: dev SetProperty %u -> %x size %u", (unsigned)(size_t)guid, (unsigned)r, h[0], 0);
    logm(" obj %u how %u data %x %x\n", h[2], h[3], h[4], h[5]);
    return r;
}
static unsigned dev_acquires, dev_polls;
static long WINAPI dev7_Acquire(void *s) {
    long r = ((long (WINAPI *)(void *))dev_real[7])(s);
    if (dev_acquires++ < 8) logm("dinput: dev Acquire -> %x\n", (unsigned)r, 0, 0, 0);
    return r;
}
static long WINAPI dev8_Unacquire(void *s) {
    long r = ((long (WINAPI *)(void *))dev_real[8])(s);
    logm("dinput: dev Unacquire -> %x\n", (unsigned)r, 0, 0, 0);
    return r;
}
static long WINAPI dev9_GetDeviceState(void *s, DWORD size, void *data) {
    long r = ((long (WINAPI *)(void *, DWORD, void *))dev_real[9])(s, size, data);
    ++dev_state_calls;
    if (size <= sizeof dev_last_state && (size != dev_last_size || memcmp(dev_last_state, data, size))) {
        const DWORD *w = (const DWORD *)data;
        logm("dinput: dev GetDeviceState call %u frame %u size %u -> %x", dev_state_calls, frame, size, (unsigned)r);
        logm(" axes %x %x %x", w[0], w[1], w[2], 0);
        logm(" pov %x buttons %08x\n", size >= 36 ? w[8] : 0, size >= 48 ? w[12] : 0, 0, 0);
        memcpy(dev_last_state, data, size); dev_last_size = size;
    }
    return r;
}
static long WINAPI dev10_GetDeviceData(void *s, DWORD objsize, void *rg, DWORD *inout, DWORD flags) {
    long r = ((long (WINAPI *)(void *, DWORD, void *, DWORD *, DWORD))dev_real[10])(s, objsize, rg, inout, flags);
    logm("dinput: dev GetDeviceData objsize %u -> %x n %u\n", objsize, (unsigned)r, inout ? *inout : 0, 0);
    return r;
}
static long WINAPI dev11_SetDataFormat(void *s, const void *fmt) {
    DWORD f[6]; memcpy(f, fmt, sizeof f);
    long r = ((long (WINAPI *)(void *, const void *))dev_real[11])(s, fmt);
    logm("dinput: dev SetDataFormat size %u objsize %u flags %x", f[0], f[1], f[2], 0);
    logm(" datasize %u objects %u -> %x\n", f[3], f[4], (unsigned)r, 0);
    return r;
}
static long WINAPI dev13_SetCooperativeLevel(void *s, HWND w, DWORD flags) {
    long r = ((long (WINAPI *)(void *, HWND, DWORD))dev_real[13])(s, w, flags);
    logm("dinput: dev SetCooperativeLevel flags %x -> %x\n", flags, (unsigned)r, 0, 0);
    return r;
}
static long WINAPI dev15_GetDeviceInfo(void *s, void *inst) {
    long r = ((long (WINAPI *)(void *, void *))dev_real[15])(s, inst);
    DWORD size, type; memcpy(&size, inst, 4); memcpy(&type, (unsigned char *)inst + 36, 4);
    logm("dinput: dev GetDeviceInfo -> %x size %u type %x\n", (unsigned)r, size, type, 0);
    return r;
}
static long WINAPI dev25_Poll(void *s) {
    long r = ((long (WINAPI *)(void *))dev_real[25])(s);
    if (dev_polls++ < 8 || r < 0) logm("dinput: dev Poll -> %x\n", (unsigned)r, 0, 0, 0);
    return r;
}
static void *const dev_hooks[32] = {
    [3] = (void *)dev3_GetCapabilities, [4] = (void *)dev4_EnumObjects, [5] = (void *)dev5_GetProperty,
    [6] = (void *)dev6_SetProperty, [7] = (void *)dev7_Acquire, [8] = (void *)dev8_Unacquire,
    [9] = (void *)dev9_GetDeviceState, [10] = (void *)dev10_GetDeviceData, [11] = (void *)dev11_SetDataFormat,
    [13] = (void *)dev13_SetCooperativeLevel, [15] = (void *)dev15_GetDeviceInfo, [25] = (void *)dev25_Poll,
};
static long WINAPI di_create_device_hook(void *self, const void *guid, void **out, void *outer) {
    long r = di_create_device_real(self, guid, out, outer);
    logm("dinput: CreateDevice -> %x\n", (unsigned)r, 0, 0, 0);
    dinput_guid_log("dinput:   device", guid);
    if (r >= 0 && out && *out) {
        void **vt = *(void ***)*out;
        for (int i = 0; i < 32; ++i) if (dev_hooks[i] && vt[i] != dev_hooks[i]) {
            DWORD old;
            if (!dev_real[i]) dev_real[i] = vt[i];
            VirtualProtect(&vt[i], 4, PAGE_READWRITE, &old);
            vt[i] = dev_hooks[i];
            VirtualProtect(&vt[i], 4, old, &old);
        }
    }
    return r;
}
static void dinput_log_install(void *di) {
    void **vt = *(void ***)di;
    DWORD old;
    if (vt[3] != (void *)di_create_device_hook) {
        di_create_device_real = (di_create_device_fn)vt[3];
        VirtualProtect(&vt[3], 4, PAGE_READWRITE, &old); vt[3] = (void *)di_create_device_hook; VirtualProtect(&vt[3], 4, old, &old);
    }
    if (vt[4] != (void *)di_enum_hook) {
        di_enum_real = (di_enum_fn)vt[4];
        VirtualProtect(&vt[4], 4, PAGE_READWRITE, &old); vt[4] = (void *)di_enum_hook; VirtualProtect(&vt[4], 4, old, &old);
    }
}
