#define AVS_DECLARE_DELETE_ONLY
#define AVS_MESSAGES_HEADER "constants.hpp"
#include "avs_abi.hpp"
extern "C" void *__cdecl memset(void *, int, unsigned);
extern "C" char *__cdecl strcpy(char *, const char *);
#pragma intrinsic(memset, strcpy)
#include "devices.hpp"
#include "constructors.hpp"
