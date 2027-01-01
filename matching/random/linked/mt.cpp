#include "interfaces.hpp"
namespace AVS { namespace Random {

Services services;

GeneratorMT19937::GeneratorMT19937() {
    references = 1;
    // Keep the initial mask store ordered without changing reads in generate().
    volatile unsigned& initialMask = engine.mask;
    initialMask = ~0u;
    engine.seed(5489u);
}
} } // namespace AVS::Random
