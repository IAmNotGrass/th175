// std::atof for the plain decimals of the game's timeline files ("12", "-3.5", ".25"), without
// libc: Emscripten's strtod works in 128-bit long double, done in software (__multf3,
// __floatscan), and the GIF timelines read on the frame a story event starts spent ~1.3 ms in it.
//
// For an optional '-', at most 15 digits and an optional '.', followed only by spaces or tabs,
// the value is m / 10^k with m < 2^53 and k <= 15: both exact doubles, so the one IEEE division
// is the correctly rounded result, which is what strtod gives (musl and glibc both round
// correctly). Anything else goes to std::atof. tools/test_number.cpp compares the bits.
#pragma once
#include <cstdlib>

namespace probe_number {

inline double atof(const char *s) {
    static const double tens[] = {1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11, 1e12, 1e13, 1e14, 1e15};
    const char *p = s;
    const bool negative = *p == '-';
    if (negative) ++p;
    unsigned long long m = 0;
    int digits = 0, fraction = 0;
    bool point = false;
    for (;; ++p) {
        if (*p >= '0' && *p <= '9') {
            if (++digits > 15) return std::atof(s);
            m = m * 10 + (unsigned)(*p - '0');
            if (point) ++fraction;
        } else if (*p == '.' && !point) {
            point = true;
        } else {
            break;
        }
    }
    if (!digits) return std::atof(s);
    while (*p == ' ' || *p == '\t') ++p;
    if (*p) return std::atof(s);
    double value = (double)m / tens[fraction];
    return negative ? -value : value;
}

}  // namespace probe_number
