// plang story-script VM, reconstructed from three cooperating pieces:
//   AVS::FileFormat::CSV and AVS::PLang (game.exe 00425500, 00427e30, 00428b20, 0042cf20 ...)
//   AVS::PLangEx extension and its CommandHandler tasks (plang.avs 0f8e1530, 0f8e2ae0, 0f8e3120)
//   the SqFunction command and ClosureSqFunction task (lang_squirrel 05dedf20, 05dedda0)
//
// Only what scripts can observe is reproduced exactly: which row runs on which
// interactive() call, task timing, state/event/routine values and the Squirrel
// calls and wakes made by SqFunction. Balloons, faces and images are kept as
// plain state for a later renderer.
//
// Include after probe_trace.hpp so sq_call/sq_wakeupvm here are traced like the
// SquirrelAPI slots lang_squirrel uses in the original.
#ifndef TH175_PROBE_PLANG_HPP
#define TH175_PROBE_PLANG_HPP
#ifndef PROBE_PLANG_NO_SQUIRREL
#include <squirrel.h>
#endif
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace probe_plang {

constexpr int RUNNING = 0x10f0;               // task still running / command waiting
constexpr int E_FAIL = (int)0x80004005u;
using Loader = std::function<bool(const std::string &path, std::vector<char> &bytes)>;

// ---------------------------------------------------------------- CSV table
// Cells are a per-row list; a NULL string reads back as "" below the column
// bound and as NULL at or past it. Parsed empty cells are "" (not NULL);
// set() stores "" as NULL.
struct Table {
    std::vector<std::vector<std::shared_ptr<std::string>>> rows;
    int maxc = 0;                               // CSV +0xc; columns() is one more
    int row_count() const { return (int)rows.size(); }
    int columns() const { return maxc + 1; }
    const char *get(int col, int row) const {
        if (row < 0 || row >= (int)rows.size()) return nullptr;
        const auto &r = rows[row];
        if (col >= 0 && col < (int)r.size() && r[col]) return r[col]->c_str();
        return col < maxc ? "" : nullptr;
    }
    void set(int col, int row, const char *s) {
        if (row < 0 || col < 0) return;
        if ((int)rows.size() <= row) rows.resize(row + 1);
        auto &r = rows[row];
        if ((int)r.size() < col + 1) r.resize(col + 1);
        if (col > maxc) maxc = col;
        r[col] = (s && *s) ? std::make_shared<std::string>(s) : nullptr;
    }
    void erase_row(int row) { if (row >= 0 && row < (int)rows.size()) rows.erase(rows.begin() + row); }
    void insert(const Table &src, int at) {
        for (int i = 0; i < src.row_count(); ++i) {
            int r = at + i;
            if (r < (int)rows.size()) rows.insert(rows.begin() + r, std::vector<std::shared_ptr<std::string>>());
            for (int c = 0; c < src.columns(); ++c) set(c, r, src.get(c, i));
        }
    }
    // 00425500: a UTF-8 BOM is skipped; rows end at \r\n, \r or \n (blank lines and
    // the empty row after a final newline count); "..." cells keep newlines, ""
    // is a quote, and text after the closing quote up to the delimiter is dropped.
    static Table parse(const std::vector<char> &bytes) {
        Table t;
        std::string buf(bytes.begin(), bytes.end());
        size_t n = strlen(buf.c_str()), i = 0;
        if (n >= 3 && (unsigned char)buf[0] == 0xef && (unsigned char)buf[1] == 0xbb && (unsigned char)buf[2] == 0xbf) i = 3;
        t.rows.emplace_back();
        int col = 0;
        bool start = true, quoted = false;
        std::string value;
        auto emit = [&]() { t.rows.back().push_back(std::make_shared<std::string>(value)); value.clear(); start = true; quoted = false; };
        while (i < n) {
            char c = buf[i];
            if (start && c == '"') {
                start = false; quoted = true; ++i;
                bool closed = false;
                while (i < n) {
                    if (buf[i] == '"') { if (i + 1 < n && buf[i + 1] == '"') { value += '"'; i += 2; continue; } ++i; closed = true; break; }
                    value += buf[i++];
                }
                if (!closed) break;
                continue;
            }
            if (c == '\n' || c == '\r') {
                emit(); t.rows.emplace_back();
                if (c == '\r' && i + 1 < n && buf[i + 1] == '\n') ++i;
                ++i;
                if (col >= t.maxc) t.maxc = col + 1;
                col = 0;
                continue;
            }
            if (c == ',') { emit(); ++col; ++i; continue; }
            if (!quoted) value += c;
            start = false; ++i;
        }
        if (!start) emit();
        if (col > t.maxc) t.maxc = col;
        return t;
    }
};

// ---------------------------------------------------------------- core VM
struct Task { virtual ~Task() = default; virtual int step() = 0; };
struct Core;
using CommandHandler = std::function<int(Core &, std::vector<std::string> &)>;
using RowHandler = std::function<int(Core &, const char *, std::vector<std::string> &)>;

struct Core {
    int state = 1, pc = 0, sleep = 0, rows = 0, cols = 0;
    Table table;
    std::map<std::string, int> labels;          // label -> row after it
    std::vector<int> calls;
    std::list<std::unique_ptr<Task>> tasks;
    std::vector<std::string> files;             // include stack of paths
    std::vector<int> row_file, row_line;
    std::map<std::string, std::string> globals, locals;
    std::vector<std::string> routine;
    // The original leaves these bytes uninitialized. Replay can supply the
    // observed getevent results through the traced Squirrel binding.
    unsigned char events[256] = {};
    bool blank_skip = true;
    std::unique_ptr<Table> strings;             // _plang_load_stringtable
    int string_row = 0;
    void *bound = nullptr;                      // PLangEx wrapper (vtable +0x20)
    Loader load_file;
    std::vector<CommandHandler> *commands = nullptr;
    std::vector<RowHandler> *row_handlers = nullptr;

    bool running() const { return (state | 2) == 3; }
    void clear_tasks() { tasks.clear(); }

    // 00427af0: strip '#' comments (a "\#" is kept), drop the rest of that row,
    // and record every ":label" (a later duplicate wins).
    void post_load() {
        for (int r = 0; r < rows; ++r) {
            bool comment = false;
            for (int c = 0; c < cols; ++c) {
                if (comment) { table.set(c, r, nullptr); continue; }
                const char *s = table.get(c, r);
                if (!s) continue;
                const char *p = s;
                for (;;) {
                    while (*p == '\\') p += p[1] == '#' ? 2 : 1;
                    if (!*p || *p == '#') break;
                    ++p;
                }
                if (*p != '#') continue;
                const char *e = p;
                while (e > s && (e[-1] == ' ' || e[-1] == '\t')) --e;
                std::string kept(s, e);
                table.set(c, r, kept.empty() ? nullptr : kept.c_str());
                comment = true;
            }
            const char *c0 = table.get(0, r);
            if (c0 && *c0 == ':') labels[c0 + 1] = r + 1;
        }
    }
    bool load(const std::string &path) {
        std::vector<char> bytes;
        if (!load_file || !load_file(path, bytes)) return false;
        table = Table::parse(bytes);
        rows = table.row_count(); cols = table.columns();
        if (rows == 0 || cols == 0) return false;
        files.assign(1, path);
        row_file.assign(rows, 0);
        row_line.resize(rows);
        for (int i = 0; i < rows; ++i) row_line[i] = i + 1;
        post_load();
        return true;
    }

    // %%NAME%% from locals, then globals, else "<NULL>". An unclosed %% drops
    // the rest of the cell.
    std::string substitute(const char *s) const {
        std::string out;
        for (size_t i = 0; s[i];) {
            if (s[i] == '%' && s[i + 1] == '%') {
                size_t k = i + 2;
                while (s[k] && !(s[k] == '%' && s[k + 1] == '%')) ++k;
                if (!s[k]) return out;
                std::string name(s + i + 2, s + k);
                auto l = locals.find(name);
                if (l != locals.end()) out += l->second;
                else { auto g = globals.find(name); out += g != globals.end() ? g->second : "<NULL>"; }
                i = k + 2;
            } else out += s[i++];
        }
        return out;
    }

    // vtable +0x28 (00428b20)
    int interactive() {
        if (!running()) return E_FAIL;
        if (sleep >= 1) { --sleep; return 0; }
        for (auto it = tasks.begin(); it != tasks.end();) {
            int r = (*it)->step();
            if (r != RUNNING) it = tasks.erase(it); else ++it;
        }
        if (!tasks.empty()) { state = 3; return 0; }
        while (pc < rows) {
            int row = pc;
            const char *c0 = table.get(0, row);
            ++pc;
            if (c0 && *c0 == ':') {
                if (routine.empty()) routine.push_back(c0 + 1); else routine.back() = c0 + 1;
                break;
            }
            if (c0 && *c0 == '#') continue;
            int width = std::max(cols, 16);
            std::vector<std::string> argv((size_t)cols + 64);
            std::string last;
            for (int c = 1; c < width; ++c) {
                const char *cell = table.get(c, row);
                if (!cell) cell = "";
                std::string value = c > 1 ? substitute(cell) : std::string(cell);
                argv[c - 1] = value;
                if (!value.empty()) last = value;
            }
            bool async = !last.empty() && last.back() == '&';
            if (!blank_skip || (c0 && *c0)) {
                std::string text = c0 ? c0 : "";
                if (text.empty() || text[0] != '@') {
                    if (strings) { const char *s = strings->get(0, string_row); if (s) text = s; }
                    ++string_row;
                }
                if (row_handlers) for (auto &h : *row_handlers) if (h(*this, text.c_str(), argv) == 0) break;
            }
            if (!argv[0].empty()) {
                if (labels.count(argv[0])) {
                    std::vector<std::string> call;
                    call.push_back("GoSub");
                    for (int c = 0; c < width - 1; ++c) call.push_back(argv[c]);
                    call.resize(call.size() + 64);
                    gosub(call);
                    if (async) continue;
                    break;
                }
                if (commands) for (auto &h : *commands) if (h(*this, argv) == 0) break;
            }
            if (!async) break;
        }
        if (pc < rows) return 0;
        state = 2;
        return 0;
    }
    // vtable +0x74: run one command through the handlers (no labels, no %% substitution).
    int exec(std::vector<std::string> &argv) {
        if (!argv.empty() && !argv[0].empty() && commands) for (auto &h : *commands) if (h(*this, argv) == 0) break;
        return 0;
    }
    int gosub(std::vector<std::string> &argv) {                        // +0x50
        if (!running()) return E_FAIL;
        auto it = labels.find(argv.size() > 1 ? argv[1] : "");
        if (it == labels.end()) return E_FAIL;
        clear_tasks();
        calls.push_back(pc);
        pc = it->second;
        routine.push_back(argv[1]);
        locals.clear();
        for (int i = 0; i < cols - 1 && 1 + i < (int)argv.size(); ++i) {
            if (argv[1 + i].empty()) break;
            locals[std::to_string(i)] = argv[1 + i];
        }
        return 0;
    }
    int go_to(std::vector<std::string> &argv) {                        // +0x54
        if (!running()) return E_FAIL;
        auto it = labels.find(argv.size() > 1 ? argv[1] : "");
        if (it == labels.end()) return E_FAIL;
        clear_tasks();
        pc = it->second;
        if (routine.empty()) routine.push_back(argv[1]); else routine.back() = argv[1];
        return 0;
    }
    int ret() {                                                        // +0x58
        if (!running()) return E_FAIL;
        if (calls.empty()) { state = 2; return 0; }
        pc = calls.back(); calls.pop_back();
        locals.clear();
        if (!routine.empty()) routine.pop_back();
        return 0;
    }
    // +0x68: the Include row is replaced by the included rows. "./x" and "../x"
    // resolve against the current row's file; other paths are used as given.
    int include(const std::string &arg) {
        if (!running()) return E_FAIL;
        int current = pc - 1;
        std::string base = current >= 0 && current < (int)row_file.size() ? files[row_file[current]] : files.front();
        std::string path = arg;
        if (!arg.empty() && arg[0] == '.') {
            size_t slash = base.find_last_of("/\\");
            std::string dir = slash == std::string::npos ? std::string() : base.substr(0, slash + 1);
            std::string rest = arg;
            if (rest.compare(0, 2, "./") == 0 || rest.compare(0, 2, ".\\") == 0) rest = rest.substr(2);
            path = dir + rest;
            for (size_t up; (up = path.find("/../")) != std::string::npos;) {
                size_t prev = path.rfind('/', up ? up - 1 : 0);
                path.erase(prev == std::string::npos ? 0 : prev + 1, up + 4 - (prev == std::string::npos ? 0 : prev + 1));
            }
        }
        std::vector<char> bytes;
        if (!load_file || !load_file(path, bytes)) return E_FAIL;
        Table add = Table::parse(bytes);
        pc -= 1;
        table.erase_row(pc);
        table.insert(add, pc);
        rows = table.row_count(); cols = table.columns();
        files.push_back(path);
        row_file.erase(row_file.begin() + pc); row_line.erase(row_line.begin() + pc);
        for (int i = 0; i < add.row_count(); ++i) {
            row_file.insert(row_file.begin() + pc + i, (int)files.size() - 1);
            row_line.insert(row_line.begin() + pc + i, i + 1);
        }
        post_load();
        return 0;
    }
};

// 0042cf20: built-in commands.
inline int core_command(Core &vm, std::vector<std::string> &argv) {
    const std::string &name = argv[0];
    if (name == "GoSub") vm.gosub(argv);
    else if (name == "GoTo") vm.go_to(argv);
    else if (name == "Return") vm.ret();
    else if (name == "Sleep") { if (vm.running()) vm.sleep = atoi(argv[1].c_str()); }
    else if (name == "Print") printf("PLANG print %s\n", argv[1].c_str());
    else if (name == "Set") { if (vm.running()) vm.globals[argv[1]] = argv[2]; }
    else if (name == "Exit") { if (vm.running()) vm.state = 2; }
    else if (name == "Include") vm.include(argv[1]);
    else return 1;
    return 0;
}

// ---------------------------------------------------------------- PLangEx
// Balloon definition ("Balloon" command, 0f8e7430; specs 0f8e7760, tail 0f8e7920,
// textbox 0f8e7a90). Field order follows the native 0x60-byte record.
struct BalloonDef {
    int type = 1;                      // +0x00: 1 BALLOON_TYPE_DYNAMIC, 0 BALLOON_TYPE_STATIC
    std::string image, background;     // +0x04 image, +0x08 textbox background-image
    int anchor_x = 0, anchor_y = 0;    // +0x0c anchor x/y
    int left = 0, top = 0, width = -1, height = -1;   // +0x14.. textbox box
    int border = 0;                    // +0x24 style border (outline radius squared)
    int align = 1, valign = 1, wordwrap = 0;           // +0x28.. textbox align/valign/wordwrap
    int tail_image = 0, tail_x = 0, tail_y = 0, tail_align = 0;   // +0x34.. tail
    int font_size = -1;                // +0x44
    std::string font_family;           // +0x48
};
// A balloon on an object: the definition, the textbox (its style taken from the
// VM's font settings when the balloon is created) and the text appended to it.
struct Balloon {
    BalloonDef def;
    std::string text, face;
    int size = 16, weight = 400, char_spacing = 0, line_spacing = 0;
    int shown = 0;                     // +0x74: prepare() calls since creation
    std::shared_ptr<void> render;      // renderer cache (text texture), opaque here
};
struct ImageDef { std::string path; int x = 0, y = 0, anchor_x = 0, anchor_y = 0; };   // DefineImage
// Object record (0x70 bytes after the list links, created at 0f8e28f9).
struct Object {
    std::string name, selected_balloon, image;
    int x = 0, y = 0, image_x = 0, image_y = 0;          // +0x18 position, +0x20 MoveImage offset
    std::string image_path;                               // +0x28 the loaded file ("" = none)
    int def_x = 0, def_y = 0, anchor_x = 0, anchor_y = 0; // +0x2c.. image offset and balloon anchor
    bool mirrored_file = false, visible = false, flip = false;   // +0x3c "_r" file, +0x3d, +0x3e
    float alpha = 1;                                      // +0x40
    float focus_x = 0, focus_y = 0, brightness = 1;       // +0x5c.. eased by prepare()
    bool focus_style = true;                              // +0x68
    std::list<Balloon> balloons;                          // +0x6c
};
struct Ext {
    Core *core = nullptr;
    bool disabled = false;                      // wrapper +0x14
    std::list<Object> objects;
    std::map<std::string, std::string> aliases;
    std::map<std::string, std::vector<std::string>> settings;  // raw arguments of state-only commands
    std::string focus, locale;
    bool subtitles = false;
    std::vector<std::string> shown;             // text pieces shown since the last clear
    // Rendering state (constructor 0f8e3df0 defaults).
    Object *focused = nullptr;                  // +0x28
    std::string default_balloon = "white";      // +0x44
    std::map<std::string, ImageDef> images;     // +0x2c DefineImage
    std::map<std::string, BalloonDef> balloon_defs;   // +0x3c
    std::string font_face = "\xef\xbc\xad\xef\xbc\xb3 \xe3\x82\xb4\xe3\x82\xb7\xe3\x83\x83\xe3\x82\xaf";  // "ＭＳ ゴシック"
    int font_size = 16, font_weight = 400, char_spacing = 0, line_spacing = 0;
    int text_color[3] = {0, 0, 0}, balloon_color[3] = {255, 255, 255};
    float focus_on_x = 0, focus_on_y = 0, focus_on_brightness = 1;     // +0x124..
    float focus_off_x = 0, focus_off_y = 0, focus_off_brightness = 0.5f;
    std::function<bool(const std::string &)> exists;   // a resource file loads (SetImage)
    Object *find(const std::string &name) {     // 0f8e4960
        if (disabled) return nullptr;
        auto alias = aliases.find(name);
        const std::string &target = alias != aliases.end() ? alias->second : name;
        for (auto &o : objects) if (o.name == target) return &o;
        return nullptr;
    }
    // 0f8e4a80: every object's balloons go.
    void clear_balloons() { shown.clear(); for (auto &o : objects) o.balloons.clear(); }
    // 0f8e72d0: focus the object and move it to the end of the list (drawn last).
    int set_focus(const std::string &name) {
        if (disabled) return E_FAIL;
        focus = name;
        Object *o = find(name);
        if (!o) return E_FAIL;
        focused = o;
        for (auto it = objects.begin(); it != objects.end(); ++it)
            if (&*it == o) { objects.splice(objects.end(), objects, it); break; }
        return 0;
    }
    // 0f8e6bd0 (ImageFile/LoadImage/SetImage): a DefineImage name or a path. A
    // flipped object first tries "<name>_r.<ext>" (a mirrored file, drawn
    // unmirrored); otherwise the plain file, then the "_r" one.
    int set_image(const std::string &object, const std::string &image, int a, int b, int c, int d) {
        if (disabled) return E_FAIL;
        Object *o = find(object);
        if (!o) return E_FAIL;
        o->image = image; o->image_path.clear();
        auto def = images.find(image);
        std::string path = image;
        if (def != images.end()) { path = def->second.path; o->def_x = def->second.x; o->def_y = def->second.y; o->anchor_x = def->second.anchor_x; o->anchor_y = def->second.anchor_y; }
        else { o->def_x = a; o->def_y = b; o->anchor_x = c; o->anchor_y = d; }
        std::string mirrored = path;
        size_t dot = path.rfind('.');
        if (dot != std::string::npos) mirrored = path.substr(0, dot) + "_r" + path.substr(dot);
        auto load = [&](const std::string &p) { return exists && exists(p); };
        if (o->flip) {
            if (load(mirrored)) { o->image_path = mirrored; o->mirrored_file = true; }
            else if (load(path)) { o->image_path = path; o->mirrored_file = false; }
        } else {
            if (load(path)) { o->image_path = path; o->mirrored_file = false; }
            else if (load(mirrored)) { o->image_path = mirrored; o->mirrored_file = true; }
        }
        return 0;
    }
    // 0f8e6640: a text piece goes to the focused object's balloon. The first
    // piece creates the balloon (definition: the row's balloon column, else the
    // object's SelectBalloon, else DefaultBalloon); later pieces are appended
    // to the newest balloon's textbox.
    int append_text(const std::string &text, const std::string &column) {
        if (disabled) return E_FAIL;
        if (!text.empty() && text[0] == '@') { set_focus(text.substr(1)); if (!column.empty()) default_balloon = column; return 0; }
        if (!focused) return E_FAIL;
        std::string name = default_balloon;
        if (!focused->selected_balloon.empty()) name = focused->selected_balloon;
        if (!column.empty()) name = column;
        auto def = balloon_defs.find(name);
        if (def == balloon_defs.end()) return E_FAIL;
        if (focused->balloons.empty()) {
            Balloon b; b.def = def->second; b.text = text;
            b.face = def->second.font_family.empty() ? font_face : def->second.font_family;
            b.size = def->second.font_size > 0 ? def->second.font_size : font_size;
            b.weight = font_weight; b.char_spacing = char_spacing; b.line_spacing = line_spacing;
            focused->balloons.push_back(std::move(b));
        } else {
            focused->balloons.back().text += text;
            focused->balloons.back().render.reset();
        }
        return 0;
    }
};

// PLangVM prepare (0f8e4c30), run when the VM is plotted: focus-styled objects
// ease toward the focused/unfocused offset (by a quarter per call, snapping
// within 0.9) and brightness (halfway per call); then every object is copied
// for the draw (0f8e4f10), and each balloon's call count goes up after its copy
// was taken (a balloon is drawn off screen on its first draw).
inline std::vector<Object> prepare(Ext &ext) {
    auto ease = [](float current, float target) {
        double d = std::fabs((double)(current - target));
        return d >= 0.9 ? (float)((double)target * 0.25 + (double)current * 0.75) : target;
    };
    std::vector<Object> copy;
    for (auto &o : ext.objects) {
        if (o.focus_style) {
            bool on = &o == ext.focused;
            o.focus_x = ease(o.focus_x, on ? ext.focus_on_x : ext.focus_off_x);
            o.focus_y = ease(o.focus_y, on ? ext.focus_on_y : ext.focus_off_y);
            o.brightness = ((on ? ext.focus_on_brightness : ext.focus_off_brightness) + o.brightness) * 0.5f;
        } else { o.focus_x = ext.focus_on_x; o.focus_y = ext.focus_on_y; o.brightness = ext.focus_on_brightness; }
        copy.push_back(o);
        for (auto &b : o.balloons) ++b.shown;
    }
    return copy;
}

// Spec parsers of the Balloon command: each scans its cell one character at a
// time for "key:" or "key=" (in the native order), skips spaces and reads an
// integer or a word ending at space, ';', '"', tab or a line break.
inline bool spec_key(const char *p, const char *key) {
    size_t n = strlen(key);
    return strncmp(p, key, n) == 0 && (p[n] == ':' || p[n] == '=');
}
inline const char *spec_value(const char *p) { while (*p == ' ') ++p; return p; }
inline std::string spec_word(const char *p) {
    std::string w;
    while (*p && *p != ' ' && *p != ';' && *p != '"' && *p != '\t' && *p != '\r' && *p != '\n') w += *p++;
    return w;
}
inline void parse_tail(BalloonDef &d, const char *p) {          // 0f8e7920
    for (; *p; ++p) {
        if (spec_key(p, "image")) { p = spec_value(p + 6); d.tail_image = atoi(p); }
        else if (spec_key(p, "align")) {
            p = spec_value(p + 6); d.tail_align = 0;
            if (!strncmp(p, "right", 5)) d.tail_align = 2; else if (!strncmp(p, "center", 6)) d.tail_align = 1;
        }
        else if (spec_key(p, "x")) { p = spec_value(p + 2); d.tail_x = atoi(p); }
        else if (spec_key(p, "y")) { p = spec_value(p + 2); d.tail_y = atoi(p); }
        if (!*p) break;
    }
}
inline void parse_textbox(BalloonDef &d, const char *p) {       // 0f8e7a90
    for (; *p; ++p) {
        if (spec_key(p, "left")) { p = spec_value(p + 5); d.left = atoi(p); }
        else if (spec_key(p, "top")) { p = spec_value(p + 4); d.top = atoi(p); }
        else if (spec_key(p, "width")) { p = spec_value(p + 6); d.width = atoi(p); }
        else if (spec_key(p, "height")) { p = spec_value(p + 7); d.height = atoi(p); }
        else if (spec_key(p, "align")) {
            p = spec_value(p + 6);
            if (!strncmp(p, "left", 4)) d.align = 0; else if (!strncmp(p, "right", 5)) d.align = 2;
            else if (!strncmp(p, "center", 6) || !strncmp(p, "middle", 6)) d.align = 1;
        }
        else if (spec_key(p, "valign")) {
            p = spec_value(p + 7);
            if (!strncmp(p, "top", 3)) d.valign = 0; else if (!strncmp(p, "bottom", 6)) d.valign = 2;
            else if (!strncmp(p, "center", 6) || !strncmp(p, "middle", 6)) d.valign = 1;
        }
        else if (spec_key(p, "wordwrap")) {
            p = spec_value(p + 9);
            if (!strncmp(p, "none", 4)) d.wordwrap = 0; else if (!strncmp(p, "trim", 4)) d.wordwrap = 1; else if (!strncmp(p, "break", 5)) d.wordwrap = 2;
        }
        else if (spec_key(p, "background-image")) { p = spec_value(p + 17); d.background = spec_word(p); }
        else if (spec_key(p, "font-size")) { p = spec_value(p + 10); d.font_size = atoi(p); }
        else if (spec_key(p, "font-family")) { p = spec_value(p + 12); d.font_family = spec_word(p); }
        if (!*p) break;
    }
}
// 0f8e7430/0f8e7760: Balloon,name,type,image,spec... (specs until an empty cell).
inline void define_balloon(Ext &ext, const std::vector<std::string> &argv) {
    if (ext.disabled) return;
    BalloonDef d; d.image = argv[3];
    if (argv[2] == "BALLOON_TYPE_DYNAMIC") { d.type = 1; d.tail_image = -1; }
    else if (argv[2] == "BALLOON_TYPE_STATIC") d.type = 0;
    else return;
    for (size_t i = 4; i < argv.size() && !argv[i].empty(); ++i) {
        const char *s = argv[i].c_str();
        if (!strncmp(s, "tail", 4) && (s[4] == '{' || s[4] == '=')) parse_tail(d, s);
        else if (!strncmp(s, "textb", 5)) parse_textbox(d, s);
        else if (!strncmp(s, "ancho", 5)) {
            for (const char *p = s; *p; ++p) {
                if (spec_key(p, "x")) { p = spec_value(p + 2); d.anchor_x = atoi(p); }
                else if (spec_key(p, "y")) { p = spec_value(p + 2); d.anchor_y = atoi(p); }
                if (!*p) break;
            }
        }
        else if (!strncmp(s, "style", 5) && (s[5] == '[' || s[5] == '=')) {
            for (const char *p = s; *p; ++p) {
                if (spec_key(p, "border")) { p = spec_value(p + 7); d.border = atoi(p); }
                if (!*p) break;
            }
        }
    }
    ext.balloon_defs[argv[1]] = d;
}

// CommandHandler (0f8e3120): one step per interactive(), first step on the
// command's own frame.
struct ExtTask : Task {
    Ext *ext; int type = 0, frame = 0, frames = 0, from_x = 0, from_y = 0, to_x = 0, to_y = 0;
    Object *object = nullptr;
    std::list<std::pair<std::string, std::string>> tokens;   // text pieces and @ / \@ markers
    explicit ExtTask(Ext *e) : ext(e) {}
    int step() override {
        Core &vm = *ext->core;
        switch (type) {
        case 1: case 2: {
            ++frame;
            int x, y;
            if (frames < 1) { x = to_x; y = to_y; }
            else { x = ((frames - frame) * from_x + to_x * frame) / frames; y = ((frames - frame) * from_y + to_y * frame) / frames; }
            if (type == 1) { object->x = x; object->y = y; } else { object->image_x = x; object->image_y = y; }
            return frames <= frame ? 0 : RUNNING;
        }
        case 3:
            ++frame; object->visible = true;
            object->alpha = frames > 0 ? (float)frame / (float)frames : 1.0f;
            if (frames <= frame) { object->alpha = 1.0f; return 0; }
            return RUNNING;
        case 4:
            ++frame;
            object->alpha = frames > 0 ? 1.0f - (float)frame / (float)frames : 0.0f;
            if (frames <= frame) { object->alpha = 0; object->visible = false; return 0; }
            return RUNNING;
        case 7:
            return vm.events[1] == 1 ? 0 : RUNNING;
        case 8: {
            if (tokens.empty()) return 0;
            const std::string &t = tokens.front().first;
            bool wait = t == "@", page = t == "\\@";
            if (wait || page) {
                if (vm.events[1] != 1) return RUNNING;
                tokens.pop_front();
                if (!tokens.empty()) {
                    vm.events[1] = 0;
                    if (page) ext->clear_balloons();
                    return RUNNING;
                }
                ext->clear_balloons();
                return 0;
            }
            ext->shown.push_back(t);
            ext->append_text(t, tokens.front().second);   // 0f8e6640: into the focused object's balloon
            tokens.pop_front();
            return RUNNING;
        }
        default: return E_FAIL;
        }
    }
};

inline int start_task(Ext &ext, std::unique_ptr<ExtTask> task) {
    int r = task->step();
    if (r == RUNNING) { ext.core->tasks.push_back(std::move(task)); return RUNNING; }
    return 0;
}

// 0f8e1530: extension commands. Task commands step once immediately and are
// queued only if still running. Unknown commands return 1.
inline int ext_command(Ext &ext, std::vector<std::string> &argv) {
    const std::string &name = argv[0];
    auto num = [&](int i) { return argv[i].empty() ? 0 : atoi(argv[i].c_str()); };
    if (name == "DefineObject" || name == "Object" || name == "NewObject") {
        if (ext.disabled) return E_FAIL;
        Object o; o.name = argv[1]; o.x = num(2); o.y = num(3); o.flip = argv[4] == "true";
        o.focus_x = ext.focus_off_x; o.focus_y = ext.focus_off_y;   // +0x5c from VM +0x130
        ext.objects.push_back(o);
        return 0;
    }
    if (name == "Move" || name == "MoveImage") {
        Object *o = ext.find(argv[1]);
        if (!o) return E_FAIL;
        auto t = std::unique_ptr<ExtTask>(new ExtTask(&ext));
        t->type = name == "Move" ? 1 : 2; t->object = o; t->frames = num(2);
        t->from_x = name == "Move" ? o->x : o->image_x; t->from_y = name == "Move" ? o->y : o->image_y;
        t->to_x = t->from_x + num(3); t->to_y = t->from_y + num(4);
        return start_task(ext, std::move(t));
    }
    if (name == "SetPosition") {
        Object *o = ext.find(argv[1]);
        if (!o) return E_FAIL;
        o->x = num(2); o->y = num(3);
        return 0;
    }
    if (name == "WaitInput") {
        ext.core->events[1] = 0;
        auto t = std::unique_ptr<ExtTask>(new ExtTask(&ext)); t->type = 7;
        return start_task(ext, std::move(t));
    }
    if (name == "Show" || name == "Hide") {
        Object *o = ext.find(argv[1]);
        if (!o) return E_FAIL;
        auto t = std::unique_ptr<ExtTask>(new ExtTask(&ext));
        t->type = name == "Show" ? 3 : 4; t->object = o; t->frames = num(2);
        return start_task(ext, std::move(t));
    }
    if (name == "Alias") { if (ext.disabled) return E_FAIL; ext.aliases[argv[2]] = argv[1]; return 0; }
    if (name == "SetFocus") { ext.set_focus(argv[1]); return 0; }
    if (name == "ClearBalloon") { ext.clear_balloons(); return 0; }
    if (name == "SetLocale") { ext.locale = argv[1]; return 0; }
    if (name == "EnableSub") { ext.subtitles = argv[1] == "true"; return 0; }
    if (name == "EnableFocusStyle") {
        if (ext.disabled) return 0;
        if (Object *o = ext.find(argv[1])) o->focus_style = argv[2] == "true";
        return 0;
    }
    if (name == "SetImage" || name == "ImageFile" || name == "LoadImage") {
        ext.set_image(argv[1], argv[2], num(3), num(4), num(5), num(6)); ext.settings[name + "\x1f" + argv[1]] = argv; return 0;
    }
    auto clamp255 = [](int v) { return v < 0 ? 0 : v > 255 ? 255 : v; };
    if (name == "DefineImage") { if (!ext.disabled) ext.images[argv[1]] = ImageDef{argv[2], num(3), num(4), num(5), num(6)}; }
    else if (name == "SetDefaultBalloon" || name == "DefaultBalloon") ext.default_balloon = argv[1];
    else if (name == "SelectBalloon") { if (Object *o = ext.find(argv[1])) o->selected_balloon = argv[2]; }
    else if (name == "Balloon") define_balloon(ext, argv);
    else if (name == "FontFace") ext.font_face = argv[1].empty() ? Ext().font_face : argv[1];
    else if (name == "FontSize") ext.font_size = std::max(1, num(1));
    else if (name == "FontWeight") ext.font_weight = std::max(0, num(1));
    else if (name == "TextColor") { ext.text_color[0] = num(1); ext.text_color[1] = num(2); ext.text_color[2] = num(3); }
    else if (name == "BalloonColor") { for (int i = 0; i < 3; ++i) ext.balloon_color[i] = clamp255(num(1 + i)); }
    else if (name == "FontSpacing") { ext.char_spacing = num(1); ext.line_spacing = num(2); }
    else if (name == "SetFocusOffset") { ext.focus_on_x = (float)num(1); ext.focus_on_y = (float)num(2); ext.focus_off_x = (float)num(3); ext.focus_off_y = (float)num(4); }
    else if (name == "SetFocusBrightness") { ext.focus_on_brightness = (float)num(1) / 100.0f; ext.focus_off_brightness = (float)num(2) / 100.0f; }
    static const char *state_only[] = {"ImageFile", "LoadImage", "DefineImage", "SetDefaultBalloon", "DefaultBalloon",
        "SelectBalloon", "BlankLineSkip", "FontFace", "FontSize", "FontWeight", "RubyFontFace", "RubyFontSize",
        "TextColor", "Balloon", "BalloonColor", "FontSpacing", "SetFocusOffset", "SetFocusBrightness"};
    for (const char *s : state_only) if (name == s) { ext.settings[name + "\x1f" + argv[1]] = argv; return 0; }
    return 1;
}

// 0f8e2ae0: rows whose first cell is text. "@name[,side[,balloon]]" sets the
// speaker; other text is split at '@' (wait for event 1) and at a backslash
// before a line break (wait, then clear) and shown one piece per step.
inline int ext_row(Ext &ext, const char *text, std::vector<std::string> &argv) {
    if (!text || !*text) { ext.clear_balloons(); return 0; }
    if (*text == '@') {
        // "@name[,balloon[,image]]": focus (0f8e72d0), the object's balloon and its image.
        std::string who = text + 1;
        ext.set_focus(who);
        if (!argv[0].empty() && !ext.disabled) if (Object *o = ext.find(who)) o->selected_balloon = argv[0];
        if (!argv[1].empty()) ext.set_image(who, argv[1], 0, 0, 0, 0);
        return 0;
    }
    auto t = std::unique_ptr<ExtTask>(new ExtTask(&ext));
    t->type = 8;
    std::string s = text, piece;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '@') { t->tokens.push_back({piece, argv[0]}); t->tokens.push_back({"@", ""}); piece.clear(); continue; }
        if (s[i] == '\\' && i + 1 < s.size() && (s[i + 1] == '\r' || s[i + 1] == '\n')) {
            t->tokens.push_back({piece, argv[0]}); t->tokens.push_back({"\\@", ""}); piece.clear();
            if (s[i + 1] == '\r' && i + 2 < s.size() && s[i + 2] == '\n') ++i;
            ++i;
            continue;
        }
        piece += s[i];
    }
    if (!piece.empty()) t->tokens.push_back({piece, argv[0]});
    ext.core->events[1] = 0;
    return start_task(ext, std::move(t));
}

