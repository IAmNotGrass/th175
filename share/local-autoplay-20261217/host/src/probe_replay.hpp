// Plays a replay of the original (.th175r, the replay mod's format: notes/25,
// tools/recorder/replay.h) directly, as th175rec.exe does when a replay is
// dropped on it: the keys, controllers and environment results it recorded go
// to the same places an input script's lines go (probe_trace.hpp load_replay),
// its starting saves become the run's saves, and its vspace entity bounds (VBND)
// start new entities as they started in the original.
//
// What is fed back is what the recorder feeds back. Recorded liquid results
// (replays recorded without the liquid frame sync) are kept like an input
// script's S lines; replays recorded with it carry none, and the host's solver
// answers, as the original does under the frame sync (notes/27).
#pragma once
#include <algorithm>
#include <cstdint>
#include <map>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace th175_replay {

struct Save { std::string name; bool absent = false, embedded = false; std::vector<unsigned char> data; };
struct GameFile { std::string name; uint64_t size = 0; unsigned char sha256[32] = {}; };
struct Bounds { uint32_t frame, argument; int32_t bounds[4]; };

struct Replay {
    bool loaded = false;
    unsigned format = 0, recorder = 0, pins = 0, frames = 0, flags = 0;
    std::vector<GameFile> game;
    std::vector<Save> saves;
    std::vector<Bounds> vbnd;
    bool has_vbnd = false;
    unsigned sync_interval = 0;
    std::vector<uint32_t> sync;
};
inline Replay &loaded() { static Replay r; return r; }

// Pins the host always behaves as (notes/21): loads, clock, fps, random, globals, cursor.
constexpr unsigned PINS_REQUIRED = 0x3F;
constexpr unsigned PIN_NODINPUT = 0x40;

