/* Optional replay barrier for the dedicated liquid worker on this game build. */
static int liquid_frame_sync;
static unsigned liquid_wait_epoch, liquid_worker_event;
static unsigned liquid_frame_barriers, liquid_extra_barriers;
typedef int (__attribute__((thiscall)) *liquid_event_fn)(void *);
static liquid_event_fn liquid_wait_real, liquid_signal_real;

static int liquid_is_event(void *self) {
    return liquid_base && (unsigned)self == liquid_word(0xfeb00);
}

static int __attribute__((thiscall)) liquid_wait_hook(void *self) {
    unsigned caller = (unsigned)__builtin_return_address(0) - liquid_base;
    /* The worker waits once at startup and again after each unlocked batch. */
    if (liquid_is_event(self) && (caller == 0x18e0 || caller == 0x1b50)) {
        __atomic_add_fetch(&liquid_wait_epoch, 1, __ATOMIC_RELEASE);
        __atomic_store_n(&liquid_worker_event, (unsigned)self, __ATOMIC_RELEASE);
    }
    return liquid_wait_real(self);
}

static void liquid_barrier_timeout(unsigned caller) {
    logm("liquid frame sync: worker timeout at frame %u, caller %x\n", frame, caller, 0, 0);
    ExitProcess(20);
}

static int __attribute__((thiscall)) liquid_signal_hook(void *self) {
    unsigned caller = (unsigned)__builtin_return_address(0) - liquid_base;
    int frame_signal = caller == 0x1ca1; /* avs_interactive */
    /* Initialization, queue back-pressure and world resize use the same worker. */
    int extra_signal = caller == 0x1376 || caller == 0x28b3 || caller == 0x3111;
    if (!liquid_is_event(self) || (!frame_signal && !extra_signal)) return liquid_signal_real(self);

    DWORD start = GetTickCount();
    while (__atomic_load_n(&liquid_worker_event, __ATOMIC_ACQUIRE) != (unsigned)self) {
        if (GetTickCount() - start >= 5000) liquid_barrier_timeout(caller);
        Sleep(1);
    }
    unsigned before = __atomic_load_n(&liquid_wait_epoch, __ATOMIC_ACQUIRE);
    /* The event retains a signal delivered just before the worker calls Wait. */
    int result = liquid_signal_real(self);
    while (__atomic_load_n(&liquid_wait_epoch, __ATOMIC_ACQUIRE) == before) {
        if (GetTickCount() - start >= 5000) liquid_barrier_timeout(caller);
        Sleep(1);
    }
    if (frame_signal) ++liquid_frame_barriers;
    else ++liquid_extra_barriers;
    return result;
}

static int liquid_install_frame_sync(void) {
    liquid_event_fn *slots = (liquid_event_fn *)(game_base + 0x6d3f4 + 0xc);
    if ((unsigned)slots[0] != game_base + 0x19110 || (unsigned)slots[1] != game_base + 0x19220) return 0;
    DWORD old;
    if (!VirtualProtect(slots, 2 * sizeof(*slots), PAGE_READWRITE, &old)) return 0;
    liquid_wait_real = slots[0];
    liquid_signal_real = slots[1];
    slots[0] = liquid_wait_hook;
    slots[1] = liquid_signal_hook;
    VirtualProtect(slots, 2 * sizeof(*slots), old, &old);
    return 1;
}
