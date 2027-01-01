#pragma once
#include "cache.hpp"
namespace AVS {
namespace Composition {

struct TextGlyph {
    unsigned char reserved000[0x0c];
    IUnknown *image;
    unsigned char reserved010[0x34];
    TextGlyph *next;
    unsigned char reserved048[0x10];
    TextGlyph *child;
    unsigned char reserved05c[0x18];
};
static_assert(sizeof(TextGlyph) == 0x74, "textbox glyph size");
struct TextOffsets {
    alignas(4) unsigned char storage[8];
    TextOffsets();
    ~TextOffsets() noexcept;
    TextOffsets(const TextOffsets &) = delete;
    TextOffsets &operator=(const TextOffsets &) = delete;
};

struct TextQueue {
    alignas(4) unsigned char storage[8];
    TextQueue();
    ~TextQueue() noexcept;
    TextQueue(const TextQueue &) = delete;
    TextQueue &operator=(const TextQueue &) = delete;
};

// The native constructor remains external. The queue and offset map
// have their actual x86 sizes, alignment and lifetimes in cache.cpp.
struct TextboxRenderState {
    unsigned char reserved000[8];
    int fontSize, fontWeight;
    unsigned char reserved010[0x1c];
    int secondaryFontSize;
    unsigned char reserved030[0x18];
    TextQueue queue;
    char fontFace[0x200], secondaryFontFace[0x200];
    int codePage, wordWrap, quality;
    float offsetX, offsetY;
    float wrapWidth, wrapHeight;
    float currentWidth, currentHeight;
    float red, green, blue;
    int textureMargin;
    int mode;
    float alpha;
    int horizontalAlignment, verticalAlignment;
    bool drawArea;
    unsigned char reserved495[3];
    float measuredWidth, measuredHeight;
    int characterSpacing, lineSpacing;
    int rubySpacing;
    TextOffsets offsets;
    IUnknown *shader; // +0x4b4, borrowed from the canvas command.
};
static_assert(sizeof(TextboxRenderState) == 0x4b8, "textbox render state size");

struct Textbox : CachedResource {
    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall release() override;
    ~Textbox() override;
    int finalize() override;
    int slot5(float, float, float, float, float, float) override;
    int slot6(float, float, float) override;
    int slot7(int, float) override;
    int slot8(float, float, float) override;
    int slot9(float, float, float) override;
    int slot10(float, float, float) override;
    int slot11(float, float, float) override;
    int slot12() override;
    int readDimensions(float *, float *, float *) override;
    int slot14(void *, unsigned) override;
    int slot15(const void *) override;
    unsigned char slot16(const Id &) override;
    int slot17(int) override;
    int slot18() override;
    unsigned char ready() override;
    // Slot 20 ignores both arguments. The float pair follows Sprite and
    // Resource. This implementation establishes only the x86 stack width.
    virtual int slot20(float, float);
    virtual int setText(const char *);
    virtual int appendText(const char *);
    virtual int clearText();
    virtual int setFontFace(const char *);
    virtual const char *getFontFace();
    virtual int setCodePage(int);
    virtual int getCodePage();
    virtual int setFontSize(int);
    virtual int getFontSize();
    virtual int setFontWeight(int);
    virtual int getFontWeight();
    virtual int setWordWrap(int);
    virtual int getWordWrap();
    virtual int setWrapWidth(int);
    virtual int getWrapWidth();
    virtual int setQuality(int);
    virtual int getQuality();
    virtual int setHorizontalAlignment(int);
    virtual int getHorizontalAlignment();
    virtual int setVerticalAlignment(int);
    virtual int getVerticalAlignment();
    virtual int setDrawArea(bool);
    virtual bool getDrawArea();
    virtual int setLineSpacing(int);
    virtual int getLineSpacing();
    virtual int setCharacterSpacing(int);
    virtual int getCharacterSpacing();
    virtual int setWrapHeight(int);
    virtual int getWrapHeight();
    virtual int setSecondaryFontFace(const char *);
    virtual const char *getSecondaryFontFace();
    virtual int setSecondaryFontSize(int);
    virtual int getSecondaryFontSize();
    virtual int setSpacing(int, int);
    virtual int getSpacing(int *, int *);
    virtual int setCharacterOffset(const char *, float, float);
    virtual int setTextureMargin(int);
    virtual int setPixelShader(IUnknown *);
    // Slot 59 returns E_FAIL and pops eight stack bytes. The two x86
    // words model only that width. Their source types remain unknown.
    virtual int slot59(unsigned, unsigned);

    unsigned kind; // +0x0c is initialized by a dword store.
    volatile char deferredRelease;
    TextboxRenderState *state;
    SpriteMutex lock; // +0x18, used by the text queue.
    Textbox();
    TextGlyph *parseText(const char *, void *);
    int layoutText(TextGlyph *) noexcept;
    int freeText(TextGlyph *);
};
static_assert(sizeof(Textbox) == 0x48 && alignof(Textbox) == 4, "x86 textbox layout");
} // namespace Composition
} // namespace AVS
