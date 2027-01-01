#pragma once
#include "interfaces.hpp"
#include <mutex>

namespace AVS
{
namespace DynamicShape
{
struct TrailPoint
{
    float x, y, z, unused1, unused2;
};
struct TrailState
{
    float unused[3];
    float width;
    Unknown *texture;
    unsigned char opaque[0xa00];
    TrailPoint points[128];
    float red, green, blue, alpha;
    int blend;
    float originX, originY;
    int length, next, count;
};
static_assert(sizeof(TrailState) == 0x143c, "trail state layout");
} // namespace DynamicShape
} // namespace AVS
namespace AVS
{
class RefCounted : public ::IUnknown
{
  public:
    RefCounted();
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    virtual ~RefCounted();
    long baseReferences;
    bool baseEnabled;
};
namespace Composition
{
struct __declspec(novtable) IResource : RefCounted
{
    virtual int synchronize() = 0;
    virtual int unused5(float, float, float, float, float, float) = 0;
    virtual int color(float, float, float) = 0;
    virtual int blendMode(int, float) = 0;
    virtual int unused8(float, float, float) = 0;
    virtual int unused9(float, float, float) = 0;
    virtual int unused10(float, float, float) = 0;
    virtual int offset(float, float, float) = 0;
    virtual int draw() = 0;
    virtual int failed13(int, int, int) = 0;
    virtual int failed14(int, int) = 0;
    virtual int failed15(int) = 0;
    virtual bool supports(const Id &) = 0;
    virtual int unused17(int) = 0;
    virtual int failed18() = 0;
    virtual bool enabled() = 0;
    virtual int unused20(int, int) = 0;
};
} // namespace Composition
namespace DynamicShape
{
struct __declspec(novtable) ITrail : Composition::IResource
{
    virtual int reset() = 0;
    virtual int setLength(int) = 0;
    virtual int setWidth(float) = 0;
    virtual int push(float, float, float) = 0;
    virtual int setTexture(Unknown *) = 0;
    virtual int failed26(int, int) = 0;
    virtual void destroy() = 0;
};
struct TrailReferences
{
    long value;
    TrailReferences() : value(1)
    {
    }
};
class Trail : public ITrail
{
  public:
    Trail();
    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    ~Trail() override;
    virtual int synchronize();                                     // slot 4
    virtual int unused5(float, float, float, float, float, float); // slot 5
    virtual int color(float, float, float);                        // slot 6
    virtual int blendMode(int, float);                             // slot 7
    virtual int unused8(float, float, float);                      // slot 8
    virtual int unused9(float, float, float);                      // slot 9
    virtual int unused10(float, float, float);                     // slot 10
    virtual int offset(float, float, float);                       // slot 11
    virtual int draw();                                            // slot 12
    virtual int failed13(int, int, int);                           // slot 13
    virtual int failed14(int, int);                                // slot 14
    virtual int failed15(int);                                     // slot 15
    virtual bool supports(const Id &);                             // slot 16
    virtual int unused17(int);                                     // slot 17
    virtual int failed18();                                        // slot 18
    virtual bool enabled();                                        // slot 19
    virtual int unused20(int, int);                                // slot 20
    virtual int reset();                                           // slot 21
    virtual int setLength(int);                                    // slot 22
    virtual int setWidth(float);                                   // slot 23
    virtual int push(float, float, float);                         // slot 24
    virtual int setTexture(Unknown *);                             // slot 25
    virtual int failed26(int, int);                                // slot 26
    virtual void destroy();                                        // slot 27
    TrailReferences refs;
    bool flag;
    TrailState *state;
    TrailState *snapshot;
    std::mutex mutex;
};
static_assert(sizeof(Trail) == 0x4c, "trail layout");
} // namespace DynamicShape
} // namespace AVS
