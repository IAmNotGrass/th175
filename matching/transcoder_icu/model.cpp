// This plugin does not maintain the allocation counter used by tilemap.
#define AVS_DECLARE_DELETE_ONLY
#include "avs_abi.hpp"
void *__cdecl operator new(unsigned size) {
    if (allocator)
        return allocator->allocate(size);
    if (auto p = malloc(size))
        return p;
    throw std::bad_alloc();
}
void __cdecl operator delete(void *data) noexcept {
    if (allocator)
        allocator->deallocate(data);
    else
        free(data);
}
namespace AVS {
namespace Transcoder {
extern const Id transcoderId = {{0x1a1c85e, 0x4bd12817, 0xf20b59e, 0x839fe5da}};
class TranscoderAPI : public IUnknown {
  public:
    long references = 1;
    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;

    virtual int measure(const char *, int, int, int);
    virtual int convert(const char *, int, char *, int, int, int);
    virtual int detectEncoding(const unsigned char *, int);
    virtual const unsigned char *nextChar(const unsigned char *, int);
    virtual bool hasBom(const unsigned char *);
    virtual ~TranscoderAPI() {}
};
static_assert(sizeof(TranscoderAPI) == 8, "x86");
int __stdcall TranscoderAPI::query(const Id &id, void **out) {
    if (!out)
        return 0x80070057;
    if (memcmp(&id, &transcoderId, sizeof(Id)))
        return 0x80004002;
    *out = this;
    retain();
    return 0;
}
unsigned __stdcall TranscoderAPI::retain() {
    _InterlockedIncrement(&references);
    return references;
}
unsigned __stdcall TranscoderAPI::release() {
    long n = _InterlockedDecrement(&references);
    if (!n) {
        delete this;
        return 0;
    }
    return references;
}
extern "C" void *__cdecl memset(void *, int, unsigned);
extern "C" int __cdecl strcpy_s(char *, unsigned, const char *);
extern "C" int __cdecl ucnv_convert_71(const char *, const char *, char *, int, const char *, int, int *);
extern const char sizeDstAscii[] = "US-ASCII";
extern const char sizeDstSjis[] = "Shift_JIS";
extern const char sizeDstUtf8[] = "UTF-8";
extern const char sizeDstUtf16[] = "UTF-16";
extern const char sizeDstUtf16Be[] = "UTF-16BE";
extern const char sizeDstEuc[] = "EUC-JP";
extern const char sizeDstJis[] = "ISO-2022-JP";
extern const char sizeSrcAscii[] = "US-ASCII";
extern const char sizeSrcSjis[] = "Shift_JIS";
extern const char sizeSrcUtf8[] = "UTF-8";
extern const char sizeSrcUtf16[] = "UTF-16";
extern const char sizeSrcUtf16Be[] = "UTF-16BE";
extern const char sizeSrcEuc[] = "EUC-JP";
extern const char sizeSrcJis[] = "ISO-2022-JP";
// The size and write calls use different names for code pages 932 and 1200.
int TranscoderAPI::measure(const char *text, int length, int dstCode, int srcCode) {
    char dst[64] = {};
    switch (dstCode) {
    case 0:
        strcpy_s(dst, 64, sizeDstAscii);
        break;
    case 932:
        strcpy_s(dst, 64, sizeDstSjis);
        break;
    case 65001:
        strcpy_s(dst, 64, sizeDstUtf8);
        break;
    case 1200:
        strcpy_s(dst, 64, sizeDstUtf16);
        break;
    case 1201:
        strcpy_s(dst, 64, sizeDstUtf16Be);
        break;
    case 20932:
        strcpy_s(dst, 64, sizeDstEuc);
        break;
    case 50220:
        strcpy_s(dst, 64, sizeDstJis);
        break;
    default:
        return 0;
    }
    char src[64] = {};
    switch (srcCode) {
    case 0:
        strcpy_s(src, 64, sizeSrcAscii);
        break;
    case 932:
        strcpy_s(src, 64, sizeSrcSjis);
        break;
    case 65001:
        strcpy_s(src, 64, sizeSrcUtf8);
        break;
    case 1200:
        strcpy_s(src, 64, sizeSrcUtf16);
        break;
    case 1201:
        strcpy_s(src, 64, sizeSrcUtf16Be);
        break;
    case 20932:
        strcpy_s(src, 64, sizeSrcEuc);
        break;
    case 50220:
        strcpy_s(src, 64, sizeSrcJis);
        break;
    default:
        return 0;
    }
    int status = 0;
    return ucnv_convert_71(dst, src, nullptr, 0, text, length, &status);
}
extern const char copyDstAscii[] = "US-ASCII";
extern const char copyDstSjis[] = "MS932";
extern const char copyDstUtf8[] = "UTF-8";
extern const char copyDstUtf16[] = "UTF-16LE";
extern const char copyDstUtf16Be[] = "UTF-16BE";
extern const char copyDstEuc[] = "EUC-JP";
extern const char copyDstJis[] = "ISO-2022-JP";
extern const char copySrcAscii[] = "US-ASCII";
extern const char copySrcSjis[] = "MS932";
extern const char copySrcUtf8[] = "UTF-8";
extern const char copySrcUtf16[] = "UTF-16LE";
extern const char copySrcUtf16Be[] = "UTF-16BE";
extern const char copySrcEuc[] = "EUC-JP";
extern const char copySrcJis[] = "ISO-2022-JP";
int TranscoderAPI::convert(const char *text, int length, char *buffer, int capacity, int dstCode,
                           int srcCode) {
    if (srcCode == 65001 && (unsigned char)text[0] == 0xef && (unsigned char)text[1] == 0xbb &&
        (unsigned char)text[2] == 0xbf)
        text += 3;
    char dst[64] = {};
    switch (dstCode) {
    case 0:
        strcpy_s(dst, 64, copyDstAscii);
        break;
    case 932:
        strcpy_s(dst, 64, copyDstSjis);
        break;
    case 65001:
        strcpy_s(dst, 64, copyDstUtf8);
        break;
    case 1200:
        strcpy_s(dst, 64, copyDstUtf16);
        break;
    case 1201:
        strcpy_s(dst, 64, copyDstUtf16Be);
        break;
    case 20932:
        strcpy_s(dst, 64, copyDstEuc);
        break;
    case 50220:
        strcpy_s(dst, 64, copyDstJis);
        break;
    default:
        return 0;
    }
    char src[64] = {};
    switch (srcCode) {
    case 0:
        strcpy_s(src, 64, copySrcAscii);
        break;
    case 932:
        strcpy_s(src, 64, copySrcSjis);
        break;
    case 65001:
        strcpy_s(src, 64, copySrcUtf8);
        break;
    case 1200:
        strcpy_s(src, 64, copySrcUtf16);
        break;
    case 1201:
        strcpy_s(src, 64, copySrcUtf16Be);
        break;
    case 20932:
        strcpy_s(src, 64, copySrcEuc);
        break;
    case 50220:
        strcpy_s(src, 64, copySrcJis);
        break;
    default:
        return 0;
    }
    int status = 0;
    return ucnv_convert_71(dst, src, buffer, capacity, text, length, &status);
}

extern const char moduleName[] = "transcoder_icu";
extern const char messageFormat[] = "%s: %s";
extern const char noReader[] = "failed to read data for ICU (icudt**.dat)";
extern const char dataPath[] = "lib/transcode/icudt71l.dat";
extern const char noFile[] = "failed to read data for ICU (icudt**.dat)";
extern const char readFailure[] = "failed to read data for ICU (icudt**.dat)";
extern const char allocationFailure[] = "Allocation failure for TranscoderICU.";
extern const char initialized[] = "initialized.";
extern const char invalidRefCount[] = "transcoder_icu returned invalid refcount.";
extern const char released[] = "released.";
extern const Id loggerId = {{0x7f00ded2, 0x4f71cbac, 0x86ef185, 0x7d7e99f5}};
extern const Id allocatorId = {{0x6d5c1f70, 0x48825294, 0xfc8a85be, 0x8d2c720b}};
extern const Id registryId = {{0x1db3d422, 0x4f21fab9, 0x777b028b, 0x363891c0}};
extern const Id fileId = {{0xad62f783, 0x44c6d739, 0xb72f9383, 0x419da61f}};
struct File : IUnknown {
    virtual bool read(void *, unsigned) = 0;
    virtual void reserved4() = 0;
    virtual void reserved5() = 0;
    virtual void reserved6() = 0;
    virtual unsigned long long size() = 0;
};
struct Files : IUnknown {
    virtual void reserved3() = 0;
    virtual File *open(const char *, int) = 0;
};
extern TranscoderAPI *api;
extern Registry *registry;
extern Logger *logger;
extern unsigned char *dataBlock;
// ICU common data header as observed at the plugin boundary.
struct Archive {
    const struct ArchiveMethods *methods;
    unsigned char *header;
    void *toc;
    bool owned;
    bool mapped;
    unsigned short flags;
    void *memory;
    void *mapping;
    int length;
};
static_assert(sizeof(Archive) == 28, "archive size");
extern "C" void __fastcall inspectArchive(Archive *, int *);
extern "C" {
extern void *(__cdecl *icuAllocate)(void *, unsigned);
extern void(__cdecl *icuFree)(void *, void *);
extern void *icuContext;
extern Archive *icuPackages[10];
extern Archive icuEmpty;
extern void *icuMutex;
extern unsigned char icuMutexState[];
extern void(__cdecl *icuCleanup)();
void __cdecl cleanupData();
void *__fastcall initLock(void *);
int __cdecl lockMutex(void *);
void __cdecl unlockMutex(void *);
void __cdecl lockCommon(void *);
__declspec(noreturn) void __cdecl lockError(int);
}
// These internal ICU routines remain pending. The two callers supply
// distinct warning flags to the optimizer during whole-program compilation.
extern "C" __declspec(noinline) bool __cdecl publishArchive(Archive *source, bool warn, int *status) {
    if (*status > 0)
        return false;
    Archive *copy = static_cast<Archive *>(icuAllocate ? icuAllocate(icuContext, sizeof(Archive))
                                                       : malloc(sizeof(Archive)));
    if (!copy)
        *status = 7;
    else {
        memset(copy, 0, sizeof(Archive));
        copy->length = -1;
        copy->owned = true;
    }
    if (*status > 0)
        return false;
    bool owned = copy->owned;
    *copy = *source;
    copy->owned = owned;
    if (int error = lockMutex(icuMutex ? icuMutex : initLock(icuMutexState)))
        lockError(error);
    bool inserted = false;
    int i = 0;
    for (; i < 10; ++i) {
        if (icuPackages[i]) {
            inserted = false;
            if (icuPackages[i]->header == source->header)
                break;
        } else {
            icuPackages[i] = copy;
            inserted = true;
            break;
        }
    }
    unlockMutex(icuMutex);
    if (i == 10 && warn)
        *status = -127;
    if (inserted) {
        lockCommon(nullptr);
        icuCleanup = cleanupData;
        unlockMutex(icuMutex);
    } else if (copy != &icuEmpty) {
        if (icuFree)
            icuFree(icuContext, copy);
        else
            free(copy);
    }
    return inserted;
}
extern "C" void __cdecl udata_setCommonData_71(unsigned char *data, int *status) {
    if (!status || *status > 0)
        return;
    if (!data) {
        *status = 1;
        return;
    }
    Archive info = {};
    info.length = -1;
    info.header = (data[2] == 0xda && data[3] == 0x27) ? data : data + 8;
    inspectArchive(&info, status);
    if (*status <= 0)
        publishArchive(&info, true, status);
}
extern "C" int __stdcall avs_initialize_instance(IUnknown *host) {
    host->query(allocatorId, reinterpret_cast<void **>(&allocator));
    if (host->query(registryId, reinterpret_cast<void **>(&registry)) < 0)
        return 0x80004005;
    if (host->query(loggerId, reinterpret_cast<void **>(&logger)) < 0)
        return 0x80004005;
    Files *files = nullptr;
    if (host->query(fileId, reinterpret_cast<void **>(&files)) < 0) {
        if (logger)
            logger->error(messageFormat, moduleName, noReader);
        return 0x80004005;
    }
    auto file = files->open(dataPath, 0);
    files->release();
    if (!file) {
        if (logger)
            logger->error(messageFormat, moduleName, noFile);
        return 0x80004005;
    }
    unsigned size = static_cast<unsigned>(file->size());
    dataBlock = static_cast<unsigned char *>(::operator new(size));
    if (!file->read(dataBlock, size)) {
        if (logger)
            logger->error(messageFormat, moduleName, readFailure);
        file->release();
        return 0x80004005;
    }
    file->release();
    int status = 0;
    udata_setCommonData_71(dataBlock, &status);
    if (status > 0)
        return 0x80004005;
    api = new TranscoderAPI;
    if (!api) {
        if (logger)
            logger->error(messageFormat, moduleName, allocationFailure);
        return 0x80004005;
    }
    registry->add(api);
    if (logger)
        logger->info(messageFormat, moduleName, initialized);
    return 0;
}
extern "C" int __stdcall avs_release_instance() {
    if (api) {
        if (registry)
            registry->remove(api);
        if (api->release() && logger)
            logger->warn(messageFormat, moduleName, invalidRefCount);
    }
    drop(registry);
    drop(allocator);
    if (logger) {
        logger->info(messageFormat, moduleName, released);
        drop(logger);
    }
    return 0;
}

bool TranscoderAPI::hasBom(const unsigned char *p) {
    if (!p[0])
        return false;
    if (!p[1])
        return false;
    if (p[0] == 0xff && p[1] == 0xfe)
        return true;
    if (p[0] == 0xfe && p[1] == 0xff)
        return true;
    if (!p[2])
        return false;
    if (p[0] != 0xef)
        return false;
    if (p[1] != 0xbb)
        return false;
    if (p[2] != 0xbf)
        return false;
    return true;
}
} // namespace Transcoder
} // namespace AVS
extern "C" {
extern const unsigned char *(__stdcall *icuNext)(const unsigned char *);
}
namespace AVS {
namespace Transcoder {
// Byte stepping for the encoding IDs used by the plugin.
const unsigned char *TranscoderAPI::nextChar(const unsigned char *p, int encoding) {
    if (!encoding)
        return p + 1;
    if (encoding == 1200 || encoding == 1201)
        return p + 2;
    if (encoding == 65001) {
        const unsigned char first = p[0];
        if (first < 0x80)
            return p + 1;
        const unsigned char second = p[1];
        if (first >= 0xc2 && first <= 0xdf && second >= 0x80 && second <= 0xbf)
            return p + 2;
        const unsigned char third = p[2];
        if (first >= 0xe0 && first <= 0xef && second >= 0x80 && second <= 0xbf &&
            third >= 0x80 && third <= 0xbf)
            return p + 3;
        if (first >= 0xf0 && first <= 0xf7 && second >= 0x80 && second <= 0xbf &&
            third >= 0x80 && third <= 0xbf && p[3] >= 0x80 && p[3] <= 0xbf)
            return p + 4;
        return p + 1;
    }
    if (encoding == 932)
        return icuNext(p);
    return p + 1;
}

extern const char packageName[] = "icudt71l";

struct ArchiveMethods {
    void *(__cdecl *lookup)(Archive *, const char *, int *, int *);
};
extern "C" {
extern int triedDefault;
Archive *__fastcall getPackage(const char *, int, int *);
Archive *__fastcall readPackage(const char *, int *);
Archive *__fastcall loadItem(void *, void *, void *, const char *, const char *, int *, int *);
__declspec(noinline) Archive *__cdecl findItem(bool common, const char *path, const char *, const char *key,
                                               const char *, const char *type, const char *name, void *accept,
                                               void *context, int *local, int *status) {
    int index = common ? 0 : -1;
    bool retried = false;
    for (;;) {
        Archive *package = getPackage(path, index, local);
        if (*local <= 0 && package) {
            int size;
            auto header = package->methods->lookup(package, key, &size, local);
            if (header) {
                auto found = loadItem(header, accept, context, type, name, local, status);
                if (*status > 0)
                    return nullptr;
                if (found) {
                    found->length = size;
                    return found;
                }
            }
        }
        if (*local == 7) {
            *status = 7;
            break;
        }
        if (!common)
            break;
        if (package) {
            ++index;
            continue;
        }
        if (retried)
            break;
        if (!triedDefault) {
            auto loaded = getPackage(path, -1, local);
            Archive info = {};
            info.length = -1;
            if (loaded) {
                bool owned = info.owned;
                info = *loaded;
                info.owned = owned;
                publishArchive(&info, false, local);
            } else
                triedDefault = 1;
        }
        auto current = readPackage(packageName, local);
        if (*local > 0 || !current)
            break;
        lockCommon(nullptr);
        bool present = false;
        for (int i = 0; i < 10; ++i)
            if (icuPackages[i] && icuPackages[i]->header == current->header) {
                present = true;
                break;
            }
        unlockMutex(icuMutex);
        if (!present)
            break;
        retried = true;
    }
    return nullptr;
}
}

// Pending scan. Like the mapped code, this expects a readable prefix.
int TranscoderAPI::detectEncoding(const unsigned char *p, int length) {
    if (p[0] == 0xff) {
        if (p[1] == 0xfe)
            return 1200;
    } else if (p[0] == 0xfe) {
        if (p[1] == 0xff)
            return 1201;
    } else if (p[0] == 0xef && p[1] == 0xbb && p[2] == 0xbf)
        return 65001;
    const auto end = p + (length - 4);
    bool badSjis = false, nonAscii = false, badUtf8 = false;
    for (; p < end; ++p) {
        auto a = p[0], b = p[1], c = p[2], d = p[3];
        if (a == 0x1b) {
            if (b == 0x24 && d == 0x42)
                return 50220;
            if (b == 0x28 && d == 0x42)
                return 50220;
        } else if (a >= 0x80) {
            nonAscii = true;
            if ((a >= 0x81 && a <= 0x9f) || (a >= 0xe0 && a <= 0xef)) {
                if (b < 0x40 || b > 0xfc)
                    badSjis = true;
            }
            if (a >= 0xc2 && a <= 0xdf) {
                if (b < 0x80 || b > 0xbf)
                    badUtf8 = true;
            }
            if (a >= 0xe0 && a <= 0xef) {
                if (b < 0x80 || b > 0xbf || c < 0x80 || c > 0xbf)
                    badUtf8 = true;
            }
            if (a >= 0xf0 && a <= 0xf7) {
                if (b < 0x80 || b > 0xbf || c < 0x80 || c > 0xbf || d < 0x80 || d > 0xbf)
                    badUtf8 = true;
            }
        }
    }
    if (nonAscii) {
        if (!badSjis)
            return 932;
        if (!badUtf8)
            return 65001;
    }
    return 0;
}
} // namespace Transcoder
} // namespace AVS

