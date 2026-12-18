// Port-side oracle trace: the same binary format and pinning rules as the
// original-game recorder (tools/recorder/recorder.c, decoded by
// tools/rectrace.py), so `rectrace.py compare --port` can line this host up
// against a recording of th175 itself.
//
// Include right after the Squirrel headers and before any host code: the
// macros at the end route the host's sq_newclosure/set/rawset/newslot/
// arrayappend/call/wakeupvm through the tracer, matching the SquirrelAPI slots
// the recorder patches in the original. Squirrel's own sources and sqstdlib
// are separate translation units and stay untraced, like lang_squirrel.
#pragma once
#include <squirrel.h>
#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <strings.h>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace th175_trace {

enum {
    TAG_FRAME = 1, TAG_MODULE, TAG_NATIVE_DEF, TAG_EXPORT, TAG_EXPORT_DEF,
    TAG_NCALL, TAG_NRET, TAG_SET, TAG_CALL, TAG_CALLRET, TAG_WAKE, TAG_WAKERET,
};
enum : unsigned { NF_CLOCK = 2, NF_CONST = 4, NF_STREAM = 16, NF_RESOURCE = 32, NF_LOADCLEAR = 64 };

struct Native { SQFUNCTION fn; std::string name; unsigned flags; int value; };
struct Stream { std::vector<unsigned> bits; std::vector<char> types; size_t cursor = 0; };
struct KeyEvent { unsigned frame, vk, hold; };

struct KeyQueries {
    static constexpr unsigned focus = 512;
    struct Sample { unsigned frame, ordinal, value; };
    struct Channel {
        std::vector<Sample> changes;
        size_t cursor = 0;
        unsigned frame = 0, ordinal = 0, value = 0;
    };
    std::array<Channel, focus + 1> channels;
    bool enabled = false;
    unsigned total = 0, consumed = 0, carried = 0;

    bool parse(const char *line) {
        const char *end = line + strlen(line);
        auto skip_space = [&] { while (line != end && isspace((unsigned char)*line)) ++line; };
        skip_space();
        if (line == end) return true;  // K marker, also valid for an empty stream
        unsigned fields[4];
        for (unsigned &field : fields) {
            auto result = std::from_chars(line, end, field);
            if (result.ec != std::errc{} || (result.ptr != end && !isspace((unsigned char)*result.ptr))) return false;
            line = result.ptr;
            skip_space();
        }
        const auto [frame, channel, ordinal, value] = fields;
        if (line != end || channel > focus || !ordinal || value > (channel == focus ? 1u : 0xffffu) || total >= (1u << 20)) return false;
        auto &changes = channels[channel].changes;
        if (!changes.empty()) {
            const auto &last = changes.back();
            if (frame < last.frame || (frame == last.frame && ordinal <= last.ordinal)) return false;
        }
        changes.push_back({frame, ordinal, value});
        ++total;
        return true;
    }

    unsigned read(unsigned channel, unsigned frame) {
        auto &s = channels[channel];
        if (s.frame != frame) { s.frame = frame; s.ordinal = 0; }
        ++s.ordinal;
        while (s.cursor < s.changes.size()) {
            const auto &change = s.changes[s.cursor];
            if (change.frame > frame || (change.frame == frame && change.ordinal > s.ordinal)) break;
            if (change.frame != frame || change.ordinal != s.ordinal) ++carried;
            ++consumed;
            s.value = change.value;
            ++s.cursor;
        }
        return s.value;
    }
};

