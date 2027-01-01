// Inferred x86 interface. The allocator and resource factory remain external.
extern "C" long _InterlockedDecrement(volatile long *);
#pragma intrinsic(_InterlockedDecrement)
extern "C" long _InterlockedIncrement(volatile long *);
#pragma intrinsic(_InterlockedIncrement)
namespace AVS {
namespace Audio {
struct Id {
    unsigned words[4];
};
constexpr Id audioId = {{0x2071a770, 0x4400722e, 0x3886a69c, 0xe2fa2e0}};
struct AudioAPI {
    volatile long references;
    __declspec(noinline) AudioAPI();
    virtual int __stdcall query(const Id &, void **);
    virtual unsigned __stdcall retain();
    virtual unsigned __stdcall release();
    virtual void *createResource(unsigned, void *);
    virtual int unsupported(void *, void *);
    virtual AudioAPI *scalarDelete(unsigned);
};
static_assert(sizeof(AudioAPI) == 8, "x86 audio layout");
extern "C" void __cdecl releaseStorage(void *);
AudioAPI *AudioAPI::scalarDelete(unsigned flags) {
    if (flags)
        releaseStorage(this);
    return this;
}
int __stdcall AudioAPI::query(const Id &id, void **out) {
    if (!out)
        return 0x80070057;
    if (__builtin_expect(__builtin_memcmp(&id, &audioId, sizeof(Id)) != 0, 1))
        return 0x80004002;
    *out = this;
    retain();
    return 0;
}
AudioAPI::AudioAPI() : references(1) {}
__attribute__((minsize)) unsigned __stdcall AudioAPI::release() {
    // The x86 interface stores its counter immediately after the vptr.
    auto counter = reinterpret_cast<volatile long *>(reinterpret_cast<unsigned>(this) + sizeof(void *));
    if (_InterlockedDecrement(counter))
        return references;
    AudioAPI *self = this;
    if (self)
        self->scalarDelete(1);
    return 0;
}
unsigned __stdcall AudioAPI::retain() {
    _InterlockedIncrement(&references);
    return references;
}
int AudioAPI::unsupported(void *, void *) {
    return 0x80004005;
}
extern "C" int __cdecl avs_interactive() {
    return 0;
}
} // namespace Audio
} // namespace AVS

namespace AVS {
namespace Audio {
struct Service {
    virtual void slot0();
    virtual unsigned __stdcall retain();
    virtual unsigned __stdcall release();
    virtual void slot3();
    virtual void freeObject(Service *);
    virtual void slot5();
    virtual void slot6();
    virtual void slot7();
    virtual void slot8();
    virtual void slot9();
    virtual void slot10();
    virtual void slot11();
    virtual void __stdcall unregisterFirst();
    virtual void __cdecl logError(const char *, const char *, const char *);
    virtual void __cdecl logInfo(const char *, const char *, const char *);
    virtual void slot15();
    virtual void slot16();
    virtual void slot17();
    virtual void __stdcall unregisterSecond();
};
extern "C" {
extern Service *xaAc0, *xaAc4, *xaAb4, *xaA98, *xaA9c, *xaAac, *xaAa4, *xaAa0;
__declspec(selectany) extern const char xaModule[] = "audio_xa2";
__declspec(selectany) extern const char xaFormat[] = "%s: %s";
__declspec(selectany) extern const char xaReleased[] = "released.";
__declspec(selectany) extern const char xaInvalid[] = "vspace returned invalid refcount.";
}
inline void releaseAndClear(Service *&service) {
    if (service) {
        service->release();
        service = nullptr;
    }
}
extern "C" int __stdcall avs_release_instance() {
    if (xaAc0)
        xaAc0->unregisterFirst();
    if (xaAc4)
        xaAc4->unregisterSecond();
    releaseAndClear(xaAc0);
    if (xaAb4) {
        if (xaA98)
            xaA98->freeObject(xaAb4);
        if (xaAb4->release()) {
            auto logger = xaA9c;
            if (logger)
                logger->logError(xaFormat, xaModule, xaInvalid);
        }
    }
    releaseAndClear(xaAac);
    releaseAndClear(xaAa4);
    releaseAndClear(xaAa0);
    releaseAndClear(xaA98);
    if (auto logger = xaA9c)
        logger->logInfo(xaFormat, xaModule, xaReleased);
    if (auto logger = xaA9c) {
        logger->release();
        xaA9c = nullptr;
        return 0;
    }
    return 0;
}
} // namespace Audio
} // namespace AVS

