#pragma once

struct SpritePlacement {
    char reserved00[4];
    unsigned char version;
    char reserved05[3];
    float left, top, width, height, centerX, centerY;
};
static_assert(sizeof(SpritePlacement) == 0x20, "sprite placement size");
struct SpriteState {
    SpritePlacement placement;
    int sourceWidth, sourceHeight;
    int width, height;
    IUnknown *first;
    IUnknown *second;
    struct Corner {
        float x, y, u, v;
    } corners[4];
    char reserved78[0xb8 - 0x78];
    float color[4];
    float offsetX, offsetY;
    float centerX, centerY;
    int transformFlags;
    int mode;
};
static_assert(sizeof(SpriteState) == 0xe0, "sprite state size");

struct Sprite : CachedResource {
    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    ~Sprite() override;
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
    virtual int slot20(float, float);

    virtual int initialize(void *, float, float, float, float, float, float);
    virtual int slot22(Sprite **);
    virtual int slot23(void *);
    virtual int slot24(float, float, float, float);
    unsigned kind;
    volatile char deferredRelease;
    volatile char active;
    SpriteMutex mutex;
    SpriteState *state;
    CachedResource *resource;
    float left, top, width, height, centerX, centerY;
    float margins[4];
    float terminalX, terminalY;
    Sprite();
};

struct CharacterSprite : Sprite {
    CharacterSprite();
    ~CharacterSprite() override;
    int __stdcall query(const Id &, void **) override;
    int slot11(float, float, float) override;
    unsigned char slot16(const Id &) override;

    float characterOffsetX, characterOffsetY;
};
static_assert(sizeof(CharacterSprite) == 0x84, "x86 character sprite storage");
