#define AVS_DECLARE_DELETE_ONLY
#include "types.hpp"

namespace AVS {
namespace TileMap {
void ChipResource::destroy() {
    // Keep the null check in the MSVC deleting call sequence.
    auto resource = this;
    if (resource)
        delete resource;
}

ChipResource::~ChipResource() {
    --chipResourceCount;
}
int ChipResource::serialize(void *, unsigned) {
    return 0x80004005;
}
int ChipResource::unknown15(int) {
    return 0x80004005;
}
bool ChipResource::unknown16(const Id &id) {
    return memcmp(&id, &labels.chipId, 16) == 0;
}
int ChipResource::unknown17(int) {
    return 0x80004005;
}
int ChipResource::unknown18() {
    return 0x80004005;
}
bool ChipResource::unknown19() {
    return true;
}
int ChipResource::unknown20(int, int) {
    return 0;
}
unsigned __stdcall ChipResource::retain() {
    _InterlockedIncrement(&references);
    return references;
}
int __stdcall ChipResource::query(const Id &id, void **out) {
    if (!out)
        return 0x80070057;
    if (!memcmp(&id, &labels.chipId, 16)) {
        *out = this;
        retain();
        return 0;
    }
    auto p = chip();
    if (p && p->object)
        return p->object->query(id, out);
    return 0x80004002;
}
unsigned __stdcall ChipResource::release() {
    long n = _InterlockedDecrement(&references);
    if (!n) {
        delete this;
        return 0;
    }
    return references;
}
int ChipResource::setGroup(int n) {
    auto p = chip();
    if (!p)
        return 0x80004005;
    p->group = n;
    return 0;
}
int ChipResource::getGroup() {
    auto p = chip();
    if (!p)
        return 0;
    return p->group;
}
// Descriptive names only. The observed layout is four optional output
// words followed by two independent integer properties.
int ChipResource::getBounds(int *a, int *b, int *c, int *d) {
    auto p = chip();
    if (!p)
        return 0x80004005;
    if (a)
        *a = p->rest[0];
    if (b)
        *b = p->rest[1];
    if (c)
        *c = p->rest[2];
    if (d)
        *d = p->rest[3];
    return 0;
}
int ChipResource::setField1(int n) {
    auto p = chip();
    if (!p)
        return 0x80004005;
    p->rest[4] = n;
    return 0;
}
int ChipResource::getField1() {
    auto p = chip();
    if (!p)
        return 0;
    return p->rest[4];
}
int ChipResource::setField2(int n) {
    auto p = chip();
    if (!p)
        return 0x80004005;
    p->rest[5] = n;
    return 0;
}
int ChipResource::getField2() {
    auto p = chip();
    if (!p)
        return 0;
    return p->rest[5];
}
int ChipResource::setIndexed1(int which, int value) {
    // Snapshot the selector after the resource index, before following context.
    unsigned key = index;
    int selector = static_cast<const volatile int &>(which);
    auto p = chip(key);
    if (!p)
        return 0x80004005;
    switch (selector) {
    case 0:
        p->rest[6] = value;
        return 0;
    case 1:
        p->rest[7] = value;
        return 0;
    case 2:
        p->rest[8] = value;
        return 0;
    case 3:
        p->rest[9] = value;
        return 0;
    case 4:
        p->rest[10] = value;
        return 0;
    case 5:
        p->rest[11] = value;
        return 0;
    case 6:
        p->rest[12] = value;
        return 0;
    case 7:
        p->rest[13] = value;
        return 0;
    case 8:
        p->rest[14] = value;
        return 0;
    case 9:
        p->rest[15] = value;
        return 0;
    default:
        return 0x80070057;
    }
}

int ChipResource::getIndexed1(int which) {
    // Snapshot the selector after the resource index, before following context.
    unsigned key = index;
    int selector = static_cast<const volatile int &>(which);
    auto p = chip(key);
    if (!p)
        return 0;
    switch (selector) {
    case 0:
        return p->rest[6];
    case 1:
        return p->rest[7];
    case 2:
        return p->rest[8];
    case 3:
        return p->rest[9];
    case 4:
        return p->rest[10];
    case 5:
        return p->rest[11];
    case 6:
        return p->rest[12];
    case 7:
        return p->rest[13];
    case 8:
        return p->rest[14];
    case 9:
        return p->rest[15];
    default:
        return 0;
    }
}

int ChipResource::setIndexed2(int which, int value) {
    // Snapshot the selector after the resource index, before following context.
    unsigned key = index;
    int selector = static_cast<const volatile int &>(which);
    auto p = chip(key);
    if (!p)
        return 0x80004005;
    switch (selector) {
    case 0:
        p->rest[16] = value;
        return 0;
    case 1:
        p->rest[17] = value;
        return 0;
    case 2:
        p->rest[18] = value;
        return 0;
    case 3:
        p->rest[19] = value;
        return 0;
    case 4:
        p->rest[20] = value;
        return 0;
    case 5:
        p->rest[21] = value;
        return 0;
    case 6:
        p->rest[22] = value;
        return 0;
    case 7:
        p->rest[23] = value;
        return 0;
    case 8:
        p->rest[24] = value;
        return 0;
    case 9:
        p->rest[25] = value;
        return 0;
    default:
        return 0x80070057;
    }
}

int ChipResource::getIndexed2(int which) {
    // Snapshot the selector after the resource index, before following context.
    unsigned key = index;
    int selector = static_cast<const volatile int &>(which);
    auto p = chip(key);
    if (!p)
        return 0;
    switch (selector) {
    case 0:
        return p->rest[16];
    case 1:
        return p->rest[17];
    case 2:
        return p->rest[18];
    case 3:
        return p->rest[19];
    case 4:
        return p->rest[20];
    case 5:
        return p->rest[21];
    case 6:
        return p->rest[22];
    case 7:
        return p->rest[23];
    case 8:
        return p->rest[24];
    case 9:
        return p->rest[25];
    default:
        return 0;
    }
}

int ChipResource::getName(char *buffer, unsigned capacity) {
    auto p = chip();
    if (p) {
        // Preserve the observed check followed by a second resource-pointer read.
        Resource *volatile &object = p->object;
        if (!object)
            return 0;
        ChipImage *target;
        // The output starts null before the second resource-pointer read.
        static_cast<ChipImage *volatile &>(target) = nullptr;
        if (object->query(labels.imageId, reinterpret_cast<void **>(&target)) >= 0) {
            int result = target->getName(buffer, capacity);
            target->release();
            return result;
        }
        return 0x80004005;
    }
    return 0;
}
int ChipResource::setBounds(int a, int b, int c, int d) {
    auto p = chip();
    if (!p)
        return 0x80004005;
    p->rest[0] = a;
    p->rest[1] = b;
    p->rest[2] = c;
    p->rest[3] = d;
    if (p->object) {
        ChipRegion *region = nullptr;
        p->object->query(labels.regionId, reinterpret_cast<void **>(&region));
        if (region) {
            ChipImage *image = nullptr;
            p->object->query(labels.imageId, reinterpret_cast<void **>(&image));
            if (image) {
                region->setRegion(image, static_cast<float>(static_cast<int>(p->rest[0])),
                                  static_cast<float>(static_cast<int>(p->rest[1])),
                                  static_cast<float>(static_cast<int>(p->rest[2])),
                                  static_cast<float>(static_cast<int>(p->rest[3])), 0.f, 0.f);
                image->release();
            }
            region->release();
        }
    }
    return 0;
}
int ChipResource::m4() {
    return chip()->object->m4();
}
int ChipResource::m5(float a, float b, float c, float d, float e, float f) {
    return chip()->object->m5(a, b, c, d, e, f);
}
int ChipResource::m6(float a, float b, float c) {
    return chip()->object->m6(a, b, c);
}
int ChipResource::m7(int a, float b) {
    return chip()->object->m7(a, b);
}
int ChipResource::m8(float a, float b, float c) {
    return chip()->object->m8(a, b, c);
}
int ChipResource::m9(float a, float b, float c) {
    return chip()->object->m9(a, b, c);
}
int ChipResource::m10(float a, float b, float c) {
    return chip()->object->m10(a, b, c);
}
int ChipResource::m11(float a, float b, float c) {
    return chip()->object->m11(a, b, c);
}
int ChipResource::m12() {
    return chip()->object->m12();
}
int ChipResource::m13(int a) {
    return chip()->object->m13(a);
}
} // namespace TileMap
} // namespace AVS
