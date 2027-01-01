#pragma once
struct Labels {
    alignas(4) char unknownException[18];
    alignas(4) char badAllocation[15];
#define INPUT_TEXT(name, value) alignas(4) char name[sizeof(value)];
#define INPUT_ID(name, ...) Id name;
#include "values.hpp"
#undef INPUT_ID
#undef INPUT_TEXT
};
extern const Labels labels;
static constexpr const char *unknownException = labels.unknownException;
static constexpr const char *badAllocation = labels.badAllocation;
