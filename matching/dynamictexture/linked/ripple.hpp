#pragma once
#include "interfaces.hpp"

namespace AVS
{
class RefCounted : public IUnknown
{
  public:
    RefCounted();
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    virtual ~RefCounted()
    {
    }
    long refs;
    bool active;
};
namespace Composition
{
struct __declspec(novtable) IResource : RefCounted
{
};
struct __declspec(novtable) IImage : IResource
{
    int version;
    bool hidden;
    virtual int reset() = 0;
    virtual int region(float, float, float, float, float, float) = 0;
    virtual int color(float, float, float) = 0;
    virtual int blend(int, float) = 0;
    virtual int pivot(float, float, float) = 0;
    virtual int rotate(float, float, float) = 0;
    virtual int scale(float, float, float) = 0;
    virtual int move(float, float, float) = 0;
    virtual int draw() = 0;
    virtual int getSize(float *, float *, float *) = 0;
    virtual int unsupported2(int, int) = 0;
    virtual int unsupported1(int) = 0;
    virtual bool supports(const Id &) = 0;
    virtual int ignore(int) = 0;
    virtual int noop() = 0;
    virtual bool ready() = 0;
    virtual int ignore2(int, int) = 0;
    virtual IUnknown *texture() = 0;
    virtual int getName(char *, unsigned) = 0;
    virtual int unsupported(int) = 0;
    virtual void dispose() = 0;
};
} // namespace Composition
namespace DynamicTexture
{
struct State;
class Ripple : public Composition::IImage
{
  public:
    Ripple();
    ~Ripple() override;
    int __stdcall query(const Id &, void **) override;
    int update();
    int reset() override;
    int region(float, float, float, float, float, float) override;
    int color(float, float, float) override;
    int blend(int, float) override;
    int pivot(float, float, float) override;
    int rotate(float, float, float) override;
    int scale(float, float, float) override;
    int move(float, float, float) override;
    int draw() override;
    int getSize(float *, float *, float *) override;
    int unsupported2(int, int) override
    {
        return 0x80004005;
    }
    int unsupported1(int) override
    {
        return 0x80004005;
    }
    bool supports(const Id &) override;
    int ignore(int) override
    {
        return 0;
    }
    int noop() override
    {
        return 0;
    }
    bool ready() override
    {
        return true;
    }
    int ignore2(int, int) override
    {
        return 0;
    }
    IUnknown *texture() override;
    int getName(char *, unsigned) override;
    int unsupported(int) override
    {
        return 0x80004005;
    }
    void dispose() override
    {
        delete this;
    }
    State *state;
};
static_assert(sizeof(Ripple) == 24, "x86 Ripple layout");
} // namespace DynamicTexture
} // namespace AVS
