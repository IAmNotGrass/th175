#include "interfaces.hpp"

using namespace AVS::Steam;

// The class names and inheritance produce the callback RTTI carried by the AVS.
class CCallbackBase {
  public:
    virtual void Run(void *) = 0;
    virtual void Run(void *, bool, unsigned long long) = 0;
    virtual int GetCallbackSizeBytes() = 0;

  protected:
    CCallbackBase() : flags(0), callbackId(0) {
    }

    unsigned char flags;
    int callbackId;
};

template <int Size> class CCallbackImpl : private CCallbackBase {
  public:
    void Run(void *data, bool, unsigned long long) override {
        Run(data);
    }
    virtual void Run(void *) override = 0;
    int GetCallbackSizeBytes() override {
        return Size;
    }
    virtual ~CCallbackImpl() {
        if (flags & 1)
            SteamAPI_UnregisterCallback(this);
    }

  protected:
    void Register(int id) {
        SteamAPI_RegisterCallback(this, id);
    }
};

class CGameManager {
  public:
    struct CCallbackInternal_OnGameOverlayActivated : private CCallbackImpl<1> {
        CCallbackInternal_OnGameOverlayActivated() {
            Register(331);
        }
        void Run(void *data) override {
            const bool active = *static_cast<const unsigned char *>(data) != 0;
            if (active) {
                services.loop->pause(true, 0);
                services.overlay.store(true);
            } else {
                services.loop->pause(false, 0);
                services.overlay.store(false);
            }
        }
    };
};

static CGameManager::CCallbackInternal_OnGameOverlayActivated overlayCallback;
