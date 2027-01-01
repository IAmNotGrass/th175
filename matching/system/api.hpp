#pragma once
namespace AVS {
namespace System {
struct ISystemAPI : IUnknown {
    virtual void *findFile(const char *, const char *) = 0;
    virtual bool findNext(void *) = 0;
    virtual int findClose(void *) = 0;
    virtual unsigned fileAttributes(const char *) = 0;
    virtual unsigned rawAttributes(const char *) = 0;
    virtual int time() = 0;
    virtual int showCursor(bool) = 0;
    virtual int enableVsync(bool) = 0;
    virtual int clientRect(int, int) = 0;
    virtual int metrics(int) = 0;
    virtual int touch(const char *) = 0;
    virtual int updateFps() = 0;
    virtual int renderFps() = 0;
    virtual int yieldThread() = 0;
};
class SystemAPI : public ISystemAPI {
  public:
    long references = 1;
    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;

    void *findFile(const char *, const char *) override;
    bool findNext(void *) override;
    int findClose(void *) override;
    unsigned fileAttributes(const char *) override;
    unsigned rawAttributes(const char *) override;
    int time() override;
    int showCursor(bool) override;
    int enableVsync(bool) override;
    int clientRect(int, int) override;
    int metrics(int) override;
    int touch(const char *) override;
    int updateFps() override;
    int renderFps() override;
    int yieldThread() override;
    virtual ~SystemAPI() {}
};
static_assert(sizeof(SystemAPI) == 8, "x86");
}
}
