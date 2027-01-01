#pragma once
namespace AVS {
namespace Composition {
struct CompositionReferenceBase : IUnknown {
    CompositionReferenceBase() noexcept;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    virtual ~CompositionReferenceBase();
    volatile long references;
    unsigned char baseState;
};
static_assert(sizeof(CompositionReferenceBase) == 0x0c, "base size");

struct SpriteMutex {
    alignas(4) unsigned char storage[48];
    SpriteMutex(const SpriteMutex &) = delete;
    SpriteMutex &operator=(const SpriteMutex &) = delete;
    SpriteMutex() noexcept;
    ~SpriteMutex() noexcept;
};
} // namespace Composition
} // namespace AVS
