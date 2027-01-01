// The two log strings precede the exception messages emitted by <new>.
extern const char *const moduleName = "regex";
extern const char *const messageFormat = "%s: %s";
#include <new>
#include <cstdlib>
#define AVS_INTERFACES_ONLY
#include "avs_abi.hpp"

#include "allocation.hpp"
#include "array.hpp"
#include "labels.hpp"

const Labels labels = {
    "Allocation failure for RegexAPI.",
    "squirrel interface not found",
    "Initialize failure",
    "initialized",
    "regex_api returned invalid refcount.",
    "released",
    {{0x7f00ded2, 0x4f71cbac, 0x086ef185, 0x7d7e99f5}},
    {{0x6d5c1f70, 0x48825294, 0xfc8a85be, 0x8d2c720b}},
    {{0x1db3d422, 0x4f21fab9, 0x777b028b, 0x363891c0}},
    {{0xba966f89, 0x4a31810d, 0x2e6acda5, 0xc746a5a1}},
    {{0xe6fbf94f, 0x4d796cf1, 0xdc24eaa3, 0x97f8d01d}},
    "_regex_match",
    "_regex_search",
    "invalid arguments. (USAGE: _regex_match(_st_text, _st_regex);)",
    "invalid arguments. (USAGE: _regex_match(_st_text, _st_regex);)",
};
