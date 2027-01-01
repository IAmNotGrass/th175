#include <ft2build.h>
#include FT_FREETYPE_H
#include <cstddef>
static_assert(sizeof(void*)==4 && sizeof(FT_Long)==4);
static_assert(offsetof(FT_FaceRec,glyph)==0x54);
static_assert(offsetof(FT_GlyphSlotRec,metrics)==0x18);
static_assert(offsetof(FT_GlyphSlotRec,metrics)+offsetof(FT_Glyph_Metrics,horiAdvance)==0x28);
static_assert(offsetof(FT_GlyphSlotRec,metrics)+offsetof(FT_Glyph_Metrics,vertAdvance)==0x34);
static_assert(offsetof(FT_GlyphSlotRec,bitmap)+offsetof(FT_Bitmap,rows)==0x4c);
static_assert(offsetof(FT_GlyphSlotRec,bitmap)+offsetof(FT_Bitmap,width)==0x50);