#ifndef PROBE_PLANG_NO_SQUIRREL
// ---------------------------------------------------------------- SqFunction
// lang_squirrel 05dedf20: the code runs on a new thread of the main VM with
// the root table as `this`; a thread left suspended becomes a task woken once
// per step until it finishes.
// Set while the VM closes: instances (and their tasks) are released after the
// VM's reference table is gone, so tasks must not release their threads then.
inline bool &closing() { static bool c = false; return c; }
struct SqTask : Task {
    HSQUIRRELVM main, thread; HSQOBJECT handle;
    SqTask(HSQUIRRELVM m, HSQUIRRELVM t, HSQOBJECT h) : main(m), thread(t), handle(h) {}
    ~SqTask() override { if (!closing()) sq_release(main, &handle); }
    int step() override {
        if (sq_getvmstate(thread) != SQ_VMSTATE_SUSPENDED) return 0;
        if (SQ_FAILED(sq_wakeupvm(thread, SQFalse, SQFalse, SQFalse, SQFalse))) return E_FAIL;
        return sq_getvmstate(thread) == SQ_VMSTATE_SUSPENDED ? RUNNING : 0;
    }
};
inline HSQUIRRELVM &main_vm() { static HSQUIRRELVM v = nullptr; return v; }
inline int sq_command(Core &vm, std::vector<std::string> &argv) {
    if (argv[0] == "SqEnableCodecache") return 0;
    if (argv[0] != "SqFunction") return 1;
    HSQUIRRELVM v = main_vm();
    SQInteger top = sq_gettop(v);
    HSQUIRRELVM thread = sq_newthread(v, 0x100);
    HSQOBJECT handle; sq_resetobject(&handle);
    sq_getstackobj(v, -1, &handle); sq_addref(v, &handle); sq_pop(v, 1);
    const std::string &code = argv[1];
    if (SQ_SUCCEEDED(sq_compilebuffer(thread, code.c_str(), (SQInteger)code.size(), "lang_squirrel3.1", SQFalse))) {
        sq_pushroottable(thread);
        sq_call(thread, 1, SQFalse, SQTrue);
        if (sq_getvmstate(thread) == SQ_VMSTATE_SUSPENDED) {
            vm.tasks.push_back(std::unique_ptr<Task>(new SqTask(v, thread, handle)));
            sq_settop(v, top);
            return 0;
        }
        sq_pop(thread, 1);
    }
    sq_release(v, &handle);
    sq_settop(v, top);
    return 0;
}

