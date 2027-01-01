namespace avs {
void MtEngine::seed(unsigned value) {
    // Writing state before updating previous matters to x86 register allocation.
    unsigned previous = state[0] = value;
    for (unsigned i = 1; i < 624; ++i) {
        previous = state[i] = i + 1812433253u * (previous ^ (previous >> 30));
    }
    index = 624;
}

int Mt::seed(unsigned value) {
    engine.seed(value);
    return 0;
}

unsigned Mt::next() {
    return engine.generate() & 0x7fffffu;
}

// Each refill reads the previous 624 words and produces the other half.
unsigned MtEngine::generate() {
    const unsigned n = 624, m = 397;
    if (index == n) {
        for (unsigned i = n; i < 2 * n; ++i) {
            unsigned y = (state[i - n] & 0x80000000u) | (state[i - n + 1] & 0x7fffffffu);
            state[i] = (y >> 1) ^ ((y & 1) ? 0x9908b0dfu : 0) ^ state[i - n + m];
        }
    } else if (index >= 2 * n) {
        unsigned i;
        for (i = 0; i < n - m; ++i) {
            unsigned y = (state[i + n] & 0x80000000u) | (state[i + n + 1] & 0x7fffffffu);
            state[i] = state[i + n + m] ^ ((y & 1) ? 0x9908b0dfu : 0) ^ (y >> 1);
        }
        for (; i < n - 1; ++i) {
            unsigned y = (state[i + n] & 0x80000000u) | (state[i + n + 1] & 0x7fffffffu);
            state[i] = state[i - (n - m)] ^ ((y & 1) ? 0x9908b0dfu : 0) ^ (y >> 1);
        }
        unsigned y = (state[2 * n - 1] & 0x80000000u) | (state[0] & 0x7fffffffu);
        state[n - 1] = state[m - 1] ^ ((y & 1) ? 0x9908b0dfu : 0) ^ (y >> 1);
        index = 0;
    }
    unsigned y = state[index++];
    y ^= (y >> 11) & mask;
    y ^= (y << 7) & 0x9d2c5680u;
    y ^= (y << 15) & 0xefc60000u;
    return y ^ (y >> 18);
}

int Lcg::seed(unsigned value) {
    state = value % 2147483647u;
    if (!state) state = 1;
    return 0;
}

unsigned Lcg::next() {
    const unsigned long long product = 48271ull * state;
    state = static_cast<unsigned>(product - (product / 2147483647u) * 2147483647u);
    return state;
}

Mt::Mt() {
    references = 1;
    // Keep the initial mask store ordered without changing reads in generate().
    volatile unsigned& initialMask = engine.mask;
    initialMask = ~0u;
    engine.seed(5489u);
}
Lcg::Lcg() {
    references = 1;
    state = 1;
}

Generator* Api::create(unsigned type) {
    switch (type) {
    case 1: return new Mt;
    default: return new Lcg;
    }
}
} // namespace avs