struct State {
    bool on = false, replay = false;
    bool use_liquid_streams = true;
    // --record-input: the music room spectrum keeps the host's own value instead of the
    // pinned -100, and the host writes each value into the key script as an S line, so
    // the original replays the same values (otherwise a recorded session shows no bars).
    bool live_spectrum = false;
    bool pads_recorded = false;             // the replay script has controller states (PAD lines)
    // XInput states by slot (PAD, PAD1-PAD3 lines), one per frame the controller
    // is connected, in frame order; a frame without a line reads as not connected.
    struct PadFrame { unsigned frame; unsigned char state[16]; };
    std::vector<PadFrame> pad_frames[4];
    // DirectInput controllers of the replay (DIDEV, DI lines): each controller's
    // DIDEVICEINSTANCEA and, per controller and IDirectInputDevice8 method, the
    // results that changed, by call number (tools/recorder/dinput_replay.h).
    struct DiResult { unsigned call; uint32_t hr; std::vector<unsigned char> data; };
    std::vector<std::vector<unsigned char>> di_devices;
    std::map<std::pair<unsigned, unsigned>, std::vector<DiResult>> di_results;
    std::map<std::pair<unsigned, unsigned>, unsigned> di_calls;
    FILE *out = nullptr;
    std::vector<unsigned char> buf;
    unsigned frame = 0;
    int depth = 0;
    std::vector<Native> natives;
    std::map<std::pair<SQFUNCTION, std::string>, unsigned> wrapped;   // the host re-registers per instance class
    int unnamed = -1;                       // last native created without a name on the stack
    int transparent_scope = 0;              // >0 while registering lang_squirrel-equivalent natives
    std::unordered_map<uintptr_t, unsigned> ids;
    std::unordered_map<uintptr_t, unsigned> user_ids;
    unsigned next_id = 1;
    int resource_requests = 0;
    // Replay input (same script format as tools/run_recorder.py --input).
    std::vector<KeyEvent> keys;
    KeyQueries key_queries;
    bool held[256] = {};
    bool unfocused = false;
    std::unordered_map<std::string, Stream> streams;
    // Shadow check: for natives the host implements, the recorded result still
    // wins, but each disagreement with the host's own result is counted.
    struct Shadow { unsigned long long calls = 0, mismatches = 0; unsigned first = 0; };
    std::map<std::string, Shadow> shadow;
};
inline State &state() { static State s; return s; }

// Natives that lang_squirrel3.1.avs registers itself: the recorder never wraps
// them, so they are transparent here (their inner API calls still count).
inline bool transparent(const std::string &name) {
    static const std::set<std::string> names = {"_copy_table", "_dump", "_exec", "_force_release", "_get_refcount", "newthread", "_restore"};
    return names.count(name) != 0;
}

// Use recorded "S" lines for external inputs, with constants for audio clocks
// when a recording does not supply them.
struct StreamRule { const char *name; char type; unsigned pinned; bool pin; };
inline const std::vector<StreamRule> &stream_rules() {
    static const std::vector<StreamRule> rules = {
        {"_audio_get_position", 'f', 0x00000000u, true},
        {"_audio_get_freqamount", 'f', 0xC2C80000u, true},
        {"_audio_get_looptimes", 'i', 0, true},
        {"_system_get_systemmetrics", 'i', 0, false},
        {"_liquid_hitcount", 'i', 0, false},
        {"_liquid_kill", 'i', 0, false},
        {"_liquid_hittest", 'i', 0, false},
        {"_liquid_get_dynamiccount", 'i', 0, false},
        {"_liquid_get_staticcount", 'i', 0, false},
        {"getevent", 'b', 0, false},  // PLang can read an uninitialized event byte
    };
    return rules;
}

inline void flush() {
    auto &s = state();
    if (s.out && !s.buf.empty()) fwrite(s.buf.data(), 1, s.buf.size(), s.out);
    s.buf.clear();
}
inline void raw(const void *p, size_t n) {
    auto &s = state();
    const unsigned char *b = (const unsigned char *)p;
    s.buf.insert(s.buf.end(), b, b + n);
    if (s.buf.size() > (4u << 20)) flush();
}
inline void u8(unsigned v) { unsigned char b = (unsigned char)v; raw(&b, 1); }
inline void u16(unsigned v) { unsigned short b = (unsigned short)v; raw(&b, 2); }
inline void u32(unsigned v) { raw(&v, 4); }
inline void str(const char *p, size_t cap) {
    size_t n = 0; if (p) while (p[n] && n < cap) ++n;
    u16((unsigned)n); raw(p, n);
}

