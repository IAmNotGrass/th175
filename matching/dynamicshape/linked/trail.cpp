#include "trail.hpp"
#include <cstring>
#include <cmath>
#include <new>

extern "C" long _InterlockedExchange(volatile long *, long);
extern "C" long _InterlockedIncrement(volatile long *);
extern "C" long _InterlockedDecrement(volatile long *);
#pragma intrinsic(_InterlockedIncrement, _InterlockedDecrement, _InterlockedExchange)
namespace AVS
{
namespace DynamicShape
{

Trail *DynamicShapeAPI::create(int length, float width, Unknown *texture)
{
    Trail *result = new Trail;
    result->setLength(length);
    result->setWidth(width);
    result->setTexture(texture);
    return result;
}
} // namespace DynamicShape
} // namespace AVS
namespace AVS
{
RefCounted::RefCounted() : baseReferences(0)
{
    _InterlockedExchange(&baseReferences, 0);
    baseEnabled = true;
    _InterlockedExchange(&baseReferences, 1);
}
RefCounted::~RefCounted()
{
}
unsigned __stdcall RefCounted::retain()
{
    return _InterlockedIncrement(&baseReferences);
}
unsigned __stdcall RefCounted::release()
{
    long value = _InterlockedDecrement(&baseReferences);
    if (value <= 0)
    {
        delete this;
        return 0;
    }
    return value;
}
} // namespace AVS
namespace AVS
{
namespace DynamicShape
{
Trail::Trail() : flag(false)
{
    state = static_cast<TrailState *>(::operator new(sizeof(TrailState)));
    if (state)
    {
        std::memset(state, 0, sizeof(TrailState));
        state->red = 1.0f;
        state->green = 1.0f;
        state->blue = 1.0f;
        state->alpha = 1.0f;
        state->blend = 1;
    }
    snapshot = static_cast<TrailState *>(::operator new(sizeof(TrailState)));
    std::memcpy(snapshot, state, sizeof(TrailState));
    {
        std::lock_guard<std::mutex> lock(mutex);
        state->length = 32;
        state->next = 0;
        state->count = 0;
    }
    {
        std::lock_guard<std::mutex> lock(mutex);
        state->width = 5.0f;
    }
}
Trail::~Trail()
{
    if (state)
    {
        if (state->texture)
            state->texture->release();
        ::operator delete(state, sizeof(TrailState));
    }
}
static int queryFor(Unknown *object, const Id &expected, const Id &id, void **out)
{
    if (!out)
        return 0x80070057u;
    if (std::memcmp(&id, &expected, sizeof(Id)))
        return 0x80004002u;
    *out = object;
    object->retain();
    return 0;
}
int __stdcall Trail::query(const Id &id, void **out)
{
    return queryFor(this, labels.resourceId, id, out);
}
unsigned __stdcall Trail::retain()
{
    _InterlockedIncrement(&refs.value);
    return refs.value;
}
unsigned __stdcall Trail::release()
{
    long remaining = _InterlockedDecrement(&refs.value);
    if (!remaining)
    {
        delete this;
        return 0;
    }
    return refs.value;
}
int Trail::reset()
{
    std::lock_guard<std::mutex> lock(mutex);
    state->next = 0;
    state->count = 0;
    return 0;
}
int Trail::setLength(int n)
{
    std::lock_guard<std::mutex> lock(mutex);
    state->length = n <= 128 ? n : 128;
    state->next = 0;
    state->count = 0;
    return 0;
}
int Trail::setWidth(float value)
{
    std::lock_guard<std::mutex> lock(mutex);
    state->width = value;
    return 0;
}
int Trail::push(float x, float y, float)
{
    std::lock_guard<std::mutex> lock(mutex);
    state->points[state->next].x = x;
    state->points[state->next].y = y;
    state->next = (state->next + 1) % state->length;
    ++state->count;
    int maximum = state->length;
    if (state->count > maximum)
        state->count = maximum;
    return 0;
}
int Trail::setTexture(Unknown *texture)
{
    std::lock_guard<std::mutex> lock(mutex);
    if (state->texture)
        state->texture->release();
    if (texture)
        texture->query(labels.textureId, (void **)&state->texture);
    return 0;
}
int Trail::synchronize()
{
    if (!state)
        return 0x80004005u;
    std::lock_guard<std::mutex> lock(mutex);
    state->originX = (float)remaining.screenWidth * -0.5f;
    state->originY = (float)remaining.screenHeight * 0.5f;
    std::memcpy(snapshot, state, sizeof(TrailState));
    return 0;
}
int Trail::unused5(float, float, float, float, float, float)
{
    return 0;
}
int Trail::color(float r, float g, float b)
{
    if (!snapshot)
        return 0x80004005u;
    snapshot->red = r;
    snapshot->green = g;
    snapshot->blue = b;
    return 0;
}
int Trail::blendMode(int mode, float alpha)
{
    if (!snapshot)
        return 0x80004005u;
    snapshot->blend = mode;
    snapshot->alpha = alpha;
    return 0;
}
int Trail::unused8(float, float, float)
{
    return 0;
}
int Trail::unused9(float, float, float)
{
    return 0;
}
int Trail::unused10(float, float, float)
{
    return 0;
}
int Trail::offset(float x, float y, float)
{
    if (!snapshot)
        return 0x80004005u;
    snapshot->originX += x;
    snapshot->originY -= y;
    return 0;
}
int Trail::failed13(int, int, int)
{
    return 0x80004005u;
}
int Trail::failed14(int, int)
{
    return 0x80004005u;
}
int Trail::failed15(int)
{
    return 0x80004005u;
}
bool Trail::supports(const Id &id)
{
    return std::memcmp(&id, &labels.trailId, sizeof(Id)) == 0;
}
int Trail::unused17(int)
{
    return 0;
}
int Trail::failed18()
{
    return 0x80004005u;
}
bool Trail::enabled()
{
    return true;
}
int Trail::unused20(int, int)
{
    return 0;
}
int Trail::failed26(int, int)
{
    return 0x80004005u;
}
void Trail::destroy()
{
    delete this;
}

struct Plotter : Unknown
{
    virtual void begin(int) = 0;
    virtual void end() = 0;
    virtual void r5() = 0;
    virtual void r6() = 0;
    virtual void r7() = 0;
    virtual void r8() = 0;
    virtual void r9() = 0;
    virtual void color(float, float, float, float) = 0;
    virtual void vertex(float, float) = 0;
    virtual void r12() = 0;
    virtual void texCoord(float, float) = 0;
    virtual void r14() = 0;
    virtual void r15() = 0;
    virtual void r16() = 0;
    virtual void r17() = 0;
    virtual void renderState(int, int, int) = 0;
};
struct Graphics : Unknown
{
    virtual void r3() = 0;
    virtual void r4() = 0;
    virtual void r5() = 0;
    virtual void r6() = 0;
    virtual void r7() = 0;
    virtual void r8() = 0;
    virtual void texture(int, Unknown *) = 0;
};
static int currentDst = -1, currentBlend = -1, currentAlpha = -1, currentSrc = -1;
int Trail::draw()
{
    if (!snapshot)
        return 0x80004005u;
    if (!services.plotterService)
        return 0;
    if (currentBlend != snapshot->blend)
    {
        currentBlend = snapshot->blend;
        int a, src, dst;
        switch (currentBlend)
        {
        case 1:
            a = 1;
            src = 5;
            dst = 6;
            break;
        case 2:
            a = 1;
            src = 5;
            dst = 2;
            break;
        case 3:
            a = 3;
            src = 5;
            dst = 2;
            break;
        case 4:
            a = 1;
            src = 1;
            dst = 3;
            break;
        case 5:
            a = 1;
            src = 9;
            dst = 2;
            break;
        default:
            a = 1;
            src = 2;
            dst = 1;
            break;
        }
        if (currentAlpha != a)
        {
            static_cast<Plotter *>(services.plotterService)->renderState(0xab, a, 0);
            currentAlpha = a;
        }
        if (currentSrc != src)
        {
            static_cast<Plotter *>(services.plotterService)->renderState(0x13, src, 0);
            currentSrc = src;
        }
        if (currentDst != dst)
        {
            static_cast<Plotter *>(services.plotterService)->renderState(0x14, dst, 0);
            currentDst = dst;
        }
    }
    static_cast<Graphics *>(services.graphicsService)->texture(0, snapshot->texture);
    static_cast<Plotter *>(services.plotterService)->begin(6);
    static_cast<Plotter *>(services.plotterService)
        ->color(snapshot->red, snapshot->green, snapshot->blue, snapshot->alpha);
    float half = snapshot->width * 0.5f;
    for (int i = 0; i < snapshot->count - 1; ++i)
    {
        int j = (snapshot->next - i - 1 + snapshot->length) % snapshot->length;
        int k = (j - 1 + snapshot->length) % snapshot->length;
        float dx = snapshot->points[k].x - snapshot->points[j].x,
              dy = snapshot->points[k].y - snapshot->points[j].y;
        float magnitude = (float)std::sqrt((double)(dx * dx + dy * dy));
        dx = dx / magnitude * half;
        dy = dy / magnitude * half;
        float u = (float)i / (float)(snapshot->count - 1);
        static_cast<Plotter *>(services.plotterService)->texCoord(u, 0);
        static_cast<Plotter *>(services.plotterService)
            ->vertex((snapshot->points[j].x + snapshot->originX + dy) * 2 / (float)remaining.screenWidth,
                     (snapshot->originY - snapshot->points[j].y + dx) * 2 / (float)remaining.screenHeight);
        static_cast<Plotter *>(services.plotterService)->texCoord(u, 1);
        static_cast<Plotter *>(services.plotterService)
            ->vertex((snapshot->points[j].x + snapshot->originX - dy) * 2 / (float)remaining.screenWidth,
                     (snapshot->originY - snapshot->points[j].y - dx) * 2 / (float)remaining.screenHeight);
    }
    static_cast<Plotter *>(services.plotterService)->end();
    return 0;
}
} // namespace DynamicShape
} // namespace AVS
