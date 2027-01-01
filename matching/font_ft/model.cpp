extern "C" int __cdecl copyString(char *, unsigned, const char *);
extern "C" long __cdecl _InterlockedIncrement(volatile long *);
extern "C" long __cdecl _InterlockedDecrement(volatile long *);
#pragma intrinsic(_InterlockedIncrement, _InterlockedDecrement)

// Inferred x86 font interface. Only the observed state prefix is modeled.
namespace AVS {
namespace Font {
struct Id {
    unsigned words[4];
};
static_assert(sizeof(Id) == 16, "interface identifier");
constexpr int invalidArgument = 0x80070057;
constexpr int noInterface = 0x80004002;
constexpr Id fontId = {{0x94e2ca4e, 0x4ed26a50, 0xd2d99aa4, 0xc1b88c2f}};

// Inferred small-string layout. The storage switches at 16 bytes.
struct FontName {
    union {
        char text[16];
        const char *data;
    } storage;
    unsigned length, capacity;

    const char *data() const {
        const char *text = storage.text;
        if (capacity >= sizeof(storage.text))
            text = storage.data;
        return text;
    }
};

// Partial public FreeType x86 records; only the observed fields are modeled.
struct GlyphMetricsView {
    long width, height;
    long horiBearingX, horiBearingY, horiAdvance;
    long vertBearingX, vertBearingY, vertAdvance;
};
struct GlyphBitmapView {
    // This caller compares the bitmap dimensions as signed 32-bit values.
    int rows, width;
};
struct GlyphSlotView {
    unsigned char reserved00[0x18];
    GlyphMetricsView metrics;
    unsigned char reserved38[0x14];
    GlyphBitmapView bitmap;
};
struct FaceView {
    unsigned char reserved00[0x54];
    GlyphSlotView *glyph;
};
struct FontHandle {
    FaceView *face;
};
static_assert(__builtin_offsetof(FontHandle, face) == 0x00, "font handle face");
static_assert(__builtin_offsetof(FaceView, glyph) == 0x54, "FreeType glyph slot");
static_assert(__builtin_offsetof(GlyphSlotView, metrics) == 0x18, "FreeType metrics");
static_assert(__builtin_offsetof(GlyphMetricsView, horiAdvance) == 0x10, "horizontal advance");
static_assert(__builtin_offsetof(GlyphMetricsView, vertAdvance) == 0x1c, "vertical advance");
static_assert(__builtin_offsetof(GlyphSlotView, bitmap) == 0x4c, "FreeType bitmap");
static_assert(__builtin_offsetof(GlyphBitmapView, rows) == 0x00, "bitmap rows");
static_assert(__builtin_offsetof(GlyphBitmapView, width) == 0x04, "bitmap width");

struct State {
    FontHandle *handle;
    FontName name;
    unsigned char reserved[4];
    int field20;
    int field24, field28;
    unsigned char field2c, field2d, field2e;
    float field30;
    unsigned char curveTable[256];
};
static_assert(__builtin_offsetof(State, handle) == 0x00, "font handle");
static_assert(__builtin_offsetof(State, name) == 0x04, "font name");
static_assert(__builtin_offsetof(State, field20) == 0x20, "font metric threshold");
static_assert(__builtin_offsetof(State, field24) == 0x24, "first integer property");
static_assert(__builtin_offsetof(State, field2c) == 0x2c, "first byte property");
static_assert(__builtin_offsetof(State, field30) == 0x30, "float property");
static_assert(__builtin_offsetof(State, curveTable) == 0x34, "curve table offset");
static_assert(sizeof(State) == 0x134, "known state prefix through curve table");

// Slot and property numbers stand in for names not established by the interface.
class FontAPI_FT {
    FontAPI_FT();
    volatile long refs;
    State *state;
    unsigned char reserved[8];

  public:
    virtual int __stdcall query(const Id &, void **);
    virtual unsigned long __stdcall retain();
    virtual unsigned __stdcall release();
    virtual void slot3();
    virtual void slot4();
    virtual void slot5();
    virtual int copyName(char *, unsigned);
    virtual int set24(int);
    virtual int get24();
    virtual int set28(int);
    virtual int get28();
    virtual int set2c(unsigned char);
    virtual unsigned char get2c();
    virtual int set2d(unsigned char);
    virtual unsigned char get2d();
    virtual int set2e(unsigned char);
    virtual unsigned char get2e();
    virtual int slot17(float);
    virtual float get30();
    virtual void slot19();
    virtual int slot20(int *, int *);
    virtual void slot21();
    virtual ~FontAPI_FT();
};
static_assert(sizeof(FontAPI_FT) == 20, "font instance");

// Emit the vtable and scalar deleting destructor. The constructor is not a matched entry.
FontAPI_FT::FontAPI_FT() = default;

int __stdcall FontAPI_FT::query(const Id &id, void **out) {
    if (!out)
        return invalidArgument;
    if (__builtin_memcmp(&id, &fontId, sizeof(Id)) != 0)
        return noInterface;
    *out = this;
    retain();
    return 0;
}

unsigned __stdcall FontAPI_FT::release() {
    // The nonzero path reloads the shared count after the atomic operation.
    if (_InterlockedDecrement(&refs) != 0)
        return refs;
    delete this;
    return 0;
}

int FontAPI_FT::copyName(char *destination, unsigned capacity) {
    copyString(destination, capacity, state->name.data());
    return 0;
}

unsigned long __stdcall FontAPI_FT::retain() {
    _InterlockedIncrement(&refs);
    return refs;
}

int FontAPI_FT::set24(int value) {
    state->field24 = value;
    return 0;
}
int FontAPI_FT::set28(int value) {
    state->field28 = value;
    return 0;
}
int FontAPI_FT::set2c(unsigned char value) {
    state->field2c = value;
    return 0;
}
int FontAPI_FT::set2d(unsigned char value) {
    state->field2d = value;
    return 0;
}
int FontAPI_FT::set2e(unsigned char value) {
    state->field2e = value;
    return 0;
}
int FontAPI_FT::get24() {
    return state->field24;
}
int FontAPI_FT::get28() {
    return state->field28;
}
unsigned char FontAPI_FT::get2c() {
    return state->field2c;
}
unsigned char FontAPI_FT::get2d() {
    return state->field2d;
}
unsigned char FontAPI_FT::get2e() {
    return state->field2e;
}
float FontAPI_FT::get30() {
    return state->field30;
}
} // namespace Font
} // namespace AVS
