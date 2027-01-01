#pragma once
#include "canvas_impl.hpp"

namespace AVS {
namespace Composition {
struct ResourceData {
    struct Record {
        unsigned size;
        unsigned char version, flags;
        unsigned char reserved6[2];
        unsigned nameSize;
    } record;
    int width, height, originalWidth, originalHeight;
    ResourceSource *source;
    struct Vertex {
        float x, y, u, v;
    } currentVertices[4], vertices[4];
    float color[4];
    float centerX, centerY;
    float offsets[3];
    unsigned mode;
    char name[0x2d4 - 0xc8];
    CachedResource *pendingImage;
    float terminalX, terminalY;
    volatile char active = 0;
    unsigned char previousActive, loading;
};
struct Resource : CanvasRenderTarget {
    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    ~Resource() override;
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
    int slot20(float, float) override;
    ResourceSource *slot21() override;
    virtual int slot22(char *, unsigned);
    virtual int slot23(const char *);
    long kind;
    volatile char deferredRelease;
    ResourceData *state;
    Resource();
    // The direct call at 0xf4d7 passes this, data, length and name.
    int loadBitmapData(const char *, int, const char *);
};
static_assert(sizeof(ResourceData::Vertex) == 16, "resource vertex stride");
static_assert(sizeof(ResourceData) == 0x2e4, "resource state size");
static_assert(sizeof(Resource) == 0x18, "resource object size");

} // namespace Composition
} // namespace AVS
