#include "ripple.hpp"

extern "C"
{
    void *__cdecl memcpy(void *, const void *, unsigned);
    void *__cdecl memset(void *, int, unsigned);
    int __cdecl memcmp(const void *, const void *, unsigned);
    unsigned __cdecl strlen(const char *);
    char *__cdecl strcpy(char *, const char *);
    double __cdecl cos(double);
    double __cdecl sin(double);
    int __cdecl rand();
}
#pragma intrinsic(memset, memcmp, strlen, strcpy, cos, sin)

namespace AVS
{
namespace DynamicTexture
{
struct GpuTexture : Unknown
{
    virtual void slot3() = 0;
    virtual int create(int, int, int, int, int, int, const char *) = 0;
    virtual void slot5() = 0;
    virtual int lock(unsigned char **, int, int, int, int *) = 0;
    virtual int unlock() = 0;
};
struct TextureFactory : Unknown
{
    virtual void slot3() = 0;
    virtual void slot4() = 0;
    virtual void slot5() = 0;
    virtual GpuTexture *make() = 0;
};
struct Graphics : Unknown
{
    virtual void slot3() = 0;
    virtual void slot4() = 0;
    virtual void slot5() = 0;
    virtual void slot6() = 0;
    virtual void slot7() = 0;
    virtual void slot8() = 0;
    virtual void bind(int, GpuTexture *) = 0;
};
struct Color
{
    float r, g, b, a;
};
struct Plotter : Unknown
{
    virtual void begin(int) = 0;
    virtual void end() = 0;
    virtual void slot5() = 0;
    virtual void slot6() = 0;
    virtual void slot7() = 0;
    virtual void slot8() = 0;
    virtual void slot9() = 0;
    virtual void color(float, float, float, float) = 0;
    virtual void vertex(float, float) = 0;
    virtual void slot12() = 0;
    virtual void uv(float, float) = 0;
    virtual void slot14() = 0;
    virtual void slot15() = 0;
    virtual void slot16() = 0;
    virtual void slot17() = 0;
    virtual void set(int, int, int) = 0;
};
struct Vertex
{
    float x, y, u, v;
};
struct State
{
    int reserved[3], width, height, displayWidth, displayHeight;
    GpuTexture *texture;
    Vertex verts[4], original[4];
    Color color;
    float x, y, px, py, pz;
    int blend;
    char name[524];
    float waves[2][256 * 256];
    int phase, delay = 0, frame;
    float *source, *destination;
};
static_assert(sizeof(State) == 0x802e8, "ripple storage");
static const int fail = 0x80004005;
Ripple *Api::create(int, int)
{
    return new Ripple;
}
Ripple::Ripple()
{
    version = 1;
    hidden = false;
    state = new State;
    if (state)
    {
        memset(state, 0, sizeof(State));
        state->color.r = 1;
        state->color.g = 1;
        state->color.b = 1;
        state->color.a = 1;
        state->blend = 1;
    }
    TextureFactory *factory = nullptr;
    if (services.graphics->query(labels.rippleId, (void **)&factory) < 0)
        return;
    auto texture = factory->make();
    factory->release();
    texture->create(256, 256, 62, 40, 0, 1, labels.typeName);
    state->texture = texture;
    for (int i = 0; i < 65536; ++i)
    {
        state->waves[0][i] = 0;
        state->waves[1][i] = 0;
    }
    state->width = 256;
    state->height = 256;
    region(0, 0, 0, 256, 256, 0);
    state->phase = 0;
    state->frame = 0;
    state->source = state->waves[0];
    state->destination = state->waves[1];
}
Ripple::~Ripple()
{
    delete state;
}
unsigned __int64 allocationCount;
// Only index zero is observed. The two used coordinates are 20 bytes apart.
struct DropPositions
{
    int x[5], y[5];
};
DropPositions drops;
int Ripple::update()
{
    if (!state || !state->texture)
        return fail;
    ++state->frame;
    float *written = state->destination;
    if (!(state->frame & 1))
    {
        state->phase = (state->phase + 1) % 2;
        state->source = state->phase == 0 ? state->waves[1] : state->waves[0];
        state->destination = state->phase == 1 ? state->waves[1] : state->waves[0];
        float *src = state->source;
        written = state->destination;
        --state->delay;
        if (state->delay < 0)
        {
            int x = rand() % 253 + 1, y = rand() % 253 + 1;
            int offset = x + y * 256;
            drops.x[0] = x;
            drops.y[0] = y;
            src[offset] = 120;
            written[offset] = 120;
            state->delay = 2;
        }
        else
        {
            src[drops.x[0] + drops.y[0] * 256] = 120;
            written[drops.x[0] + drops.y[0] * 256] = 120;
        }
        for (int y = 1; y < 255; ++y)
            for (int x = 1; x < 255; ++x)
            {
                int i = y * 256 + x;
                double sum = double(src[i + 257]) + src[i + 1] + src[i - 255] + src[i + 255] + src[i - 1] +
                             src[i - 257] + src[i + 256] + src[i - 256];
                double v = (sum * 0.25 - written[i]) * 0.97;
                v = 120.0 < v ? 120.0 : v;
                written[i] = float(-120.0 > v ? -120.0 : v);
            }
    }
    unsigned char *pixels = nullptr;
    int pitch;
    if (state->texture->lock(&pixels, 0, 0, 0, &pitch) >= 0)
    {
#pragma loop(no_vector)
        for (int i = 0; i < 65536; ++i)
            pixels[i] = (unsigned char)(int)(written[i] + 128);
        state->texture->unlock();
    }
    return 0;
}
int __stdcall Ripple::query(const Id &id, void **out)
{
    if (!out)
        return 0x80070057;
    if (!memcmp(&id, &labels.textureId, 16))
    {
        *out = state->texture;
        state->texture->retain();
        return 0;
    }
    if (!memcmp(&id, &labels.resourceId, 16))
    {
        *out = this;
        retain();
        return 0;
    }
    return 0x80004002;
}
int Ripple::reset()
{
    if (!state)
        return fail;
    memcpy(state->verts, state->original, sizeof(state->verts));
    state->px = 0;
    state->py = 0;
    state->pz = 0;
    state->x = -0.5f * screenWidth;
    state->y = 0.5f * app.screenHeight;
    return 0;
}
int Ripple::region(float x, float y, float, float w, float h, float)
{
    if (!state)
        return fail;
    if (w < 0)
        w = float(state->displayWidth);
    if (h < 0)
        h = float(state->displayHeight);
    float u0 = x / state->width, v0 = y / state->height, u1 = (x + w) / state->width,
          v1 = (y + h) / state->height;
    state->original[0].x = 0;
    state->original[0].y = 0;
    state->original[0].u = u0;
    state->original[0].v = v0;
    state->original[1].x = w;
    state->original[1].y = 0;
    state->original[1].u = u1;
    state->original[1].v = v0;
    state->original[2].x = w;
    state->original[2].y = -h;
    state->original[2].u = u1;
    state->original[2].v = v1;
    state->original[3].x = 0;
    state->original[3].y = -h;
    state->original[3].u = u0;
    state->original[3].v = v1;
    reset();
    return 0;
}
int Ripple::color(float r, float g, float b)
{
    if (!state)
        return fail;
    state->color.r = r;
    state->color.g = g;
    state->color.b = b;
    return 0;
}
int Ripple::blend(int mode, float alpha)
{
    if (!state)
        return fail;
    state->blend = mode;
    state->color.a = alpha;
    return 0;
}
int Ripple::pivot(float x, float y, float)
{
    if (!state)
        return fail;
    float oldx = state->px, oldy = state->py;
    state->px = x;
    state->py = -y;
    state->pz = 0;
    for (int i = 0; i < 4; ++i)
    {
        state->verts[i].x -= state->px - oldx;
        state->verts[i].y -= state->py - oldy;
    }
    return 0;
}
int Ripple::rotate(float, float, float angle)
{
    if (!state)
        return fail;
    for (int i = 0; i < 4; ++i)
    {
        double c = cos(angle), s = sin(angle);
        float x = state->verts[i].x, y = state->verts[i].y;
        state->verts[i].x = float(x * c - y * s);
        state->verts[i].y = float(x * s + y * c);
    }
    return 0;
}
int Ripple::scale(float x, float y, float)
{
    if (!state)
        return fail;
    for (int i = 0; i < 4; ++i)
    {
        state->verts[i].x *= x;
        state->verts[i].y *= y;
    }
    return 0;
}
int Ripple::move(float x, float y, float)
{
    if (!state)
        return fail;
    state->x += x;
    state->y -= y;
    return 0;
}
struct BlendState
{
    int dst, mode, operation, src;
};
BlendState cached = {-1, -1, -1, -1};
int Ripple::draw()
{
    if (!state || !state->texture)
        return fail;
    if (!services.plotter)
        return 0;
    if (cached.mode != state->blend)
    {
        cached.mode = state->blend;
        int operation, src, dst;
        switch (cached.mode)
        {
        case 1:
            operation = 1;
            src = 5;
            dst = 6;
            break;
        case 2:
            operation = 1;
            src = 5;
            dst = 2;
            break;
        case 3:
            operation = 3;
            src = 5;
            dst = 2;
            break;
        case 4:
            operation = 1;
            src = 1;
            dst = 3;
            break;
        case 5:
            operation = 1;
            src = 9;
            dst = 2;
            break;
        default:
            operation = 1;
            src = 2;
            dst = 1;
            break;
        }
        if (cached.operation != operation)
        {
            services.plotter->set(171, operation, 0);
            cached.operation = operation;
        }
        if (cached.src != src)
        {
            services.plotter->set(19, src, 0);
            cached.src = src;
        }
        if (cached.dst != dst)
        {
            services.plotter->set(20, dst, 0);
            cached.dst = dst;
        }
    }
    float x = state->x + state->px, y = state->y + state->py;
    static_cast<Graphics *>(services.graphics)->bind(0, state->texture);
    services.plotter->begin(7);
    services.plotter->color(state->color.r, state->color.g, state->color.b, state->color.a);
    services.plotter->uv(state->verts[0].u, state->verts[0].v);
    services.plotter->vertex((x + state->verts[0].x) * 2 / screenWidth,
                             (y + state->verts[0].y) * 2 / app.screenHeight);
    services.plotter->uv(state->verts[1].u, state->verts[1].v);
    services.plotter->vertex((x + state->verts[1].x) * 2 / screenWidth,
                             (y + state->verts[1].y) * 2 / app.screenHeight);
    services.plotter->uv(state->verts[2].u, state->verts[2].v);
    services.plotter->vertex((x + state->verts[2].x) * 2 / screenWidth,
                             (y + state->verts[2].y) * 2 / app.screenHeight);
    services.plotter->uv(state->verts[3].u, state->verts[3].v);
    services.plotter->vertex((x + state->verts[3].x) * 2 / screenWidth,
                             (y + state->verts[3].y) * 2 / app.screenHeight);
    services.plotter->end();
    return 0;
}
int Ripple::getSize(float *w, float *h, float *depth)
{
    if (!state)
        return fail;
    if (w)
        *w = float(state->displayWidth);
    if (h)
        *h = float(state->displayHeight);
    if (depth)
        *depth = 0;
    return 0;
}
int Ripple::getName(char *dst, unsigned length)
{
    if (!state)
        return fail;
    if (!dst)
        return 0x80070057;
    if (length < strlen(state->name) + 1)
        return 0x8007007a;
    strcpy(dst, state->name);
    return 0;
}
bool Ripple::supports(const Id &id)
{
    return !memcmp(&id, &labels.imageId, 16);
}
IUnknown *Ripple::texture()
{
    if (!state || !state->texture)
        return nullptr;
    state->texture->retain();
    return state->texture;
}
} // namespace DynamicTexture
} // namespace AVS
