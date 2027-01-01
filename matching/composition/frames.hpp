#pragma once
#include "cache.hpp"

namespace AVS {
namespace Composition {
// method19560 passes the same frame to the offset and collision array views.
struct CollisionEntry {
    int shape;
    float left, top, width, height, angle;
};
// Script view of the 0x190-byte element returned by TimeLine::copyFrame.
// TimeLine::copyFrame tests this same useLocal byte to distinguish
// an initialized local offset from a copy of the first state.
struct alignas(8) IndexedScriptTarget {
    unsigned char useLocal, pad[3];
    float x, y;
    unsigned reserved;
    CollisionEntry entries[16];
};
static_assert(sizeof(CollisionEntry) == 24, "collision entry stride");
static_assert(sizeof(IndexedScriptTarget) == 16 + 16 * 24, "collision frame view");
struct KeyframeValue {
    IUnknown *object;
    int duration, timestamp;
};
static_assert(sizeof(KeyframeValue) == 12, "keyframe value layout");

// TimeLine implements this interface. Script callbacks and FramePointer
// borrow pointers into its vectors, including the collision state.
struct KeyframeCollection : IUnknown {
    virtual int clear() = 0;
    virtual int slot04(void *) = 0;
    virtual int slot05(const char *) = 0;
    virtual int getTime() = 0;
    virtual int setTime(int) = 0;
    virtual int frameCount() = 0;
    virtual int findFrame(int) = 0;
    virtual int getFrame(int, KeyframeValue **) = 0;
    virtual int copyFrame(int, IndexedScriptTarget **) = 0;
    virtual int setLoop(bool) = 0;
    virtual bool getLoop() = 0;
    virtual int slot14(int, int) = 0;
    virtual int slot15(int) = 0;
    virtual int insertFrame(IUnknown *, int, bool) = 0;
};

struct FrameSetState {
    struct Record {
        unsigned headerSize;
        unsigned char version, flags, reserved[2];
        unsigned nameSize;
    } record;
    char name[0x209];
    KeyframeCollection *frames;
};
static_assert(sizeof(FrameSetState::Record) == 12, "frame set serialized header");
static_assert(sizeof(FrameSetState) == 0x21c, "frame set state size");

struct FrameSet : CachedResource {
    FrameSet();
    ~FrameSet() override;
    unsigned __stdcall release() override;
    int slot14(void *, unsigned) override;
    int slot15(const void *) override;
    int slot17(int) override;
    int slot18() override;
    int __stdcall query(const Id &, void **) override;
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
    unsigned char slot16(const Id &) override;
    unsigned char ready() override;
    virtual int slot20(float, float);
    virtual int copyName(char *, unsigned);
    virtual void *create(const char *);
    // The final two stubs ignore their arguments. Only the x86 return
    // values and total stack argument widths are known.
    virtual int slot23();
    virtual int slot24(unsigned, unsigned, unsigned);
    int loadGifData(const char *, int, const char *);

    unsigned kind;
    volatile char deferredRelease;
    unsigned char loaded;
    FrameSetState *state;
    unsigned char active;

    // A valid entry in this collection holds a drawable. getFrame returns
    // borrowed storage and the original forwarding path takes no reference.
    __forceinline CanvasCommandSource *firstSource() {
        KeyframeValue *frame = nullptr;
        state->frames->getFrame(0, &frame);
        return frame ? static_cast<CanvasCommandSource *>(frame->object) : nullptr;
    }
};
static_assert(sizeof(FrameSet) == 0x1c, "frame set object size");
} // namespace Composition
} // namespace AVS

namespace AVS {
namespace Composition {
namespace Gif {
using Byte = unsigned char;
struct File;
struct Input {
    unsigned length;
    const Byte *bytes, *cursor;
};
struct Animation {
    const Byte *bytes, *current;
    unsigned short width, height;
    Byte fields0c[0x318 - 12];
    int loop;
    Byte reserved31c, transparent;
    unsigned short delay;
    Byte colorIndex;
    Byte reserved321;
    unsigned short left, top, frameWidth, frameHeight;
    Byte fields32a[0x4658 - 0x32a];
    unsigned long long size;
    File *file;
    int error, transparency;
    Byte *extension;
    Input input;
    unsigned reserved467c;
};
static_assert(sizeof(Animation) == 0x4680, "animation size");

} // namespace Gif
} // namespace Composition
} // namespace AVS
