#include <SDL3/SDL_version.h>
_Static_assert(SDL_MAJOR_VERSION == 3 && SDL_MINOR_VERSION == 4 && SDL_MICRO_VERSION == 16, "unexpected SDL headers");
_Static_assert(sizeof(void*) == 4, "not i386");
int main(void) { return SDL_GetVersion() == SDL_VERSION ? 0 : 1; }