inline unsigned obj_id(uintptr_t p, bool user_pointer) {
    auto &s = state();
    auto &ids = user_pointer ? s.user_ids : s.ids;
    auto it = ids.find(p);
    if (it != ids.end()) return it->second;
    ids[p] = s.next_id;
    return s.next_id++;
}
inline void forget(void *p) { if (state().on && p) state().ids.erase((uintptr_t)p); }

inline void value(HSQUIRRELVM v, SQInteger i) {
    unsigned ty = (unsigned)sq_gettype(v, i) & 0xFFFFFF;
    switch (ty) {
    case 0x1: u8(0); return;
    case 0x2: { SQInteger x = 0; sq_getinteger(v, i, &x); u8(1); u32((unsigned)x); return; }
    case 0x4: { SQFloat x = 0; sq_getfloat(v, i, &x); unsigned b; memcpy(&b, &x, 4); u8(2); u32(b); return; }
    case 0x8: { SQBool x = 0; sq_getbool(v, i, &x); u8(3); u8(x != 0); return; }
    case 0x10: { const SQChar *x = nullptr; sq_getstring(v, i, &x); u8(4); str(x, 240); return; }
    default: {
        HSQOBJECT o; sq_resetobject(&o);
        if (SQ_FAILED(sq_getstackobj(v, i, &o))) { u8(6); u32(ty); return; }
        const bool user_pointer = ty == _RT_USERPOINTER;
        const auto pointer = user_pointer ? (uintptr_t)o._unVal.pUserPointer : (uintptr_t)o._unVal.pRefCounted;
        u8(5); u32(ty); u32(obj_id(pointer, user_pointer));
        return;
    }
    }
}

inline void def(unsigned id, const std::string &name) {
    u8(TAG_NATIVE_DEF); u16(id); u8(0); u32(0); str(name.c_str(), 80);
}

inline SQInteger dispatch(size_t i, HSQUIRRELVM v);
template <size_t I> SQInteger trampoline(HSQUIRRELVM v) { return dispatch(I, v); }
template <size_t... I> std::array<SQFUNCTION, sizeof...(I)> make_trampolines(std::index_sequence<I...>) { return {{&trampoline<I>...}}; }
inline const std::array<SQFUNCTION, 2048> &trampolines() {
    static const auto table = make_trampolines(std::make_index_sequence<2048>{});
    return table;
}

// A recorded value replaces the native's result; 'k' (a replay's "keep the
// game's own result") leaves it, 'n' is null.
inline void push_override(HSQUIRRELVM v, char type, unsigned bits) {
    if (type == 'k') return;
    sq_pop(v, 1);
    if (type == 'n') { sq_pushnull(v); return; }
    if (type == 'f') { SQFloat f; memcpy(&f, &bits, 4); sq_pushfloat(v, f); }
    else if (type == 'b') sq_pushbool(v, bits != 0);
    else sq_pushinteger(v, (SQInteger)bits);
}

inline SQInteger dispatch(size_t i, HSQUIRRELVM v) {
    auto &s = state();
    // Copy: the native may register natives and reallocate s.natives.
    const SQFUNCTION fn = s.natives[i].fn;
    SQInteger top = sq_gettop(v);
    // Off only while the host runs code of its own in the VM (an --autoplay agent):
    // its native calls leave no records and take no object ids.
    const bool record = s.on;
    if (record) {
        u8(TAG_NCALL); u16((unsigned)i); u8((unsigned)s.depth); u8((unsigned)top);
        for (SQInteger k = 1; k <= top && k <= 32; ++k) value(v, k);
    }
    ++s.depth;
    SQInteger r = fn(v);
    --s.depth;
    const unsigned flags = s.natives[i].flags;
    const int val = s.natives[i].value;
    if (r == 1 && (flags & NF_CLOCK)) push_override(v, 'i', 1000000u + s.frame * 50u / 3u);
    else if (r == 1 && (flags & NF_CONST)) push_override(v, 'i', (unsigned)val);
    else if (r == 1 && (flags & NF_STREAM)) {
        const StreamRule &rule = stream_rules()[(size_t)val];
        auto found = s.streams.find(rule.name);
        if (found != s.streams.end() && found->second.cursor < found->second.bits.size()) {
            Stream &st = found->second;
            if ((rule.type == 'b' || rule.type == 'i') && st.types[st.cursor] != 'k' && st.types[st.cursor] != 'n') {
                SQInteger mine = 0; SQBool b = SQFalse;
                if (sq_gettype(v, -1) == OT_BOOL) { sq_getbool(v, -1, &b); mine = b ? 1 : 0; } else sq_getinteger(v, -1, &mine);
                auto &sh = s.shadow[rule.name]; ++sh.calls;
                if ((unsigned)mine != st.bits[st.cursor]) { if (!sh.mismatches) sh.first = s.frame; ++sh.mismatches; }
            }
            push_override(v, st.types[st.cursor], st.bits[st.cursor]);
            ++st.cursor;
        } else if (rule.pin && !(s.live_spectrum && std::string(rule.name) == "_audio_get_freqamount")) push_override(v, rule.type, rule.pinned);
    }
    if (flags & NF_RESOURCE) ++s.resource_requests;
    if (flags & NF_LOADCLEAR) s.resource_requests = 0;
    if (record) {
        u8(TAG_NRET); u16((unsigned)i); u32((unsigned)r);
        if (r == 1) value(v, -1);
    }
    return r;
}