// ---------------------------------------------------------------- Squirrel binding
struct Instance { std::unique_ptr<Core> core; Ext ext; };
inline std::vector<CommandHandler> &command_list() { static std::vector<CommandHandler> list; return list; }
inline std::vector<RowHandler> &row_list() { static std::vector<RowHandler> list; return list; }
inline Loader &loader() { static Loader l; return l; }
inline char &type_tag() { static char tag; return tag; }
inline HSQOBJECT &vm_class() { static HSQOBJECT c; return c; }

inline Instance *self(HSQUIRRELVM v, SQInteger index = 1) {
    SQUserPointer p = nullptr;
    if (SQ_FAILED(sq_getinstanceup(v, index, &p, &type_tag())) || !p) return nullptr;
    return (Instance *)p;
}
inline SQInteger release(SQUserPointer p, SQInteger) { delete (Instance *)p; return 0; }

inline SQInteger createvm(HSQUIRRELVM v) {
    if (sq_gettop(v) != 2) return sq_throwerror(v, "invalid arguments (USAGE: _plang_createvm(_st_filepath))");
    const SQChar *path = ""; sq_getstring(v, 2, &path);
    auto *instance = new Instance;
    instance->core.reset(new Core);
    instance->core->load_file = loader();
    instance->core->commands = &command_list();
    instance->core->row_handlers = &row_list();
    instance->core->events[1] = 1;  // keep the standalone host's deterministic default
    // SetImage needs to know which files load (it tries the "_r" variants).
    instance->ext.exists = [](const std::string &file) { std::vector<char> bytes; return loader() && loader()(file, bytes); };
    if (!instance->core->load(path)) instance->core.reset();
    else { instance->ext.core = instance->core.get(); instance->core->bound = &instance->ext; }
    sq_pushobject(v, vm_class()); sq_createinstance(v, -1); sq_remove(v, -2);
    sq_setinstanceup(v, -1, instance); sq_setreleasehook(v, -1, release);
    return 1;
}
inline SQInteger load_stringtable(HSQUIRRELVM v) {
    if (sq_gettop(v) != 3) return sq_throwerror(v, "invalid arguments (USAGE: _plang_load_stringtable(_vm, _st_filepath))");
    Instance *in = self(v, 2);
    if (!in) return sq_throwerror(v, "invalid instance");
    const SQChar *path = nullptr; sq_getstring(v, 3, &path);
    bool ok = false;
    std::vector<char> bytes;
    if (path && in->core && loader() && loader()(path, bytes)) { in->core->strings.reset(new Table(Table::parse(bytes))); ok = true; }
    else if (in->core) in->core->strings.reset();
    sq_pushbool(v, ok ? SQTrue : SQFalse);
    return 1;
}
inline SQInteger get_stringliteral(HSQUIRRELVM v) {
    if (sq_gettop(v) != 3) return sq_throwerror(v, "invalid arguments (USAGE: _plang_get_stringliteral(_vm, _index))");
    Instance *in = self(v, 2);
    if (!in) return sq_throwerror(v, "invalid instance");
    SQInteger index = 0; sq_getinteger(v, 3, &index);
    const char *s = in->core && in->core->strings ? in->core->strings->get(0, (int)index) : nullptr;
    if (!s) return 0;
    sq_pushstring(v, s, -1);
    return 1;
}
#define PLANG_SELF Instance *in = self(v); if (!in) return sq_throwerror(v, "invalid instance");
inline SQInteger m_interactive(HSQUIRRELVM v) { PLANG_SELF if (!in->core) return sq_throwerror(v, "VM is null"); in->core->interactive(); return 0; }
inline SQInteger m_getstate(HSQUIRRELVM v) { PLANG_SELF sq_pushinteger(v, in->core ? in->core->state : 2); return 1; }
inline SQInteger m_setevent(HSQUIRRELVM v) { PLANG_SELF SQInteger n = 0; sq_getinteger(v, 2, &n); if (in->core) in->core->events[(unsigned char)n] = 1; return 0; }
inline SQInteger m_resetevent(HSQUIRRELVM v) { PLANG_SELF SQInteger n = 0; sq_getinteger(v, 2, &n); if (in->core) in->core->events[(unsigned char)n] = 0; return 0; }
inline SQInteger m_getevent(HSQUIRRELVM v) { PLANG_SELF SQInteger n = 0; sq_getinteger(v, 2, &n); sq_pushbool(v, in->core && in->core->events[(unsigned char)n] ? SQTrue : SQFalse); return 1; }
inline SQInteger m_setposition(HSQUIRRELVM v) {
    PLANG_SELF
    const SQChar *name = ""; sq_getstring(v, 2, &name);
    SQInteger x = 0, y = 0; sq_getinteger(v, 3, &x); sq_getinteger(v, 4, &y);
    if (Object *o = in->ext.find(name)) { o->x = (int)x; o->y = (int)y; }
    return 0;
}
inline std::vector<std::string> padded(std::initializer_list<std::string> items) { std::vector<std::string> a(items); a.resize(a.size() + 64); return a; }
inline SQInteger m_goto(HSQUIRRELVM v) { PLANG_SELF const SQChar *l = ""; sq_getstring(v, 2, &l); if (in->core && !in->ext.disabled) { auto a = padded({"GoTo", l}); in->core->go_to(a); } return 0; }
inline SQInteger m_gosub(HSQUIRRELVM v) { PLANG_SELF const SQChar *l = ""; sq_getstring(v, 2, &l); if (in->core && !in->ext.disabled) { auto a = padded({"GoSub", l}); in->core->gosub(a); } return 0; }
inline SQInteger m_message(HSQUIRRELVM v) { PLANG_SELF const SQChar *t = ""; sq_getstring(v, 2, &t); in->ext.shown.push_back(t); in->ext.append_text(t, ""); return 0; }
inline SQInteger m_clear_balloon(HSQUIRRELVM v) { PLANG_SELF in->ext.clear_balloons(); return 0; }
inline SQInteger m_wait_input(HSQUIRRELVM v) { PLANG_SELF if (in->core) { auto a = padded({"WaitInput"}); ext_command(in->ext, a); } return 0; }
inline SQInteger m_set(HSQUIRRELVM v) {
    PLANG_SELF const SQChar *k = "", *val = ""; sq_getstring(v, 2, &k); sq_getstring(v, 3, &val);
    if (in->core && in->core->running()) in->core->globals[k] = val;
    return 0;
}
inline SQInteger m_exec(HSQUIRRELVM v) {
    SQInteger n = sq_gettop(v) - 1;
    if (n < 1) return sq_throwerror(v, "invalid arguments");
    PLANG_SELF
    std::vector<std::string> argv;
    for (SQInteger i = 0; i < n; ++i) { const SQChar *s = ""; sq_getstring(v, i + 2, &s); argv.push_back(s ? s : ""); }
    argv.resize(argv.size() + 64);
    if (in->core && in->core->exec(argv) < 0) return sq_throwerror(v, "command execute failed");
    return 0;
}
// Subtitles come from the string table; without one there is nothing to return.
inline SQInteger m_getsub(HSQUIRRELVM v) { PLANG_SELF return 0; }
inline SQInteger m_getroutinename(HSQUIRRELVM v) {
    PLANG_SELF
    std::string name = in->core && !in->core->routine.empty() ? in->core->routine.back() : "";
    if (name.size() >= 1000) return 0;
    sq_pushstring(v, name.c_str(), -1);
    return 1;
}
#undef PLANG_SELF

