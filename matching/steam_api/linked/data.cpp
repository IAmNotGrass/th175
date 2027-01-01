#include "interfaces.hpp"
namespace AVS {
namespace Steam {
Services services = {};
const Labels labels = {"IWin32GameApp not found",
                       "IGameLoop not found",
                       "Steam is not running",
                       "initialized.",
                       "released.",
                       "Controller Disconnected",
                       "Pause",
                       "Controller Disconnected",
                       {{0x7f00ded2u, 0x4f71cbacu, 0x86ef185u, 0x7d7e99f5u}},
                       {{0x6d5c1f70u, 0x48825294u, 0xfc8a85beu, 0x8d2c720bu}},
                       {{0x1db3d422u, 0x4f21fab9u, 0x777b028bu, 0x363891c0u}},
                       {{0x52c6a3e8u, 0x42d0bc66u, 0x458171bdu, 0xbbcc1331u}},
                       {{0xe093e0eb, 0x4b1b41f1, 0xd746e19e, 0x6083df21}}};
} // namespace Steam
} // namespace AVS