inline unsigned flags_for(const std::string &name, int &val) {
    unsigned f = 0;
    if (name == "_system_get_time") f |= NF_CLOCK;
    if (name == "_system_get_updatefps" || name == "_system_get_renderfps") { f |= NF_CONST; val = 60; }
    if (name == "_composition_create_resource") f |= NF_RESOURCE;
    if (name == "_composition_clear_delayloadstatus") f |= NF_LOADCLEAR;
    if (!state().use_liquid_streams && name.compare(0, 8, "_liquid_") == 0) return f;
    const auto &rules = stream_rules();
    for (size_t k = 0; k < rules.size(); ++k) if (name == rules[k].name) { f |= NF_STREAM; val = (int)k; }
    return f;
}

// ---- traced Squirrel API (the macros below route host code here) ----

inline void newclosure(HSQUIRRELVM v, SQFUNCTION fn, SQUnsignedInteger nfree) {
    auto &s = state();
    if (!s.on) { sq_newclosure(v, fn, nfree); return; }
    std::string name;
    if (((unsigned)sq_gettype(v, -1) & 0xFFFFFF) == 0x10) { const SQChar *p = nullptr; sq_getstring(v, -1, &p); if (p) name = p; }
    if (s.transparent_scope || transparent(name)) { sq_newclosure(v, fn, nfree); return; }
    if (!name.empty()) {
        auto known = s.wrapped.find({fn, name});
        if (known != s.wrapped.end()) { s.unnamed = -1; sq_newclosure(v, trampolines()[known->second], nfree); return; }
    }
    if (s.natives.size() >= trampolines().size()) {
        fprintf(stderr, "th175_trace: native table full, %s is untraced\n", name.c_str());
        sq_newclosure(v, fn, nfree); return;
    }
    int val = 0;
    unsigned id = (unsigned)s.natives.size();
    s.natives.push_back({fn, name, flags_for(name, val), val});
    if (!name.empty()) s.wrapped[{fn, name}] = id;
    s.unnamed = name.empty() ? (int)id : -1;
    def(id, name);
    sq_newclosure(v, trampolines()[id], nfree);
}

