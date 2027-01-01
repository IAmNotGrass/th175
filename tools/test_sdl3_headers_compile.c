#include <SDL3/SDL_version.h>
_Static_assert(SDL_MAJOR_VERSION == 3 && SDL_MINOR_VERSION == 4 && SDL_MICRO_VERSION == 16, "unexpected SDL version");
#ifdef EXPECT_X86
_Static_assert(sizeof(void*) == 4, "not x86");
#endif
int ordinary_sdl_version(void) { return SDL_VERSION; }
