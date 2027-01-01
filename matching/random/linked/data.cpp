#include "interfaces.hpp"
namespace AVS { namespace Random {

// The linker places this slot before instance and the remaining service pointers.
ScriptService* script;
const Constants labels = {
    "Unknown exception",
    "bad allocation",
    "random_api",
    "%s: %s",
    "Allocation failure for RandomAPI.",
    "Squirrel not found.",
    "Initialize failure for vspace.",
    "initialized.",
    "random_api returned invalid refcount.",
    "released.",
    {{0x7f00ded2u, 0x4f71cbacu, 0x086ef185u, 0x7d7e99f5u}},
    {{0x6d5c1f70u, 0x48825294u, 0xfc8a85beu, 0x8d2c720bu}},
    {{0x1db3d422u, 0x4f21fab9u, 0x777b028bu, 0x363891c0u}},
    {{0xba966f89u, 0x4a31810du, 0x2e6acda5u, 0xc746a5a1u}},
    {{0xc5355fbau, 0x4dc38111u, 0xbb2343aau, 0x536c362cu}},
    {{0xc5355fbau, 0x4dc38111u, 0xbb2343aau, 0x536c362cu}},
    {{0x54c79f53u, 0x465d7ef7u, 0x4d4256b2u, 0x70a86362u}},
    "_random_create_generator",
    "RANDOM_ALGORITHM_STD",
    "RANDOM_ALGORITHM_MT19937",
    "invalid arguments. (USAGE: _random_create_generator(_algorithm, [_seed]);)",
    "srand",
    "rand",
    "_call",
    "invalid instance",
    "invalid instance",
};
} } // namespace AVS::Random