inline void write(unsigned kind, HSQUIRRELVM v, SQInteger idx, bool has_key) {
    auto &s = state();
    if (!s.on) return;
    // A native created without a name gets the key it is first stored under.
    if (has_key && s.unnamed >= 0 && ((unsigned)sq_gettype(v, -1) & 0xFFFFFF) == 0x200 &&
        ((unsigned)sq_gettype(v, -2) & 0xFFFFFF) == 0x10) {
        const SQChar *k = nullptr; sq_getstring(v, -2, &k);
        Native &e = s.natives[(size_t)s.unnamed];
        e.name = k ? k : "";
        s.wrapped[{e.fn, e.name}] = (unsigned)s.unnamed;
        int val = 0; e.flags = flags_for(e.name, val); e.value = val;
        if (transparent(e.name)) e.flags = 0;
        def((unsigned)s.unnamed, e.name);
        s.unnamed = -1;
    }
    u8(TAG_SET); u8(kind); u8((unsigned)s.depth);
    value(v, idx);
    if (has_key) value(v, -2);
    value(v, -1);
}
inline SQRESULT set(HSQUIRRELVM v, SQInteger idx) { write(0, v, idx, true); return sq_set(v, idx); }
inline SQRESULT rawset(HSQUIRRELVM v, SQInteger idx) { write(1, v, idx, true); return sq_rawset(v, idx); }
inline SQRESULT newslot(HSQUIRRELVM v, SQInteger idx, SQBool st) { write(2, v, idx, true); return sq_newslot(v, idx, st); }
inline SQRESULT arrayappend(HSQUIRRELVM v, SQInteger idx) { write(3, v, idx, false); return sq_arrayappend(v, idx); }

inline SQRESULT call(HSQUIRRELVM v, SQInteger params, SQBool retval, SQBool raise) {
    auto &s = state();
    if (!s.on) return sq_call(v, params, retval, raise);
    u8(TAG_CALL); u8((unsigned)s.depth); value(v, -(params + 1)); u8((unsigned)params);
    for (SQInteger i = params; i >= 1 && i <= 32; --i) value(v, -i);
    SQRESULT r = sq_call(v, params, retval, raise);
    u8(TAG_CALLRET); u32((unsigned)r); u8(retval && SQ_SUCCEEDED(r));
    if (retval && SQ_SUCCEEDED(r)) value(v, -1);
    return r;
}
inline SQRESULT wakeupvm(HSQUIRRELVM v, SQBool resumedret, SQBool retval, SQBool raise, SQBool throwerror) {
    auto &s = state();
    if (!s.on) return sq_wakeupvm(v, resumedret, retval, raise, throwerror);
    u8(TAG_WAKE); u8(resumedret != 0);
    if (resumedret) value(v, -1);
    SQRESULT r = sq_wakeupvm(v, resumedret, retval, raise, throwerror);
    u8(TAG_WAKERET); u32((unsigned)r);
    return r;
}

// ---- frames and replay input ----

// Natives registered inside this scope stand in for lang_squirrel's own
// (e.g. the sqstdio `file` class) and stay untraced, as in the original.
struct TransparentScope {
    TransparentScope() { ++state().transparent_scope; }
    ~TransparentScope() { --state().transparent_scope; }
};

inline void begin_frame() {
    auto &s = state();
    ++s.frame;
    if (s.replay && !s.key_queries.enabled) {
        memset(s.held, 0, sizeof s.held);
        s.unfocused = false;
        for (const auto &k : s.keys) {
            if (s.frame < k.frame || s.frame >= k.frame + k.hold) continue;
            if (k.vk == 0x100) s.unfocused = true; else s.held[k.vk & 0xFF] = true;
        }
    }
    if (!s.on) return;
    u8(TAG_FRAME); u32(s.frame);
    if (s.frame % 600 == 0) { flush(); if (s.out) fflush(s.out); }
}

inline unsigned key_code(const std::string &k) {
    static const std::pair<const char *, unsigned> names[] = {
        {"UP", 0x26}, {"DOWN", 0x28}, {"LEFT", 0x25}, {"RIGHT", 0x27}, {"ENTER", 0x0D}, {"ESC", 0x1B},
        {"SPACE", 0x20}, {"SHIFT", 0x10}, {"LSHIFT", 0xA0}, {"CTRL", 0x11}, {"TAB", 0x09}, {"UNFOCUS", 0x100},
    };
    if (k.size() == 1 && isalnum((unsigned char)k[0])) return (unsigned)toupper((unsigned char)k[0]);
    if (k.size() > 2 && k[0] == '0' && k[1] == 'x') return (unsigned)strtoul(k.c_str() + 2, nullptr, 16) & 0xFF;
    if ((k[0] == 'F' || k[0] == 'f') && k.size() <= 3) { unsigned x = (unsigned)atoi(k.c_str() + 1); if (x >= 1 && x <= 12) return 0x6F + x; }
    for (const auto &n : names) if (strcasecmp(k.c_str(), n.first) == 0) return n.second;
    return 0;
}