// Registers the class and handler lists; `reg` is the host's traced native registration.
template<class Reg> void install(HSQUIRRELVM v, Loader load, Reg reg) {
    main_vm() = v;
    loader() = std::move(load);
    if (command_list().empty()) {
        command_list().push_back([](Core &vm, std::vector<std::string> &argv) { return vm.bound ? ext_command(*(Ext *)vm.bound, argv) : 1; });
        command_list().push_back(sq_command);
        command_list().push_back(core_command);
        row_list().push_back([](Core &vm, const char *text, std::vector<std::string> &argv) { return vm.bound ? ext_row(*(Ext *)vm.bound, text, argv) : 1; });
    }
    sq_newclass(v, SQFalse); sq_settypetag(v, -1, &type_tag());
    struct M { const char *name; SQFUNCTION f; };
    for (M m : {M{"interactive", m_interactive}, M{"getstate", m_getstate}, M{"setevent", m_setevent}, M{"getevent", m_getevent},
                M{"resetevent", m_resetevent}, M{"setposition", m_setposition}, M{"goto", m_goto}, M{"gosub", m_gosub},
                M{"message", m_message}, M{"clear_balloon", m_clear_balloon}, M{"wait_input", m_wait_input}, M{"set", m_set},
                M{"exec", m_exec}, M{"getsub", m_getsub}, M{"getroutinename", m_getroutinename}}) {
        sq_pushstring(v, m.name, -1); sq_newclosure(v, m.f, 0); sq_newslot(v, -3, SQFalse);
    }
    sq_resetobject(&vm_class()); sq_getstackobj(v, -1, &vm_class()); sq_addref(v, &vm_class()); sq_pop(v, 1);
    reg(v, "_plang_createvm", createvm);
    reg(v, "_plang_load_stringtable", load_stringtable);
    reg(v, "_plang_get_stringliteral", get_stringliteral);
}
#endif
}
#endif
