// Squirrel's _regex_match / _regex_search for the patterns the game uses: literal characters,
// '.', '[...]' classes (ranges, a leading '^') and '*' after any of them. story_event.nut has
// five such patterns ('.*[^e]_stage[0-9]', '.*reimu.*', ...); libc++'s std::regex spent 5.7 ms
// compiling and matching them on the frame the first story event starts.
//
// The answer is whether the pattern's language holds the whole text (match) or some substring
// of it (search). For this subset libc++'s ECMAScript engine gives that same yes/no: it
// backtracks until one path matches. '.' takes any byte but '\n' and '\r'; a class compares
// bytes unsigned, as libc++ compares the one-character strings of its ranges.
// parse() returns false for anything else, and the caller uses std::regex.
// tools/test_regex.cpp checks every answer against libc++.
#pragma once
#include <bitset>
#include <cstring>
#include <string>
#include <vector>

namespace probe_regex {

struct Simple {
    struct Atom { std::bitset<256> set; bool star = false; };
    std::vector<Atom> atoms;

    bool parse(const char *p) {
        atoms.clear();
        if (!p || !*p) return false;
        for (size_t i = 0; p[i];) {
            Atom a;
            const unsigned char c = (unsigned char)p[i];
            if (c == '.') {
                a.set.set(); a.set.reset('\n'); a.set.reset('\r'); ++i;
            } else if (c == '[') {
                ++i;
                bool negate = false;
                if (p[i] == '^') { negate = true; ++i; }
                bool any = false;
                while (p[i] && p[i] != ']') {
                    const unsigned char lo = (unsigned char)p[i];
                    if (!plain_in_class(lo)) return false;
                    if (p[i + 1] == '-' && p[i + 2] && p[i + 2] != ']') {
                        const unsigned char hi = (unsigned char)p[i + 2];
                        if (!plain_in_class(hi) || hi < lo) return false;
                        for (unsigned b = lo; b <= hi; ++b) a.set.set(b);
                        i += 3;
                    } else {
                        if (p[i + 1] == '-') return false;   // a '-' before ']' is left to std::regex
                        a.set.set(lo); ++i;
                    }
                    any = true;
                }
                if (p[i] != ']' || !any) return false;
                ++i;
                if (negate) a.set.flip();
                a.set.reset(0);
            } else if (plain(c)) {
                a.set.set(c); ++i;
            } else {
                return false;
            }
            if (p[i] == '*') {
                a.star = true; ++i;
                if (p[i] == '*' || p[i] == '+' || p[i] == '?' || p[i] == '{') return false;
            }
            atoms.push_back(a);
        }
        return true;
    }

    // Whole text (search=false) or any substring of it (search=true).
    bool run(const char *text, bool search) const {
        const size_t n = atoms.size();
        std::vector<char> now(n + 1, 0), next(n + 1, 0);
        auto close = [&](std::vector<char> &s) {
            for (size_t i = 0; i < n; ++i) if (s[i] && atoms[i].star) s[i + 1] = 1;
        };
        now[0] = 1; close(now);
        if (search && now[n]) return true;
        for (const char *t = text; *t; ++t) {
            const unsigned char c = (unsigned char)*t;
            std::fill(next.begin(), next.end(), 0);
            bool alive = false;
            for (size_t i = 0; i < n; ++i) {
                if (!now[i] || !atoms[i].set.test(c)) continue;
                next[atoms[i].star ? i : i + 1] = 1; alive = true;
            }
            if (search) { next[0] = 1; alive = true; }
            close(next);
            now.swap(next);
            if (search && now[n]) return true;
            if (!alive) return false;
        }
        return now[n] != 0;
    }

private:
    static bool plain(unsigned char c) {
        return c && !std::strchr("^$\\.*+?()[]{}|", c);
    }
    static bool plain_in_class(unsigned char c) {
        return c && !std::strchr("\\[]^-", c);
    }
};

}  // namespace probe_regex