inline std::vector<unsigned char> hex_bytes(const char *hex) {
    std::vector<unsigned char> out;
    if (hex[0] == '-' && !hex[1]) return out;
    for (size_t i = 0; hex[i] && hex[i + 1]; i += 2) { char b[3] = {hex[i], hex[i + 1], 0}; out.push_back((unsigned char)strtoul(b, nullptr, 16)); }
    return out;
}

inline bool load_replay(const char *path) {
    auto &s = state();
    FILE *f = fopen(path, "r");
    if (!f) return false;
    char *line = nullptr; size_t room = 0;
    struct Free { char *&p; ~Free() { free(p); } } release{line};
    while (getline(&line, &room, f) > 0) {
        const char *start = line;
        while (isspace((unsigned char)*start)) ++start;
        if (!strncmp(start, "DIDEV ", 6) || !strncmp(start, "DI ", 3)) {
            std::vector<std::string> w; std::string word;
            for (const char *c = start; ; ++c) {
                if (!*c || isspace((unsigned char)*c)) { if (!word.empty()) w.push_back(word); word.clear(); if (!*c) break; }
                else word += *c;
            }
            bool ok = w[0] == "DIDEV" ? w.size() == 3 && strtoul(w[1].c_str(), nullptr, 10) == s.di_devices.size() : w.size() == 6;
            if (!ok) { fprintf(stderr, "invalid DirectInput line in %s: %s", path, line); fclose(f); return false; }
            if (w[0] == "DIDEV") s.di_devices.push_back(hex_bytes(w[2].c_str()));
            else s.di_results[{(unsigned)strtoul(w[1].c_str(), nullptr, 10), (unsigned)strtoul(w[2].c_str(), nullptr, 10)}]
                     .push_back({(unsigned)strtoul(w[3].c_str(), nullptr, 10), (uint32_t)strtoul(w[4].c_str(), nullptr, 16), hex_bytes(w[5].c_str())});
            continue;
        }
        if (start[0] == 'K' && (start[1] == '\0' || isspace((unsigned char)start[1]))) {
            s.key_queries.enabled = true;
            if (!s.key_queries.parse(start + 1)) {
                fprintf(stderr, "invalid exact keyboard replay sample in %s\n", path);
                fclose(f);
                return false;
            }
            continue;
        }
        char a[64] = {}, b[64] = {}, c[64] = {}, d[64] = {};
        int n = sscanf(line, "%63s %63s %63s %63s", a, b, c, d);
        if (n < 2 || a[0] == '#') continue;
        if (strcmp(a, "S") == 0 && n == 4) {
            Stream &st = s.streams[b];
            st.types.push_back(c[0]);
            st.bits.push_back(c[0] == 'f' ? (unsigned)strtoul(d, nullptr, 16) : (unsigned)strtol(d, nullptr, 10));
            continue;
        }
        if (strncasecmp(b, "PAD", 3) == 0 && (b[3] == '\0' || (b[3] >= '1' && b[3] <= '3' && b[4] == '\0'))) {
            if (n < 3 || strlen(c) != 32) { fprintf(stderr, "invalid controller line in %s: %s", path, line); fclose(f); return false; }
            unsigned slot = b[3] ? (unsigned)(b[3] - '0') : 0;
            State::PadFrame p{(unsigned)strtoul(a, nullptr, 10), {}};
            for (int i = 0; i < 16; ++i) { char hex[3] = {c[i * 2], c[i * 2 + 1], 0}; p.state[i] = (unsigned char)strtoul(hex, nullptr, 16); }
            s.pad_frames[slot].push_back(p);
            s.pads_recorded = true;
            continue;
        }
        unsigned vk = key_code(b);
        if (vk) s.keys.push_back({(unsigned)strtoul(a, nullptr, 10), vk, n >= 3 ? (unsigned)strtoul(c, nullptr, 10) : 2u});
    }
    fclose(f);
    for (auto &frames : s.pad_frames)
        std::stable_sort(frames.begin(), frames.end(), [](const State::PadFrame &x, const State::PadFrame &y) { return x.frame < y.frame; });
    s.replay = true;
    return true;
}

