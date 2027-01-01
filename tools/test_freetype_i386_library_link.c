#include <ft2build.h>
#include FT_FREETYPE_H
_Static_assert(FREETYPE_MAJOR == 2 && FREETYPE_MINOR == 10 && FREETYPE_PATCH == 4, "unexpected FreeType headers");
_Static_assert(sizeof(void*) == 4, "not i386");
int main(void) {
    FT_Library library;
    FT_Int major = 0, minor = 0, patch = 0;
    if (FT_Init_FreeType(&library)) return 1;
    FT_Library_Version(library, &major, &minor, &patch);
    FT_Done_FreeType(library);
    return major == 2 && minor == 10 && patch == 4 ? 0 : 1;
}
