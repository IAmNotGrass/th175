#define _CRT_SECURE_NO_WARNINGS
#include <cstdio>
#define AVS_INTERFACES_ONLY
#include "avs_abi.hpp"
#include "labels.hpp"
namespace AVS {
namespace System {
void buildPattern(char *buffer, const char *dir) {
    sprintf(buffer, labels.filePattern, dir, labels.wildcard);
}
} // namespace System
} // namespace AVS
