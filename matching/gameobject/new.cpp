#define AVS_DECLARE_DELETE_ONLY
#define AVS_MESSAGES_HEADER "constants.hpp"
#include "avs_abi.hpp"

void *__cdecl operator new(unsigned size) {
    return allocateStorage(size);
}
