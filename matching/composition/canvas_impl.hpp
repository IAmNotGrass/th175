#pragma once

namespace AVS {
namespace Composition {

// Queried independently of the source interface.
struct CanvasSourceMetadata : IUnknown {
    virtual void metadataSlot0c() = 0;
    virtual void metadataSlot10() = 0;
    virtual void metadataSlot14() = 0;
    virtual void metadataSlot18() = 0;
    virtual void metadataSlot1c() = 0;
    virtual void metadataSlot20() = 0;
    virtual void metadataSlot24() = 0;
    virtual void metadataSlot28() = 0;
    virtual void metadataSlot2c() = 0;
    virtual void metadataSlot30() = 0;
    virtual void metadataSlot34() = 0;
    virtual void metadataSlot38() = 0;
    virtual void metadataSlot3c() = 0;
    virtual void metadataSlot40() = 0;
    virtual void metadataSlot44() = 0;
    virtual void metadataSlot48() = 0;
    virtual void metadataSlot4c() = 0;
    virtual void metadataSlot50() = 0;
    virtual void metadataSlot54() = 0;
    virtual void metadataSlot58() = 0;
    virtual void metadataSlot5c() = 0;
    virtual unsigned sourceState() = 0;
};

struct ResourceSource : IUnknown {
    virtual void slot3() = 0;
    virtual int initialize(int, int, int, int, int, int, const char *) = 0;
    virtual void slot5() = 0;
    virtual int create(int **, int, int, int, int *) = 0;
    virtual void finish() = 0;
    virtual void slot8() = 0;
    virtual int width() = 0;
    virtual int height() = 0;
};

using DotFactory = ResourceSource;
struct DotService : IUnknown {
    virtual void reserved3() = 0;
    virtual void reserved4() = 0;
    virtual void reserved5() = 0;
    virtual DotFactory *getFactory() = 0;
};

// The resource query returns this interface. Slots 20 and 21 follow the
// common image protocol in both the concrete object and the canvas caller.
struct __declspec(novtable) CanvasRenderTarget : CachedResource {
    virtual int slot20(float, float) = 0;
    virtual ResourceSource *slot21() = 0;
};
static_assert(sizeof(CanvasRenderTarget) == sizeof(CachedResource), "render target prefix");

extern const Id canvasSourceShaderId, canvasSourceMetadataId;

struct CanvasCommand {
    IUnknown *source;
    int state;
    unsigned char flags[8];
    float center[3];
    float localScale[3];
    float rotatedScale[3];
    float rotate[3];
    float x, y, z;
    float xScale, yScale, zScale;
    float width, height, depth;
    float red, green, blue;
    int mode;
    float alpha;
    union {
        volatile float lineAttributes[8];
        int integerCoordinates[4];
    };
    IUnknown *fontShader;
    IUnknown *secondaryShader;
    IUnknown *extraResources[4];
    int extraResourceCount;
    unsigned char hasSourceState;
    unsigned sourceState;
};

static_assert(sizeof(CanvasCommand) == 0xbc, "Canvas command stride");

struct CanvasAllocation : CompositionReferenceBase {
    explicit CanvasAllocation(int);
    ~CanvasAllocation() override;
    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    virtual int plot(CanvasCommandSource *);
    virtual int blit(float, float, float, float, CanvasCommandSource *, float, float, int, float);
    virtual int setClipping(float, float, float, float, float, float);
    virtual int setColor(float, float, float);
    virtual int setBlend(int, float);
    virtual int center(float, float, float);
    virtual int rotate(float, float, float);
    virtual int scale(float, float, float);
    virtual int translate(float, float, float);
    virtual int setPixelShader(void *);
    virtual int setSecondaryShader(void *);
    virtual int addResource(IUnknown *);
    virtual int publish(unsigned);
    virtual int line(float, float, float, float, float, float, float, float);
    virtual int filter(int, int, int);
    virtual int postMessage(int, int, int);
    virtual int setRenderTarget(int, IUnknown *);
    virtual int clear();
    virtual int setOrigin(int, int);
    virtual int getOrigin(int *, int *);
    virtual int setClippingArea(int, int, int, int);
    virtual int setDefaultClipping(int, float, float, float, float, float, float);
    virtual int setDefaultColor(int, float, float, float);
    virtual int setDefaultBlend(int, int, float);
    virtual int setDefaultPixelShader(int, IUnknown *);
    virtual int setDefaultSecondaryShader(int, IUnknown *);
    virtual int setClearMethod(int);
    CanvasCommand **threadCommand();

    unsigned canvasState;
    volatile char deferredRelease;
    unsigned reserved14;
    unsigned reserved18;
    CanvasCommand *commands;
    CanvasCommand *threadCommands[4];
    unsigned commandThreads[4];
    int lastPublishedIndex;
    int writeIndex;
    int readIndex;
    unsigned reserved4c;
    int publishBegin;
    int publishEnd;
    int commandCapacity;
    unsigned reserved5c;
    unsigned reserved60;
    IUnknown *renderTargets[4];
    CanvasCommand defaultCommands[4];
    int magnificationFilter;
    int mipFilter;
    int minificationFilter;
    int origin[2];
    int clipping[4];
    unsigned char hasClipping;
    unsigned char reserved389[0x438c - 0x389];
    unsigned messageHead, messageTail, messageCount;
};

static_assert(sizeof(CanvasAllocation) == 0x4398, "Canvas allocation size");
#if defined(__clang__)
static_assert(__builtin_offsetof(CanvasCommand, lineAttributes) == 0x78, "Canvas command arguments");
static_assert(__builtin_offsetof(CanvasCommand, extraResources) == 0xa0, "Canvas command resources");
static_assert(__builtin_offsetof(CanvasCommand, extraResourceCount) == 0xb0, "Canvas command resource count");
#endif

} // namespace Composition
} // namespace AVS
