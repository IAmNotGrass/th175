#include <gif_lib.h>

_Static_assert(sizeof(void *) == 4, "i386 pointers");
_Static_assert(GIFLIB_MAJOR == 6 && GIFLIB_MINOR == 1 && GIFLIB_RELEASE == 3,
               "GIFLIB 6.1.3 headers");

static const char *(*volatile error_api)(int) = GifErrorString;
static ColorMapObject *(*volatile map_api)(int, const GifColorType *) = GifMakeMapObject;
static void (*volatile free_api)(ColorMapObject *) = GifFreeMapObject;

int main(void) {
    return error_api && map_api && free_api ? 0 : 1;
}
