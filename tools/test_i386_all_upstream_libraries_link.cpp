#include <SDL3/SDL_version.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include <squirrel.h>
#include <gif_lib.h>
static_assert(sizeof(void*) == 4);
static_assert(SDL_VERSION == SDL_VERSIONNUM(3, 4, 16));
static_assert(FREETYPE_MAJOR == 2 && FREETYPE_MINOR == 10 && FREETYPE_PATCH == 4);
static_assert(SQUIRREL_VERSION_NUMBER == 310);
static_assert(GIFLIB_MAJOR == 6 && GIFLIB_MINOR == 1 && GIFLIB_RELEASE == 3);
namespace {
    decltype(&SDL_GetVersion) volatile sdl = &SDL_GetVersion;
    decltype(&FT_Init_FreeType) volatile ft_init = &FT_Init_FreeType;
    decltype(&FT_Done_FreeType) volatile ft_done = &FT_Done_FreeType;
    decltype(&sq_open) volatile sq_begin = &sq_open;
    decltype(&sq_close) volatile sq_end = &sq_close;
    decltype(&GifErrorString) volatile gif_error = &GifErrorString;
    decltype(&GifMakeMapObject) volatile gif_map = &GifMakeMapObject;
    decltype(&GifFreeMapObject) volatile gif_free = &GifFreeMapObject;
}
int main() {
    return sdl && ft_init && ft_done && sq_begin && sq_end && gif_error && gif_map && gif_free ? 0 : 1;
}
