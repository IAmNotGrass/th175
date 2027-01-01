#include "interfaces.hpp"
namespace AVS { namespace KeyBuffer {

Services services;
Api* instance;
const Constants labels = {
    "Unknown exception",
    "bad allocation",
    "keybuffer_api",
    "%s: %s",
    "Allocation failure for KeyBufferAPI.",
    "Squirrel not found.",
    "failed to regist APIs for squirrel.",
    "initialized.",
    "keybuffer_api returned invalid refcount.",
    "released.",
    {{0x7f00ded2u, 0x4f71cbacu, 0x086ef185u, 0x7d7e99f5u}},
    {{0x6d5c1f70u, 0x48825294u, 0xfc8a85beu, 0x8d2c720bu}},
    {{0x1db3d422u, 0x4f21fab9u, 0x777b028bu, 0x363891c0u}},
    {{0xba966f89u, 0x4a31810du, 0x2e6acda5u, 0xc746a5a1u}},
    {{0x52c6a3e8u, 0x42d0bc66u, 0x458171bdu, 0xbbcc1331u}},
    {{0xdd96b6ecu, 0x4d61e1e9u, 0xad96df81u, 0xb0e9d405u}},
    "_keybuffer_flush",
    "_keybuffer_getchar",
    "_keybuffer_enableime",
    "_keybuffer_getevent",
    "invalid arguments. (USAGE: _keybuffer_flush();)",
    "invalid arguments. (USAGE: _keybuffer_getchar();)",
    "invalid arguments. (USAGE: _keybuffer_getevent();)",
};
} } // namespace AVS::KeyBuffer