// The next call of a DirectInput method on a replayed controller, answered as
// the recorder plays it back: the last recorded result whose call number is not
// past this call's; null when the recording has none (the recorder returns E_FAIL).
inline const State::DiResult *di_answer(unsigned device, unsigned method) {
    auto &s = state();
    unsigned call = s.di_calls[{device, method}]++;
    auto it = s.di_results.find({device, method});
    if (it == s.di_results.end()) return nullptr;
    const State::DiResult *found = nullptr;
    for (const auto &r : it->second) { if (r.call > call) break; found = &r; }
    return found;
}

// The controller state a replay gives a slot for a frame (XInputGetState as the
// recorder plays it back): false when the slot is not connected then.
inline bool pad_state(unsigned slot, unsigned frame, unsigned char out[16]) {
    if (slot > 3) return false;
    const auto &frames = state().pad_frames[slot];
    auto it = std::lower_bound(frames.begin(), frames.end(), frame, [](const State::PadFrame &p, unsigned f) { return p.frame < f; });
    if (it == frames.end() || it->frame != frame) return false;
    memcpy(out, it->state, 16);
    return true;
}

// Scan argv for --trace PATH / --replay PATH before the VM exists, so every
// native is wrapped at registration.
inline bool configure(int argc, char **argv) {
    auto &s = state();
    for (int i = 1; i + 1 < argc; ++i) {
        if (!strcmp(argv[i], "--trace")) {
            s.out = fopen(argv[i + 1], "wb");
            if (!s.out) { fprintf(stderr, "cannot open trace %s\n", argv[i + 1]); continue; }
            s.on = true;
            raw("TH175REC", 8); u32(1);
            u8(TAG_MODULE); u8(0); u32(0); u32(0); str("host", 39);
        } else if (!strcmp(argv[i], "--replay")) {
            if (!load_replay(argv[i + 1])) {
                fprintf(stderr, "cannot load replay %s\n", argv[i + 1]);
                return false;
            }
        }
    }
    return true;
}
inline void finish() {
    auto &s = state();
    for (auto &e : s.shadow)
        fprintf(stderr, "SHADOW %s calls=%llu mismatches=%llu first_frame=%u\n", e.first.c_str(), e.second.calls, e.second.mismatches, e.second.first);
    if (s.key_queries.enabled)
        fprintf(stderr, "KEY_REPLAY changes=%u carried=%u remaining=%u\n", s.key_queries.consumed, s.key_queries.carried, s.key_queries.total-s.key_queries.consumed);
    if (!s.out) return;
    flush(); fclose(s.out); s.out = nullptr;
}

} // namespace th175_trace

// Object ids name lifetimes: Squirrel is built with SQ_EXCLUDE_DEFAULT_MEMFUNCTIONS
// and frees through here, so a reused address gets a fresh id.
#ifdef SQ_EXCLUDE_DEFAULT_MEMFUNCTIONS
// Bytes the Squirrel VM holds (reported by the host's --memstat).
inline long long &squirrel_bytes() { static long long bytes = 0; return bytes; }
void *sq_vm_malloc(SQUnsignedInteger size) { squirrel_bytes() += (long long)size; return malloc(size); }
void *sq_vm_realloc(void *p, SQUnsignedInteger old, SQUnsignedInteger size) {
    squirrel_bytes() += (long long)size - (long long)old;
    void *q = realloc(p, size);
    if (q != p) th175_trace::forget(p);
    return q;
}
void sq_vm_free(void *p, SQUnsignedInteger size) { squirrel_bytes() -= (long long)size; th175_trace::forget(p); free(p); }
#endif

#define sq_newclosure th175_trace::newclosure
#define sq_set th175_trace::set
#define sq_rawset th175_trace::rawset
#define sq_newslot th175_trace::newslot
#define sq_arrayappend th175_trace::arrayappend
#define sq_call th175_trace::call
#define sq_wakeupvm th175_trace::wakeupvm
