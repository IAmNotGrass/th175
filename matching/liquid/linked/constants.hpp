#pragma once
struct Labels {
    alignas(4) char unknownException[18];
    alignas(4) char badAllocation[15];
#define LIQUID_TEXT(name, value) alignas(4) char name[sizeof(value)];
#define LIQUID_ID(name, ...) Id name;
#define LIQUID_PARAMETERS float radius, viscosity, scale, pressure, limit, density, damping, mass;
#include "values.hpp"
#undef LIQUID_TEXT
#undef LIQUID_ID
#undef LIQUID_PARAMETERS
};
static_assert(sizeof(Labels) == 0x428, "liquid constants");
extern const Labels labels;
static constexpr const char *unknownException = labels.unknownException;
static constexpr const char *badAllocation = labels.badAllocation;
