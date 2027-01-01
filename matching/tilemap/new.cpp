#define AVS_MESSAGES_HEADER "constants.hpp"
#define AVS_DECLARE_DELETE_ONLY
#include "avs_abi.hpp"
void *operator new(unsigned size) {
    return allocateStorage(size);
}