inline uint32_t crc32(const unsigned char *p, size_t n) {
    static uint32_t table[256];
    static bool ready = false;
    if (!ready) {
        for (uint32_t i = 0; i < 256; ++i) { uint32_t c = i; for (int k = 0; k < 8; ++k) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1; table[i] = c; }
        ready = true;
    }
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; ++i) c = table[(c ^ p[i]) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

struct Reader {
    const unsigned char *p, *end;
    bool bad = false;
    const unsigned char *take(size_t n) { if ((size_t)(end - p) < n) { bad = true; p = end; return nullptr; } const unsigned char *q = p; p += n; return q; }
    unsigned u8() { auto q = take(1); return q ? q[0] : 0; }
    unsigned u16() { auto q = take(2); return q ? (unsigned)(q[0] | q[1] << 8) : 0; }
    uint32_t u32() { auto q = take(4); uint32_t v = 0; if (q) memcpy(&v, q, 4); return v; }
    uint64_t u64() { auto q = take(8); uint64_t v = 0; if (q) memcpy(&v, q, 8); return v; }
    uint32_t var() {
        uint32_t v = 0;
        for (int shift = 0; shift < 35; shift += 7) { unsigned b = u8(); if (bad) return 0; v |= (uint32_t)(b & 0x7F) << shift; if (!(b & 0x80)) return v; }
        bad = true; return 0;
    }
    std::string str() { unsigned n = u16(); auto q = take(n); return q ? std::string((const char *)q, n) : std::string(); }
};

inline int32_t unzigzag(uint32_t z) { return (int32_t)((z >> 1) ^ (0u - (z & 1))); }

inline bool lz4_block(const unsigned char *src, size_t n, std::vector<unsigned char> &out, size_t size) {
    out.clear(); out.reserve(size);
    size_t i = 0;
    while (i < n) {
        unsigned t = src[i++];
        size_t lit = t >> 4;
        if (lit == 15) for (;;) { if (i >= n) return false; unsigned c = src[i++]; lit += c; if (c != 255) break; }
        if (lit > n - i || out.size() + lit > size) return false;
        out.insert(out.end(), src + i, src + i + lit); i += lit;
        if (i == n) break;
        if (n - i < 2) return false;
        size_t off = src[i] | src[i + 1] << 8; i += 2;
        size_t ml = t & 15;
        if (ml == 15) for (;;) { if (i >= n) return false; unsigned c = src[i++]; ml += c; if (c != 255) break; }
        ml += 4;
        if (!off || off > out.size() || out.size() + ml > size) return false;
        for (size_t k = 0; k < ml; ++k) out.push_back(out[out.size() - off]);
    }
    return out.size() == size;
}

// Reads `path` into th175_trace::state() (keys, controllers, DirectInput,
// result streams) and loaded() (game version, saves, bounds, sync hashes).
inline bool load(const char *path, std::string &error) {
    auto &s = th175_trace::state();
    auto &rp = loaded();
    std::vector<unsigned char> d;
    {
        FILE *f = fopen(path, "rb");
        if (!f) { error = "cannot open"; return false; }
        unsigned char chunk[1 << 16]; size_t got;
        while ((got = fread(chunk, 1, sizeof chunk, f)) > 0) d.insert(d.end(), chunk, chunk + got);
        fclose(f);
    }
    if (d.size() < 12 || memcmp(d.data(), "TH175RPL", 8)) { error = "not a th175 replay file"; return false; }
    memcpy(&rp.format, d.data() + 8, 4);
    if (rp.format != 1 && rp.format != 2) { error = "unsupported format version " + std::to_string(rp.format); return false; }
    struct Pad { unsigned frame, slot; bool connected; unsigned char state[16]; };
    std::vector<Pad> pads;
    bool info = false, ended = false;
    size_t p = 12;
    while (p < d.size()) {
        if (p + 8 > d.size()) { error = "truncated chunk header"; return false; }
        char tag[5] = {}; memcpy(tag, d.data() + p, 4);
        uint32_t n; memcpy(&n, d.data() + p + 4, 4);
        if (n > d.size() - p - 8) { error = std::string("truncated ") + tag + " chunk"; return false; }
        Reader r{d.data() + p + 8, d.data() + p + 8 + n};
        std::string t(tag);
        if (t == "END ") {
            uint32_t want = r.u32();
            if (n != 4 || want != crc32(d.data(), p)) { error = "checksum mismatch (damaged file)"; return false; }
            if (p + 12 != d.size()) { error = "data after END"; return false; }
            ended = true; break;
        }
        if (t == "INFO") {
            rp.recorder = r.u32(); rp.pins = r.u32(); rp.frames = r.u32(); rp.flags = r.u32();
            for (int k = 0; k < 6; ++k) r.u16();
            info = true;
        } else if (t == "GAME") {
            for (uint32_t k = 0, count = r.u32(); k < count && !r.bad; ++k) {
                GameFile g; g.name = r.str(); g.size = r.u64();
                if (auto q = r.take(32)) memcpy(g.sha256, q, 32);
                rp.game.push_back(g);
            }
        } else if (t == "SAVE") {
            for (uint32_t k = 0, count = r.u32(); k < count && !r.bad; ++k) {
                Save sv; sv.name = r.str(); uint32_t size = r.u32(); r.take(32); sv.embedded = r.u8() != 0;
                sv.absent = size == 0xFFFFFFFFu;
                if (sv.embedded && !sv.absent) { if (auto q = r.take(size)) sv.data.assign(q, q + size); }
                rp.saves.push_back(std::move(sv));
            }
        } else if (t == "KEYS") {
            unsigned start = 0;
            for (uint32_t k = 0, count = r.u32(); k < count && !r.bad; ++k) {
                start += r.var(); unsigned code = r.var(), hold = r.var();
                // As an input script line "<frame> 0x<code> <hold>" / "UNFOCUS".
                unsigned vk = code == 0x100 ? 0x100 : code & 0xFF;
                if (vk) s.keys.push_back({start, vk, hold});
            }
        } else if (t == "KRAW") {
            s.key_queries.enabled = true;
            unsigned frame = 0;
            for (uint32_t k = 0, count = r.u32(); k < count && !r.bad; ++k) {
                frame += r.var();
                unsigned channel = r.var(), packed = r.u8(), ordinal, value;
                if (packed == 0x80) { ordinal = r.var(); value = r.var(); }
                else if (packed < 0x40) { ordinal = (packed >> 2) + 1; value = packed & 3; }
                else { error = "invalid KRAW sample"; return false; }
                // The u16 result is stored rotated left by one bit.
                value = (value >> 1) | ((value & 1) << 15);
                char line[64]; snprintf(line, sizeof line, " %u %u %u %u", frame, channel, ordinal, value);
                if (!s.key_queries.parse(line)) { error = "invalid or out-of-order KRAW sample"; return false; }
            }
        } else if (t == "PADS") {
            unsigned at = 0;
            for (uint32_t k = 0, count = r.u32(); k < count && !r.bad; ++k) {
                at += r.var(); unsigned sl = r.u8();
                Pad pd{at, sl & 0x7F, (sl & 0x80) != 0, {}};
                if (pd.connected) { if (auto q = r.take(16)) memcpy(pd.state, q, 16); }
                if (pd.slot > 3) { error = "invalid controller slot"; return false; }
                pads.push_back(pd);
            }
        } else if (t == "STRM") {
            std::string name = r.str();
            uint32_t calls = r.u32(), runs = r.u32();
            th175_trace::Stream &st = s.streams[name];
            for (uint32_t k = 0; k < runs && !r.bad; ++k) {
                uint32_t repeat = r.var(); char ty = (char)r.u8(); unsigned bits = 0;
                if (ty == 'i') bits = (unsigned)unzigzag(r.var());
                else if (ty == 'f') bits = r.u32();
                else if (ty == 'b') bits = r.u8() ? 1u : 0u;
                else if (ty == 's') {
                    // No host-answered native returns a string; other streams are not read.
                    r.str();
                    for (const auto &rule : th175_trace::stream_rules())
                        if (name == rule.name) { error = "string results in stream " + name; return false; }
                    ty = 'k';
                }
                else if (ty != 'n' && ty != 'k') { error = "unknown stream value type in " + name; return false; }
                if (repeat > calls || st.bits.size() + repeat > calls) { error = "stream " + name + " longer than its header"; return false; }
                st.types.insert(st.types.end(), repeat, ty);
                st.bits.insert(st.bits.end(), repeat, bits);
            }
            if (st.bits.size() != calls) { error = "stream " + name + " shorter than its header"; return false; }
        } else if (t == "VBND") {
            uint32_t ver = r.u32(), count = r.u32(), raw_n = r.u32(), method = r.u32();
            if (ver != 1 || method != 1 || raw_n != count * 24u) { error = "unsupported VBND chunk"; return false; }
            std::vector<unsigned char> raw;
            if (!lz4_block(r.p, (size_t)(r.end - r.p), raw, raw_n)) { error = "damaged VBND chunk"; return false; }
            uint32_t prev[6] = {};
            rp.vbnd.reserve(count);
            for (uint32_t i = 0; i < count; ++i) {
                uint32_t w6[6];
                for (int w = 0; w < 6; ++w) {
                    uint32_t z = 0;
                    for (int k = 0; k < 4; ++k) z |= (uint32_t)raw[(size_t)(w * 4 + k) * count + i] << (8 * k);
                    prev[w] += (uint32_t)unzigzag(z);
                    w6[w] = prev[w];
                }
                rp.vbnd.push_back({w6[0], w6[1], {(int32_t)w6[2], (int32_t)w6[3], (int32_t)w6[4], (int32_t)w6[5]}});
            }
            rp.has_vbnd = true;
            r.p = r.end;
        } else if (t == "DINP") {
            if (r.u32() != 1) { error = "unknown DINP version"; return false; }
            for (uint32_t k = 0, count = r.u32(); k < count && !r.bad; ++k) {
                uint32_t len = r.u32();
                if (auto q = r.take(len)) s.di_devices.emplace_back(q, q + len);
            }
            std::map<std::pair<unsigned, unsigned>, unsigned> last;
            for (uint32_t k = 0, count = r.u32(); k < count && !r.bad; ++k) {
                unsigned dev = r.u8(), method = r.u8();
                unsigned call = last[{dev, method}] += r.var();
                uint32_t hr = r.u32(); uint32_t len = r.var();
                std::vector<unsigned char> data;
                if (auto q = r.take(len)) data.assign(q, q + len);
                s.di_results[{dev, method}].push_back({call, hr, std::move(data)});
            }
        } else if (t == "SYNC") {
            rp.sync_interval = r.u32();
            for (uint32_t k = 0, count = r.u32(); k < count && !r.bad; ++k) rp.sync.push_back(r.u32());
        }
        if (r.bad) { error = std::string("damaged ") + tag + " chunk"; return false; }
        p += 8 + n;
    }
    if (!ended) { error = "no END chunk (incomplete file)"; return false; }
    if (!info) { error = "no INFO chunk"; return false; }
    if ((rp.pins & PINS_REQUIRED) != PINS_REQUIRED) {
        char b[96]; snprintf(b, sizeof b, "recorded with pins %#x; the port plays replays recorded with at least %#x", rp.pins, PINS_REQUIRED);
        error = b; return false;
    }
    if (rp.pins & PIN_NODINPUT) { s.di_devices.clear(); s.di_results.clear(); }
    // Controller states per frame, as tools/rectrace.py replay-input writes them:
    // a state holds until the slot's next change, through the last frame.
    std::stable_sort(pads.begin(), pads.end(), [](const Pad &a, const Pad &b) { return a.frame < b.frame; });
    bool connected[4] = {}; unsigned char state[4][16] = {};
    for (size_t i = 0; i < pads.size(); ++i) {
        const Pad &pd = pads[i];
        connected[pd.slot] = pd.connected;
        if (pd.connected) memcpy(state[pd.slot], pd.state, 16);
        unsigned next = i + 1 < pads.size() ? pads[i + 1].frame : rp.frames + 1;
        for (unsigned g = pd.frame; g < next; ++g)
            for (unsigned sl = 0; sl < 4; ++sl)
                if (connected[sl]) { th175_trace::State::PadFrame f{g, {}}; memcpy(f.state, state[sl], 16); s.pad_frames[sl].push_back(f); }
    }
    if (!pads.empty()) s.pads_recorded = true;
    for (const auto &sv : rp.saves)
        if (!sv.absent && !sv.embedded) { error = "the replay has no copy of its starting " + sv.name + " (recorded against the player's own saves)"; return false; }
    s.replay = true;
    rp.loaded = true;
    return true;
}

inline std::string hex(const unsigned char *p, size_t n) {
    static const char digits[] = "0123456789abcdef";
    std::string out;
    for (size_t i = 0; i < n; ++i) { out += digits[p[i] >> 4]; out += digits[p[i] & 15]; }
    return out;
}

} // namespace th175_replay