// Callers must supply a resident, readable UTF-16 span with nonnegative length
// whose byte range is valid in the 32-bit address space. The helper reads only
// indices below length; it does not probe or validate the backing allocation.
extern "C" __declspec(noinline) int __cdecl icuHashUChars(const unsigned short *data, int length) {
    unsigned int hash = 0;
    if (data) {
        unsigned int end = static_cast<unsigned int>(length);
        unsigned int current = reinterpret_cast<unsigned int>(data);
        const unsigned int stride = static_cast<unsigned int>((length - 32) / 32 + 1);
        end = current + end * 2u;
        const unsigned int step = stride * 2u;
        while (current < end) {
            const unsigned short unit = *reinterpret_cast<const unsigned short *>(current);
            current += step;
            hash = hash * 37u + unit;
        }
    }
    return static_cast<int>(hash);
}
namespace AVS {
namespace Transcoder {
// With bit 1 set, the inline buffer starts immediately after the flags.
struct IcuStringView {
    struct ShortString {
        unsigned char header[4];
        unsigned short flags;
        unsigned short units[29];
    };
    struct LongString {
        unsigned char header[4];
        unsigned short flags;
        unsigned char reserved[2];
        int length;
        int capacity;
        const unsigned short *units;
    };
    union {
        ShortString local;
        LongString external;
    };
    __declspec(noinline) const unsigned short *data();
    __declspec(noinline) int capacity();
    __declspec(noinline) int encodedLength();
    __declspec(noinline) int getLength();
    __declspec(noinline) unsigned char flagBit0();
    __declspec(noinline) bool hasValidData();
    __declspec(noinline) const unsigned short *dataIfValid();
    __declspec(noinline) int hashCode();
    __declspec(noinline) bool equalData(const IcuStringView *, int);
    __declspec(noinline) bool equals(const IcuStringView *);
    __declspec(noinline) bool notEquals(const IcuStringView *);
};
static_assert(sizeof(IcuStringView) == 64, "x86 string storage");
const unsigned short *IcuStringView::data() {
    return local.flags & 2 ? local.units : external.units;
}
int IcuStringView::capacity() {
    return local.flags & 2 ? 29 : external.capacity;
}
int IcuStringView::encodedLength() {
    return static_cast<short>(local.flags) >> 5;
}
int IcuStringView::getLength() {
    const short encoded = static_cast<short>(local.flags);
    if (encoded >= 0)
        return encoded >> 5;
    return external.length;
}
unsigned char IcuStringView::flagBit0() {
    return static_cast<unsigned char>(local.flags & 1);
}
bool IcuStringView::hasValidData() {
    return (local.flags & 0x11) == 0;
}
const unsigned short *IcuStringView::dataIfValid() {
    if (local.flags & 0x11)
        return nullptr;
    return local.flags & 2 ? local.units : external.units;
}
// This object must have a valid encoded or external length and data storage;
// external length is nonnegative and does not exceed external.capacity.
int IcuStringView::hashCode() {
    const int flags = local.flags;
    const short encoded = static_cast<short>(flags);
    const int length = encoded >= 0 ? encoded >> 5 : external.length;
    const unsigned short *units = flags & 2 ? local.units : external.units;
    const int hash = icuHashUChars(units, length);
    return hash == 0 ? 1 : hash;
}
bool IcuStringView::equalData(const IcuStringView *other, int length) {
    const unsigned short *leftUnits = local.flags & 2 ? local.units : external.units;
    const unsigned short *rightUnits = other->local.flags & 2 ? other->local.units : other->external.units;
    const unsigned char *left = reinterpret_cast<const unsigned char *>(leftUnits);
    const unsigned char *right = reinterpret_cast<const unsigned char *>(rightUnits);
    const unsigned int bytes = static_cast<unsigned int>(length) * 2u;
    for (unsigned int i = 0; i < bytes; ++i)
        if (left[i] != right[i])
            return false;
    return true;
}
bool IcuStringView::equals(const IcuStringView *other) {
    const int flags = local.flags;
    if (flags & 1)
        return other->local.flags & 1;
    const short encoded = static_cast<short>(flags);
    const int length = encoded >= 0 ? encoded >> 5 : external.length;
    const int otherFlags = other->local.flags;
    const short otherEncoded = static_cast<short>(otherFlags);
    const int otherLength = otherEncoded >= 0 ? otherEncoded >> 5 : other->external.length;
    if (otherFlags & 1)
        return false;
    if (length != otherLength)
        return false;
    return equalData(other, length);
}
bool IcuStringView::notEquals(const IcuStringView *other) {
    return !equals(other);
}
} // namespace Transcoder
} // namespace AVS
