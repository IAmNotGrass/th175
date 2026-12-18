// Particle liquid of liquid.avs (AVS::Liquid::Engine), reconstructed from the
// disassembly (module base 0f420000; notes/27-liquid.md). Portable, no SDL.
//
// The original runs the simulation on a worker thread woken once per frame by
// avs_interactive. The host reproduces the schedule that the recorder's
// --liquid-frame-sync pins: each frame the worker drains the command queue and
// steps once before the script runs (notes/22, seventh round). Every float
// operation follows the original's order; build with SSE math and
// -ffp-contract=off.
#ifndef TH175_PROBE_LIQUID_HPP
#define TH175_PROBE_LIQUID_HPP
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace probe_liquid {

// CVTTSS2SI / CVTTSD2SI / FISTTP: truncation, 0x80000000 when out of range.
inline int32_t trunc_i32(double v) {
    if (!(v > -2147483649.0 && v < 2147483648.0)) return INT32_MIN;
    return (int32_t)v;
}
inline float u32_to_float(uint32_t v) { return (float)(double)v; }

// avs_initialize_instance 0f4214af: sqrt of i/1000 for i = 0..200000.
inline const float *root_table() {
    static std::vector<float> table = [] {
        std::vector<float> t(200001);
        for (int i = 0; i <= 200000; ++i) t[i] = (float)std::sqrt((double)((float)i / 1000.0f));
        return t;
    }();
    return table.data();
}
// Distance from a squared distance: the table at or below 200, sqrt above.
inline float root(float r2) {
    if ((double)r2 <= 200.0) return root_table()[(uint32_t)trunc_i32(r2 * 1000.0f)];
    return (float)std::sqrt((double)r2);
}
// Kernel h/r - 1 inside the radius h = 14.
inline float kernel(float r) {
    if (r == 0.0f) return 0.0f;
    if (14.0f > r) return 14.0f / r - 1.0f;
    return 0.0f;
}
// Cell index of a coordinate (0f423530): floor(x*3/14).
inline int cell_of(float v) { return trunc_i32(std::floor((double)((v * 3.0f) / 14.0f))); }

struct Particle {
    uint8_t dead = 0;                       // +0x04
    float x = 0, y = 0;                     // +0x08
    float px = 0, py = 0;                   // +0x10 position before the step
    float rx = 0, ry = 0;                   // +0x18 drawn position
    float vx = 0, vy = 0;                   // +0x20
    float ex = 0, ey = 0;                   // +0x28 external acceleration (gravity)
    float pressure = 0;                     // +0x30
    float visc_x = 0, visc_y = 0;           // +0x34
    float grad_x = 0, grad_y = 0;           // +0x3c
    int32_t type = 0;                       // +0x44: 1 dynamic, 2 static
    uint8_t frozen = 0;                     // +0x48: too sparse for the pressure solve
    float diag = 0;                         // +0x4c
    float rhs = 0;                          // +0x50
    Particle *next = nullptr, *prev = nullptr;   // +0x54 engine list
    Particle *hnext = nullptr, *hprev = nullptr; // +0x5c cell chain
    int32_t stamp = 0;                      // +0x68 layer version at insertion
    std::vector<Particle *> near;           // +0x6c
    std::vector<Particle *> wnear;          // +0x7c
    std::vector<float> weight;              // +0x88
};

// Grid object (0f51eaa4, 0x24 bytes), built by 0f423170.
struct Grid {
    int32_t static_version = 0, dynamic_version = 0;
    std::vector<Particle *> statics, dynamics;   // cell chains per layer
    int32_t cols = 0, rows = 0;
    uint32_t count = 0;
    std::vector<int16_t> published, accum;       // particle counts per cell
    int32_t offsets[36] = {}, noffsets = 0;      // 0f51eb08 / 0f51eb98

    void build(int32_t cells_x, int32_t cells_y) {
        rows = cells_y * 3;
        cols = cells_x * 3;
        count = (uint32_t)(cells_y * 3 * cells_x * 3);
        statics.clear();
        if (count) { statics.assign(count, nullptr); ++static_version; }
        ++static_version;
        dynamics.clear();
        if (count) { dynamics.assign(count, nullptr); ++dynamic_version; }
        ++dynamic_version;
        noffsets = 0;
        for (int64_t dy = -3; dy < 4; ++dy)
            for (int64_t dx = -3; dx < 4; ++dx)
                if (std::sqrt((double)(dx * dx + dy * dy)) <= 3.0) offsets[noffsets++] = (int32_t)(cols * dy + dx);
        published.clear(); accum.clear();
        if (count) { published.assign(count, 0); accum.assign(count, 0); }
    }
    bool cell(float x, float y, int32_t &index) const {
        int cx = cell_of(x), cy = cell_of(y);
        if (cx < 0 || cx > cols - 1 || cy < 0 || cy > rows - 1) return false;
        index = cols * cy + cx;
        return true;
    }
    // 0f423530
    void insert(Particle *p) {
        int32_t index;
        if (!cell(p->x, p->y, index)) return;
        std::vector<Particle *> *bucket;
        int32_t version;
        if (p->type & 1) { bucket = &dynamics; version = dynamic_version; }
        else if (p->type & 2) { bucket = &statics; version = static_version; }
        else return;
        if (p->stamp != version) { p->hnext = nullptr; p->hprev = nullptr; }
        Particle *old = (*bucket)[index];
        (*bucket)[index] = p;
        if (old) old->hprev = p;
        p->hnext = old;
        p->hprev = nullptr;
        p->stamp = version;
        accum[index] = (int16_t)(accum[index] + 1);
    }
    // 0f423630 (exclude = the particle itself) and 0f4237a0 (exclude = null).
    void around(float x, float y, const Particle *exclude, std::vector<Particle *> &out) const {
        out.clear();
        int cx = cell_of(x), cy = cell_of(y);
        if (cx < 0 || cx > cols - 1 || cy < 0 || cy > rows - 1) return;
        for (int k = 0; k < noffsets; ++k) {
            int32_t index = offsets[k] + cols * cy + cx;   // wraps across rows, as in the original
            if (index < 0 || index >= (int32_t)count) continue;
            for (Particle *n = dynamics[index]; n; n = n->hnext)
                if (n->dead != 1 && n != exclude && n->stamp == dynamic_version) out.push_back(n);
            for (Particle *n = statics[index]; n; n = n->hnext)
                if (n->dead != 1 && n != exclude && n->stamp == static_version) out.push_back(n);
        }
    }
};

struct Command {
    int32_t type = 0;
    float a[6] = {};
    int32_t mode = 0;
};

struct Engine {
    Grid grid;
    Particle *dynamic_head = nullptr, *static_head = nullptr;   // 0f51ea90, 0f4fea84
    int32_t dynamic_count = 0, static_count = 0;               // 0f4fea78, 0f4fea58
    int32_t world_w = 1920, world_h = 1080, margin = 128;      // 0f51eaac, 0f51eab4, 0f51ea8c
    float area_x = 0, area_y = 0, area_w = 1920, area_h = 1080; // 0f51ea94..0f51eaa0
    bool dirty = true, paused = false;                         // 0f4fea45, 0f4fea44
    // Step coefficients 0f43a788..0f43a794 (initial .data values).
    float iterations = 5.0f, max_speed = 3.0f, dt = 1.5f, gravity = 0.045f;
    uint32_t requested = 0, processed = 0;                     // 0f51eab8, 0f51ea88
    uint32_t queue_read = 0, queue_write = 0;                  // 0f51eab0, 0f51eabc
    Command queue[4096];
    std::vector<Particle *> scratch;

    ~Engine() { clear_list(dynamic_head); clear_list(static_head); }
    Engine() = default;
    Engine(const Engine &) = delete;
    Engine &operator=(const Engine &) = delete;

    void clear_list(Particle *&head) { while (head) { Particle *n = head->next; delete head; head = n; } }

    // 0f423900
    Particle *create(int32_t type, float x, float y) {
        Particle *p = new Particle;
        p->x = x; p->y = y; p->type = type; p->ey = gravity;
        if (type == 2) { ++static_count; p->pressure = 7.5f; }
        else if (type == 1) ++dynamic_count;
        return p;
    }
    // Engine +0x24 (0f422a30): unlink from the engine list and delete. The cell
    // chains keep the pointer until the layer is cleared, as in the original.
    void remove(Particle *p) {
        Particle *next = p->next, *prev = p->prev;
        if (next) next->prev = prev;
        if (prev) prev->next = next;
        if (dynamic_head == p) dynamic_head = next;
        if (static_head == p) static_head = next;
        if (p->type == 2) --static_count;
        else if (p->type == 1) --dynamic_count;
        delete p;
    }
    static void push_front(Particle *&head, Particle *p) {
        Particle *old = head;
        p->next = old;
        head = p;
        if (old) old->prev = p;
    }

    bool enqueue(const Command &c) {
        uint32_t next = (queue_write + 1) & 0xfff;
        if (next == queue_read) return false;
        queue[queue_write] = c;
        queue_write = next;
        return true;
    }

    // ---- commands run by the worker
    // 0f422690
    void generate_dynamic(float x, float y, float vx, float vy) {
        float m = (float)margin;
        Particle *p = create(1, m + x, m + y);
        push_front(dynamic_head, p);
        p->vx = vx + p->vx;
        p->vy = vy + p->vy;
    }
    // 0f423ac0
    void clamp_speed(Particle *p) {
        float vx = p->vx;
        float s = root(p->vy * p->vy + vx * vx);
        if (max_speed < s) {
            float f = max_speed / s;
            p->vx = vx * f;
            p->vy = f * p->vy;
        }
    }
    // 0f422f20
    void external_velocity(float x, float y, float w, float h, float vx, float vy) {
        float m = (float)margin;
        float y0 = m + y, x0 = m + x;
        int32_t yi = trunc_i32(y0), y_end = trunc_i32(y0 + h);
        while (yi < y_end) {
            int32_t xi = trunc_i32(x0);
            while (xi < trunc_i32(x0 + w)) {
                grid.around((float)xi, (float)yi, nullptr, scratch);
                for (Particle *p : scratch)
                    if (p->type == 1) {
                        p->vx = vx + p->vx;
                        p->vy = vy + p->vy;
                        clamp_speed(p);
                    }
                xi = trunc_i32((float)xi + 14.0f);
            }
            yi = trunc_i32((float)yi + 14.0f);
        }
    }
    // 0f422a90: flag the dynamic particles inside a rectangle or ellipse.
    void kill(float x, float y, float w, float h, int32_t mode) {
        float m = (float)margin;
        float x0 = m + x, y0 = m + y;
        float x1 = x0 + w;
        float hw = w * 0.5f;
        float y1 = y0 + h;
        float hh = h * 0.5f;
        float cx = hw + x0, cy = hh + y0;
        int32_t yi = trunc_i32(y0), y_end = trunc_i32(y1);
        while (yi < y_end) {
            int32_t xi = trunc_i32(x0), x_end = trunc_i32(x1);
            while (xi < x_end) {
                grid.around((float)xi, (float)yi, nullptr, scratch);
                for (Particle *p : scratch) {
                    if (p->type != 1 || p->dead == 1) continue;
                    float px = p->rx, lhs, rhs;
                    if (mode == 2) {
                        float dx = px - cx;
                        float e = (p->ry - cy) * (hh / hw);
                        lhs = e * e + dx * dx;
                        rhs = hw * hw;
                    } else {
                        if (px < x0 || p->ry < y0 || x1 <= px) continue;
                        lhs = p->ry;
                        rhs = y1;
                    }
                    if (lhs < rhs) p->dead = 1;
                }
                xi = trunc_i32((float)xi + 14.0f);
            }
            yi = trunc_i32((float)yi + 14.0f);
        }
    }
    // Command 4 (0f422930)
    void clear_dynamics_now() {
        for (Particle *p = dynamic_head; p;) { Particle *n = p->next; remove(p); p = n; }
        std::fill(grid.dynamics.begin(), grid.dynamics.end(), nullptr);
        ++grid.dynamic_version;
    }

    void run(const Command &c) {
        switch (c.type) {
        case 1: generate_dynamic(c.a[0], c.a[1], c.a[2], c.a[3]); break;
        case 4: clear_dynamics_now(); break;
        case 7: external_velocity(c.a[0], c.a[1], c.a[2], c.a[3], c.a[4], c.a[5]); break;
        case 8: kill(c.a[0], c.a[1], c.a[2], c.a[3], c.mode); break;
        }
    }

    // ---- the step (0f421cb0)
    void step() {
        if (dirty) {
            int32_t rows = trunc_i32(std::ceil((double)((float)(world_h + margin * 2) / 14.0f)));
            int32_t cols = trunc_i32(std::ceil((double)((float)(world_w + margin * 2) / 14.0f)));
            grid.build(cols, rows);
            for (Particle *s = static_head; s; s = s->next) grid.insert(s);
            dirty = false;
        }
        // Viscosity.
        for (Particle *p = dynamic_head; p; p = p->next) {
            grid.around(p->x, p->y, p, p->near);
            float sx = 0.0f, sy = 0.0f;
            for (Particle *n : p->near) {
                float dx = p->x - n->x, dy = p->y - n->y;
                float w = kernel(root(dy * dy + dx * dx));
                sx = (n->vx - p->vx) * w + sx;
                sy = (n->vy - p->vy) * w + sy;
            }
            p->visc_x = sx * 0.107142866f;
            p->visc_y = sy * 0.107142866f;
        }
        // Integration.
        for (Particle *p = dynamic_head; p; p = p->next) {
            float vy = (p->visc_y * 0.25f + p->ey) * dt + p->vy;
            float vx = (p->visc_x * 0.25f + p->ex) * dt + p->vx;
            p->vy = vy;
            p->vx = vx;
            float s = root(vy * vy + vx * vx);
            if (max_speed < s) {
                float f = max_speed / s;
                vx = vx * f;
                vy = vy * f;
                p->vx = vx;
                p->vy = vy;
            }
            p->px = p->x;
            p->py = p->y;
            p->x = vx * dt + p->x;
            p->y = vy * dt + p->y;
        }
        // Removal.
        for (Particle *p = dynamic_head; p;) {
            Particle *next = p->next;
            float x = p->x, y = p->y;
            bool out = p->dead == 1 || 0.0f > x || x >= (float)(world_w + margin * 2) || 0.0f > y ||
                       y >= (float)(world_h + margin * 2) || area_x > x || area_y > y ||
                       x > area_w + area_x || y > area_h + area_y;
            if (out) remove(p);
            p = next;
        }
        std::fill(grid.dynamics.begin(), grid.dynamics.end(), nullptr);
        ++grid.dynamic_version;
        for (Particle *p = dynamic_head; p; p = p->next) grid.insert(p);
        // Density, pressure system (0f423b60).
        for (Particle *p = dynamic_head; p; p = p->next) {
            if (p->type != 1) continue;
            grid.around(p->x, p->y, p, p->near);
            float density = 0.0f;
            p->wnear.clear();
            p->weight.clear();
            p->diag = 0.0f;
            if (!p->near.empty()) {
                for (Particle *n : p->near) {
                    float dx = p->x - n->x, dy = p->y - n->y;
                    density = kernel(root(dy * dy + dx * dx)) + density;
                }
                for (Particle *n : p->near) {
                    float dx = p->x - n->x, dy = p->y - n->y;
                    float w = kernel(root(dy * dy + dx * dx));
                    p->wnear.push_back(n);
                    p->weight.push_back(w);
                    p->diag = w + p->diag;
                }
            }
            float top = (density - 1.4f) * -0.033f;
            float bottom = dt * dt;
            top = top * 20.0f;
            bottom = bottom * 1.4f;
            bottom = bottom + bottom;
            top = top * 1.4f;
            bottom = bottom * 1.5f;
            // The limit at 0f438278 is 0x3ffae147, 1.4f * 1.4f in binary32, one ulp
            // below 1.96f; a density of exactly that value is not frozen
            // (yorigami-easy 55,696 particle 45, notes/28 round 20).
            p->frozen = 0x1.f5c28ep+0f > density;
            p->rhs = top / bottom;
            if (p->frozen) p->pressure = 0.0f;
        }
        for (int32_t it = trunc_i32(iterations); it > 0; --it) {
            for (Particle *p = dynamic_head; p; p = p->next) {
                if (p->frozen) continue;
                if (p->type != 1) { p->pressure = 7.5f; continue; }
                float sum = 0.0f;
                for (size_t k = 0; k < p->wnear.size(); ++k) sum = sum + p->wnear[k]->pressure * p->weight[k];
                float v = (sum - p->rhs) / p->diag;
                p->pressure = v;
                if (!(v < 7.0f) && !std::isnan(v)) p->dead = 1;
                if (v > 2.5f) p->pressure = 2.5f;
            }
        }
        // Pressure gradient.
        for (Particle *p = dynamic_head; p; p = p->next) {
            float gx = 0.0f, gy = 0.0f;
            if (!p->near.empty()) {
                float low = p->pressure;
                for (Particle *n : p->near) low = n->pressure < low ? n->pressure : low;
                for (Particle *n : p->near) {
                    float dx = p->x - n->x, dy = p->y - n->y;
                    float r2 = dy * dy + dx * dx;
                    float w = kernel(root(r2));
                    float ax = n->x - p->x, ay = n->y - p->y;
                    float s = (n->pressure - low) / r2;
                    ax = ax * s;
                    ay = ay * s;
                    ax = ax * w;
                    ay = w * ay;
                    gx = ax + gx;
                    gy = ay + gy;
                }
            }
            p->grad_x = gx * 1.0714285f;
            p->grad_y = gy * 1.0714285f;
        }
        // Velocity and position correction.
        float neg_dt = -dt;
        for (Particle *p = dynamic_head; p; p = p->next) {
            float vx0 = p->vx, vy0 = p->vy;
            float vx = (neg_dt * p->grad_x) / 1.1f + vx0;
            float vy = (neg_dt * p->grad_y) / 1.1f + vy0;
            p->vx = vx;
            p->vy = vy;
            float s = root(vy * vy + vx * vx);
            if (max_speed < s) {
                float f = max_speed / s;
                vx = vx * f;
                vy = vy * f;
                p->vx = vx;
                p->vy = vy;
            }
            p->x = (vx - vx0) * dt + p->x;
            p->y = (vy - vy0) * dt + p->y;
            p->rx = p->x;
            p->ry = p->y;
        }
        publish();
    }
    void publish() {
        if (grid.published.empty() || grid.accum.empty()) return;
        grid.published = grid.accum;
        std::fill(grid.accum.begin(), grid.accum.end(), (int16_t)0);
    }

    // ---- one worker batch (0f4218b0, between two waits)
    void batch() {
        while (queue_read != queue_write) {
            Command c = queue[queue_read];
            queue_read = (queue_read + 1) & 0xfff;
            run(c);
        }
        if (dynamic_count == 0) {
            publish();
            if (dirty) step();
        } else if (!paused) {
            uint32_t backlog = requested - processed;
            if (backlog > 4) { processed = requested - 3; backlog = 3; }
            iterations = u32_to_float(4 - backlog);
            if (2.0f > iterations) iterations = 2.0f;
            dt = u32_to_float(backlog - 1) * 1.25f + 1.5f;
            float b = u32_to_float(backlog);
            gravity = b * 0.045f;
            max_speed = b * 2.5f;
            step();
            if (requested % 3 == 0) step();
            processed += backlog;
        }
    }
    // avs_interactive: engine +0xc (0f421c90), then the worker runs one batch.
    void frame() { ++requested; batch(); }

    // ---- script natives (main thread)
    void generate_static(float x, float y) {
        float m = (float)margin;
        Particle *p = create(2, m + x, m + y);
        push_front(static_head, p);
        dirty = true;
    }
    void clear_statics() {
        for (Particle *p = static_head; p;) { Particle *n = p->next; remove(p); p = n; }
        std::fill(grid.statics.begin(), grid.statics.end(), nullptr);
        ++grid.static_version;
        dirty = true;
    }
    void clear_dynamics() {
        // 0f422880: wait for room (each wake runs a batch), then queue command 4.
        for (int i = 0; i < 500 && ((queue_write + 1) & 0xfff) == queue_read; ++i) batch();
        Command c;
        c.type = 4;
        if (!enqueue(c)) fprintf(stderr, "liquid: command buffer is over flow\n");
    }
    void set_world(int32_t w, int32_t h, int32_t m) {
        // 0f4230f0: a pending rebuild is finished first.
        if (!paused && dirty) batch();
        world_w = w; world_h = h; margin = m;
        dirty = true;
    }
    void set_area(float x, float y, float w, float h) {
        area_x = (float)(trunc_i32(x) + margin);
        area_y = (float)(trunc_i32(y) + margin);
        area_w = (float)trunc_i32(w);
        area_h = (float)trunc_i32(h);
    }
    void queue_dynamic(float x, float y, float vx, float vy) {
        Command c; c.type = 1; c.a[0] = x; c.a[1] = y; c.a[2] = vx; c.a[3] = vy;
        enqueue(c);
    }
    void queue_velocity(float x, float y, float w, float h, float vx, float vy) {
        Command c; c.type = 7; c.a[0] = x; c.a[1] = y; c.a[2] = w; c.a[3] = h; c.a[4] = vx; c.a[5] = vy;
        enqueue(c);
    }
    // 0f422cf0: particle counts of the published grid, sampled every 4 pixels.
    int32_t count(float x, float y, float w, float h, int32_t mode, bool clear) {
        float m = (float)margin;
        float y0 = m + y, x0 = m + x;
        float hw = w * 0.5f, hh = h * 0.5f;
        int32_t yi = trunc_i32(y0);
        float ratio = hh / hw;
        float cy = hh + y0, cx = hw + x0;
        int32_t y_end = trunc_i32(y0 + h);
        int32_t total = 0;
        if (yi >= y_end) return 0;
        int32_t x_start = trunc_i32(x0), x_end = trunc_i32(x0 + w);
        for (; yi < y_end; yi += 4) {
            float fy = (float)yi;
            double row = (double)((fy * 3.0f) / 14.0f);
            for (int32_t xi = x_start; xi < x_end; xi += 4) {
                if (mode == 2) {
                    float t = (fy - cy) * ratio;
                    float dx = (float)xi - cx;
                    if (t * t + dx * dx > hw * hw) continue;
                }
                if (grid.published.empty()) continue;
                int32_t gx = trunc_i32(std::floor((double)(((float)xi * 3.0f) / 14.0f)));
                int32_t gy = trunc_i32(std::floor(row));
                if (gx < 0 || gx > grid.cols - 1 || gy < 0 || gy > grid.rows - 1) continue;
                int32_t index = grid.cols * gy + gx;
                int16_t v = grid.published[index];
                if (clear) { grid.published[index] = 0; grid.accum[index] = 0; }
                total += v;
            }
        }
        return total;
    }
    int32_t queue_kill(float x, float y, float w, float h, int32_t mode) {
        Command c; c.type = 8; c.a[0] = x; c.a[1] = y; c.a[2] = w; c.a[3] = h; c.mode = mode;
        if (!enqueue(c)) return 0;
        return count(x, y, w, h, mode, true);
    }
    // 0f4248c0: is any sampled cell of the published grid occupied.
    bool hittest(float x, float y, float w, float h, int32_t mode) {
        float hw = w * 0.5f, hh = h * 0.5f;
        float ratio = hh / hw;
        float fy0 = (float)margin + y, fx0 = (float)margin + x;
        int32_t yi = trunc_i32(fy0);
        float cx = hw + fx0;
        int32_t y_end = trunc_i32(fy0 + h);
        for (; yi < y_end; yi += 4) {
            int32_t x_end = trunc_i32(fx0 + w);
            float fy = (float)yi;
            float row = (fy * 3.0f) / 14.0f;
            for (int32_t xi = trunc_i32(fx0); xi < x_end; xi += 4) {
                if (mode == 2) {
                    float t = (fy - (hh + fy0)) * ratio;
                    float dx = (float)xi - cx;
                    if (t * t + dx * dx > hw * hw) continue;
                }
                if (grid.published.empty()) continue;
                int32_t gx = trunc_i32(std::floor((double)(((float)xi * 3.0f) / 14.0f)));
                int32_t gy = trunc_i32(std::floor((double)row));
                if (gx < 0 || gx > grid.cols - 1 || gy < 0 || gy > grid.rows - 1) continue;
                if (grid.published[grid.cols * gy + gx] != 0) return true;
            }
        }
        return false;
    }

    // Same record layout as the recorder's liquid-state.bin (tools/recorder/liquid_diagnostic.h).
    void snapshot(FILE *out, uint32_t frame) const {
        auto bits = [](float f) { uint32_t u; std::memcpy(&u, &f, 4); return u; };
        uint32_t n = 0;
        for (Particle *p = dynamic_head; p; p = p->next) ++n;
        uint32_t header[15] = {frame, 0, n, requested, processed, queue_read, queue_write, (uint32_t)dynamic_count,
                               (uint32_t)static_count, bits(iterations), bits(max_speed), bits(dt), bits(gravity),
                               paused ? 1u : 0u, 0};
        fwrite(header, sizeof header, 1, out);
        for (Particle *p = dynamic_head; p; p = p->next) {
            uint32_t r[18] = {p->dead, bits(p->x), bits(p->y), bits(p->px), bits(p->py), bits(p->rx), bits(p->ry),
                              bits(p->vx), bits(p->vy), bits(p->ex), bits(p->ey), bits(p->pressure), bits(p->visc_x),
                              bits(p->visc_y), bits(p->grad_x), bits(p->grad_y), (uint32_t)p->type, p->frozen};
            fwrite(r, sizeof r, 1, out);
        }
    }
};
}  // namespace probe_liquid
#endif