// Resource classes and callback names follow RTTI. Unknown methods are
// declarations only. Prefix constructors emit the vtables for comparison.
extern "C" long _InterlockedExchange(volatile long *, long);
#pragma intrinsic(_InterlockedExchange)
namespace AVS {
namespace Audio {
namespace Resource {
struct VoiceOps;
struct Voice {
    VoiceOps *ops;
};
struct VoiceOps {
    void *prefix[12];
    int(__stdcall *setVolume)(Voice *, float, unsigned);
    void *middle[7];
    int(__stdcall *stop)(Voice *, unsigned, unsigned);
    void *slot21;
    int(__stdcall *flush)(Voice *);
};
struct VoiceNode {
    VoiceNode *next, *prev;
    Voice *instance;
};
extern "C" int currentStream;

#pragma pack(push, 4)
class OGG {
    volatile long references;
    volatile long active;
    volatile unsigned char flag;
    unsigned char reserved0d[3];
    float level, gain;
    unsigned char reserved18[0x18];
    int field30;
    float field34;
    unsigned char reserved38[0x10];
    int field48, field4c;
    unsigned char reserved50[4];
    unsigned rangeRate;
    unsigned char reserved58[0xc];
    unsigned streamPosition;
    unsigned char reserved68[4];
    VoiceNode *voices;
    unsigned rangeStartLow, rangeStartHigh;
    unsigned rangeEndLow, rangeEndHigh;
    double rangeStartSeconds, rangeEndSeconds;
    unsigned char reserved90[8];
    Voice *voice;

  public:
    OGG();

    virtual int __stdcall query(const Id &, void **);
    virtual unsigned __stdcall retain();
    virtual unsigned __stdcall release();
    virtual int init(void *, void *, void *);
    virtual void slot4();
    virtual int stop();
    virtual int slot6(void *);
    virtual unsigned char ready();
    virtual int slot8(int, int, int, int);
    virtual void setLevel(float);
    virtual float getLevel();
    virtual void set30(int);
    virtual int get30();
    virtual void set4c(int);
    virtual int get4c();
    virtual void set48(int);
    virtual int get48();
    virtual void slot17();
    virtual bool isActive();
    virtual void set34(float);
    virtual float get34();
    virtual void slot21();
    virtual int slot22(int);
    virtual OGG *dispose(unsigned);
    void destroy();
    class CallBack {
        OGG *owner;

      public:
        explicit CallBack(OGG *);
        virtual void __stdcall processingStart(unsigned);
        virtual void __stdcall processingEnd();
        virtual void __stdcall streamEnd();
        virtual void __stdcall bufferStart(void *);
        virtual void __stdcall bufferEnd(void *);
        virtual void __stdcall loopEnd(void *);
        virtual void __stdcall voiceError(void *, int);
        virtual CallBack *dispose(unsigned);
    };
};
#pragma pack(pop)
static_assert(sizeof(OGG) == 0x9c && alignof(OGG) == 4, "x86 OGG public prefix layout");

OGG::OGG() : references(1), active(0), flag(0), voice(nullptr) {}
OGG::CallBack::CallBack(OGG *resource) : owner(resource) {}
int OGG::slot6(void *) {
    return 0x80004005;
}
float OGG::getLevel() {
    return field34;
}
void OGG::set30(int value) {
    field30 = value;
}
int OGG::get30() {
    return field30;
}
void OGG::set4c(int value) {
    field4c = value;
}
int OGG::get4c() {
    return field4c;
}
void OGG::set48(int value) {
    field48 = value;
}
int OGG::get48() {
    return field48;
}
void OGG::set34(float value) {
    field34 = value;
}
float OGG::get34() {
    return field34;
}
void OGG::slot21() {}
int OGG::slot22(int) {
    return 0;
}
OGG *OGG::dispose(unsigned flags) {
    destroy();
    if (flags)
        releaseStorage(this);
    return this;
}
void __stdcall OGG::CallBack::processingStart(unsigned) {}
void __stdcall OGG::CallBack::processingEnd() {}
void __stdcall OGG::CallBack::bufferStart(void *) {}
void __stdcall OGG::CallBack::loopEnd(void *) {}
void __stdcall OGG::CallBack::voiceError(void *, int) {}
OGG::CallBack *OGG::CallBack::dispose(unsigned flags) {
    if (flags)
        releaseStorage(this);
    return this;
}
int __stdcall OGG::query(const Id &id, void **out) {
    if (!out)
        return 0x80070057;
    if (__builtin_expect(__builtin_memcmp(&id, &audioId, sizeof(Id)) != 0, 1))
        return 0x80004002;
    *out = this;
    retain();
    return 0;
}
__attribute__((minsize)) unsigned __stdcall OGG::release() {
    // The x86 interface stores its counter immediately after the vptr.
    auto counter = reinterpret_cast<volatile long *>(reinterpret_cast<unsigned>(this) + sizeof(void *));
    if (_InterlockedDecrement(counter))
        return references;
    OGG *self = this;
    if (self)
        self->dispose(1);
    return 0;
}
unsigned __stdcall OGG::retain() {
    _InterlockedIncrement(&references);
    return references;
}

int OGG::stop() {
    streamPosition = 0;
    if (voice) {
        voice->ops->flush(voice);
        voice->ops->stop(voice, 0, 0);
    }
    currentStream = 0;
    return 0;
}
void OGG::setLevel(float value) {
    level = value;
    if (voice)
        voice->ops->setVolume(voice, value * gain * 0.5f, 0);
}
unsigned char OGG::ready() {
    return flag;
}
bool OGG::isActive() {
    return voice != nullptr;
}
void __stdcall OGG::CallBack::streamEnd() {}
class PCM {
    volatile long references;
    volatile long active;
    volatile unsigned char flag;
    unsigned char reserved0d[3];
    float level, gain;
    unsigned char reserved18[0x18];
    int field30;
    float field34;
    unsigned char reserved38[0x10];
    int field48, field4c;
    unsigned char reserved50[0x14];
    unsigned streamPosition;
    unsigned char reserved68[4];
    VoiceNode *voices;
    unsigned char reserved70[0x28];
    Voice *voice;

