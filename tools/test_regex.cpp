// Checks probe_regex::Simple against std::regex (ECMAScript) on the game's patterns and on
// random patterns of the same kind: every pattern Simple takes must give std::regex's answer
// for regex_match and regex_search on every text. Built with em++ by tools/test_parsers.mjs so
// the reference is the libc++ the web build links (a host g++ build checks libstdc++).
#include "probe_regex.hpp"
#include <cstdint>
#include <cstdio>
#include <regex>
#include <string>
#include <vector>

static uint32_t state = 12345;
static uint32_t next(uint32_t n) { state = state * 1103515245u + 12345u; return (state >> 8) % n; }

static int failures = 0;
static long checked = 0;
static void check(const std::string &pattern, const std::vector<std::string> &texts) {
    probe_regex::Simple simple;
    if (!simple.parse(pattern.c_str())) return;
    std::regex reference;
    try { reference = std::regex(pattern); }
    catch (const std::regex_error &) { std::printf("Simple takes %s, std::regex does not\n", pattern.c_str()); ++failures; return; }
    for (const auto &text : texts) {
        for (bool search : {false, true}) {
            const bool want = search ? std::regex_search(text.c_str(), reference) : std::regex_match(text.c_str(), reference);
            const bool got = simple.run(text.c_str(), search);
            ++checked;
            if (want != got && failures++ < 20)
                std::printf("%s /%s/ on \"%s\": std::regex %d, Simple %d\n", search ? "search" : "match", pattern.c_str(), text.c_str(), want, got);
        }
    }
}

int main() {
    const char *game[] = {".*[0-9][a-z]", ".*[^e]_stage[0-9]", ".*_stage[0-9]", ".*reimu.*", "gouyoku_flandre_.*",
                          "flandre_stage[0-9]_easy", "flandre_stage[0-9]_normal", "flandre_stage[0-9]_hard"};
    std::vector<std::string> texts = {"", "reimu_stage1", "marisa_stage3", "flandre_stage2_easy", "flandre_stage2_hard",
        "gouyoku_flandre_a", "gouyoku_interlude", "reimu_stage1.nut.continue", "flandre_stage1", "a1b", "x9z", "stage1",
        "_stage1", "e_stage1", "re_stage9", "kanako_stage10", "reimu\nmarisa", "reimu\r", "\xe9\x9c\x8a\xe5\xa4\xa2_stage1"};
    const std::string alphabet = std::string("abe_019zZ.-/\n\r") + "\x80\xc3\xff";
    for (int i = 0; i < 3000; ++i) {
        std::string t;
        for (uint32_t n = next(14); n--;) t += alphabet[next((uint32_t)alphabet.size())];
        texts.push_back(t);
    }
    int supported = 0;
    for (const char *p : game) {
        probe_regex::Simple s;
        if (!s.parse(p)) { std::printf("game pattern %s not taken\n", p); ++failures; }
        check(p, texts);
        ++supported;
    }
    // Random patterns: literals, '.', classes (ranges, negation), '*', plus some Simple must refuse.
    const char *pieces[] = {"a", "b", "e", "_", "0", "9", "z", ".", ".*", "a*", "[0-9]", "[a-z]", "[^e]", "[^0-9]",
                            "[ab_]", "[^\n]", "[\x80-\xff]", "[a-]", "a+", "(a)", "a|b", "\\d", "^", "$", "[]", "a{2}", "?"};
    for (int i = 0; i < 4000; ++i) {
        std::string p;
        for (uint32_t n = 1 + next(5); n--;) p += pieces[next(sizeof pieces / sizeof *pieces)];
        probe_regex::Simple s;
        if (s.parse(p.c_str())) { ++supported; check(p, std::vector<std::string>(texts.begin(), texts.begin() + 400)); }
    }
    if (failures) { std::printf("REGEX_FAILED %d\n", failures); return 1; }
    std::printf("REGEX_OK patterns=%d answers=%ld\n", supported, checked);
    return 0;
}
