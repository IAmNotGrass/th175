// probe_number::atof against std::atof, bit for bit: the forms it computes itself (integers,
// decimals, signs, a trailing space) and forms it must leave to libc (exponents, '+', 16+ digits,
// leading spaces, trailing text). Prints NUMBER_OK.
#include "probe_number.hpp"
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

static uint32_t state = 4242;
static uint32_t next(uint32_t n) { state = state * 1103515245u + 12345u; return (state >> 8) % n; }

int main() {
    std::vector<std::string> texts = {"0", "-0", "12", "-3.5", ".25", "1.", "-.5", "007", "0.1", "0.3", "123456789012345",
        "1234567890123456", "999999999999999", "0.000000000000001", "1e3", "+5", " 5", "5 ", "5\t", "5px", "", "-", ".",
        "1.2.3", "--1", "3.14159265358979", "-2.5e-3", "inf", "nan", "0x10", "12,5", "1 2"};
    const char alphabet[] = "0123456789.-+ e";
    for (int i = 0; i < 400000; ++i) {
        std::string t;
        if (next(4)) {   // mostly well-formed decimals of varying length
            if (next(3) == 0) t += '-';
            for (uint32_t n = 1 + next(17); n--;) t += (char)('0' + next(10));
            if (next(2)) { size_t at = next((uint32_t)t.size() + 1); if (at == 0 || t[at - 1] != '-') t.insert(at, "."); }
            if (next(8) == 0) t += ' ';
        } else {
            for (uint32_t n = next(10); n--;) t += alphabet[next(sizeof alphabet - 1)];
        }
        texts.push_back(t);
    }
    int failures = 0;
    for (const auto &t : texts) {
        const double want = std::atof(t.c_str()), got = probe_number::atof(t.c_str());
        uint64_t a, b;
        std::memcpy(&a, &want, 8); std::memcpy(&b, &got, 8);
        if (a != b && failures++ < 20) std::printf("\"%s\": atof %.17g, probe_number %.17g\n", t.c_str(), want, got);
    }
    if (failures) { std::printf("NUMBER_FAILED %d\n", failures); return 1; }
    std::printf("NUMBER_OK texts=%zu\n", texts.size());
    return 0;
}