  public:
    PCM();

    virtual int __stdcall query(const Id &, void **);
    virtual unsigned __stdcall retain();
    virtual unsigned __stdcall release();
    virtual int init(void *, void *, void *);
    virtual void slot4();
    virtual int stop();
    virtual int slot6(void *);
    virtual bool ready();
    virtual int slot8(int, int, int, int);
    virtual void setLevel(float);
    virtual float getLevel();
    virtual void set30(int);
    virtual int get30();
    virtual void set4c(int);
    virtual int get4c();
    virtual void set48(int);
    virtual int get48();
    virtual void slot17();
    virtual bool isActive();
    virtual void set34(float);
    virtual float get34();
    virtual void slot21();
    virtual int slot22(int);
    virtual PCM *dispose(unsigned);
    void destroy();
    class CallBack {
        PCM *owner;

      public:
        explicit CallBack(PCM *);
        virtual void __stdcall processingStart(unsigned);
        virtual void __stdcall processingEnd();
        virtual void __stdcall streamEnd();
        virtual void __stdcall bufferStart(void *);
        virtual void __stdcall bufferEnd(void *);
        virtual void __stdcall loopEnd(void *);
        virtual void __stdcall voiceError(void *, int);
        virtual CallBack *dispose(unsigned);
    };
};

PCM::PCM() : references(1), active(0), flag(0), voice(nullptr) {}
PCM::CallBack::CallBack(PCM *resource) : owner(resource) {}
int PCM::slot6(void *) {
    return 0x80004005;
}
float PCM::getLevel() {
    return field34;
}
void PCM::set30(int value) {
    field30 = value;
}
int PCM::get30() {
    return field30;
}
void PCM::set4c(int value) {
    field4c = value;
}
int PCM::get4c() {
    return field4c;
}
void PCM::set48(int value) {
    field48 = value;
}
int PCM::get48() {
    return field48;
}
void PCM::set34(float value) {
    field34 = value;
}
float PCM::get34() {
    return field34;
}
void PCM::slot21() {}
int PCM::slot22(int) {
    return 0;
}
PCM *PCM::dispose(unsigned flags) {
    destroy();
    if (flags)
        releaseStorage(this);
    return this;
}
void __stdcall PCM::CallBack::processingStart(unsigned) {}
void __stdcall PCM::CallBack::processingEnd() {}
void __stdcall PCM::CallBack::bufferStart(void *) {}
void __stdcall PCM::CallBack::loopEnd(void *) {}
void __stdcall PCM::CallBack::voiceError(void *, int) {}
PCM::CallBack *PCM::CallBack::dispose(unsigned flags) {
    if (flags)
        releaseStorage(this);
    return this;
}

int __stdcall PCM::query(const Id &, void **) {
    return 0x80004005;
}
unsigned __stdcall PCM::retain() {
    return 1;
}
unsigned __stdcall PCM::release() {
    return 0;
}
int PCM::stop() {
    for (auto node = voices->next; node != voices; node = node->next) {
        auto v = node->instance;
        if (v)
            v->ops->stop(v, 0, 0);
    }
    _InterlockedExchange(&active, 0);
    return 0;
}
void PCM::setLevel(float value) {
    level = value;
    for (auto node = voices->next; node != voices; node = node->next) {
        auto v = node->instance;
        if (v)
            v->ops->setVolume(v, value * gain * 0.5f, 0);
    }
}
bool PCM::ready() {
    return flag != 0;
}
bool PCM::isActive() {
    return active != 0;
}
int PCM::slot8(int, int, int, int) {
    return 0x80004005;
}
void __stdcall PCM::CallBack::bufferEnd(void *) {}
void __stdcall PCM::CallBack::streamEnd() {
    _InterlockedDecrement(&owner->active);
}
} // namespace Resource
} // namespace Audio
} // namespace AVS
