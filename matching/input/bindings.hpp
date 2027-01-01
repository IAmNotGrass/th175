#pragma once
// Script registrations and callbacks use the native types from model.cpp.
namespace AVS {
namespace GameInput {
__forceinline void bindFunction(Vm vm, const char *name, Callback fn) {
    script->pushRoot(vm);
    script->pushString(vm, name, -1);
    script->pushClosure(vm, fn, 0);
    script->newSlot(vm, -3, 0);
    script->popCount(vm, 1);
}
__forceinline void bindCode(Vm vm, const char *name, int value) {
    script->pushConstants(vm);
    script->pushString(vm, name, -1);
    script->pushInteger(vm, value);
    script->setSlot(vm, -3);
    script->popCount(vm, 1);
}
extern "C" int __cdecl scriptAssign(Vm);
extern "C" int __cdecl scriptUnassign(Vm);
extern "C" int __cdecl scriptState(Vm);
extern "C" int __cdecl scriptClear(Vm);
extern "C" int __cdecl scriptPressed(Vm);
extern "C" int __cdecl scriptSetVibration(Vm);
extern "C" int __cdecl scriptActiveDevice(Vm);
extern "C" int __cdecl scriptCursorPos(Vm);
extern "C" int __cdecl scriptGetChar(Vm);
extern "C" int __cdecl scriptDeviceName(Vm);
extern "C" int __cdecl scriptWaitRelease(Vm);
extern "C" int __cdecl scriptInvalidPeriod(Vm);
extern "C" int __cdecl scriptHoldGroupMask(Vm);
extern "C" int __cdecl scriptHoldMaxFrame(Vm);
extern "C" int __cdecl scriptEnableHold(Vm);
__declspec(noinline) int registerScript() {
    if (!script)
        return 0x80004005;
    Vm vm = script->rootVm();
    bindFunction(vm, INPUT_LABEL(nameAssign), scriptAssign);
    bindFunction(vm, INPUT_LABEL(nameUnassign), scriptUnassign);
    bindFunction(vm, INPUT_LABEL(nameState), scriptState);
    bindFunction(vm, INPUT_LABEL(nameClear), scriptClear);
    bindFunction(vm, INPUT_LABEL(namePressed), scriptPressed);
    bindFunction(vm, INPUT_LABEL(nameSetVibration), scriptSetVibration);
    bindFunction(vm, INPUT_LABEL(nameActiveDevice), scriptActiveDevice);
    bindFunction(vm, INPUT_LABEL(nameCursorPos), scriptCursorPos);
    bindFunction(vm, INPUT_LABEL(nameGetChar), scriptGetChar);
    bindFunction(vm, INPUT_LABEL(nameDeviceName), scriptDeviceName);
    bindFunction(vm, INPUT_LABEL(nameWaitRelease), scriptWaitRelease);
    bindFunction(vm, INPUT_LABEL(nameInvalidPeriod), scriptInvalidPeriod);
    bindFunction(vm, INPUT_LABEL(nameHoldGroupMask), scriptHoldGroupMask);
    bindFunction(vm, INPUT_LABEL(nameHoldMaxFrame), scriptHoldMaxFrame);
    bindFunction(vm, INPUT_LABEL(nameEnableHold), scriptEnableHold);
#define INPUT_KEY(name, value) bindCode(vm, INPUT_LABEL(key_##name), value);
#include "keys.hpp"
#undef INPUT_KEY
    return 0;
}

extern "C" int __cdecl scriptAssign(Vm vm) {
    if (script->getTop(vm) != 3)
        return script->raiseError(vm, INPUT_LABEL(assignUsage));
    int port = 0;
    script->getInteger(vm, 2, &port);
    int key = 0;
    script->getInteger(vm, 3, &key);
    mapper->add(port, key);
    return 0;
}
extern "C" int __cdecl scriptUnassign(Vm vm) {
    if (script->getTop(vm) != 3)
        return script->raiseError(vm, INPUT_LABEL(unassignUsage));
    int port = 0;
    script->getInteger(vm, 2, &port);
    int key = 0;
    script->getInteger(vm, 3, &key);
    mapper->remove(port, key);
    return 0;
}
extern "C" int __cdecl scriptState(Vm vm) {
    if (script->getTop(vm) != 2)
        return script->raiseError(vm, INPUT_LABEL(stateUsage));
    int port = 0;
    script->getInteger(vm, 2, &port);
    int value = mapper->read(port);
    script->pushInteger(vm, value);
    return 1;
}
extern "C" int __cdecl scriptClear(Vm vm) {
    if (script->getTop(vm) != 1)
        return script->raiseError(vm, INPUT_LABEL(clearUsage));
    mapper->clear();
    return 0;
}
extern "C" int __cdecl scriptPressed(Vm vm) {
    if (script->getTop(vm) != 2)
        return script->raiseError(vm, INPUT_LABEL(pressedUsage));
    if (!keyboardFocus)
        script->pushBool(vm, false);
    else {
        int key = 0;
        script->getInteger(vm, 2, &key);
        bool down = input->pressed(key);
        script->pushBool(vm, down);
    }
    return 1;
}
} // namespace GameInput
} // namespace AVS

namespace AVS {
namespace GameInput {
extern "C" int __cdecl scriptHoldGroupMask(Vm vm) {
    if (script->getTop(vm) - 1 != 1)
        return script->raiseError(vm, INPUT_LABEL(groupMaskUsage));
    int value = 0x0fffffff;
    script->getInteger(vm, 2, &value);
    holdGroupMask = value;
    return 0;
}
extern "C" int __cdecl scriptHoldMaxFrame(Vm vm) {
    if (script->getTop(vm) - 1 != 1)
        return script->raiseError(vm, INPUT_LABEL(maxFrameUsage));
    int value = 30;
    script->getInteger(vm, 2, &value);
    holdMaxFrame = value;
    return 0;
}
extern "C" int __cdecl scriptEnableHold(Vm vm) {
    if (script->getTop(vm) - 1 != 2)
        return script->raiseError(vm, INPUT_LABEL(enableHoldUsage));
    int index = -1;
    script->getInteger(vm, 2, &index);
    int value = 0;
    script->getBool(vm, 3, &value);
    if ((unsigned)index <= 31)
        keyStatus[index].tracked = (value == 1);
    return 0;
}

} // namespace GameInput
} // namespace AVS

namespace AVS {
namespace GameInput {

__forceinline void refreshPad(ScriptObject *handle) {
    if (script) {
        Vm vm = script->rootVm();
        if (vm) {
            script->pushObject(vm, *handle);
            KeyName *key = keyNames;
            int count = 32;
            do {
                script->pushString(vm, key->text, key->length);
                script->pushInteger(vm, 0);
                script->newSlot(vm, -3, 0);
                ++key;
            } while (--count);
            script->popCount(vm, 1);
        }
    }
}
extern "C" int __cdecl scriptWaitRelease(Vm vm) {
    int count = script->getTop(vm) - 1;
    if (count != 1 && count != 2)
        return script->raiseError(vm, INPUT_LABEL(waitUsage));
    int device = -1;
    if (count >= 1)
        script->getInteger(vm, 2, &device);
    int value = -1;
    if (count >= 2)
        script->getInteger(vm, 3, &value);
    switch (device) {
    case 0:
        waitRelease[0] = value;
        refreshPad(&pad1);
        break;
    case 32:
        waitRelease[1] = value;
        refreshPad(&pad2);
        break;
    case 64:
        waitRelease[2] = value;
        refreshPad(&pad3);
        break;
    case 96:
        waitRelease[3] = value;
        refreshPad(&pad4);
        break;
    default:
        return script->raiseError(vm, INPUT_LABEL(waitDevice));
    }
    expireTimers();
    return 0;
}
extern "C" int __cdecl scriptInvalidPeriod(Vm vm) {
    if (script->getTop(vm) - 1 != 2)
        return script->raiseError(vm, INPUT_LABEL(periodUsage));
    int device = -1;
    script->getInteger(vm, 2, &device);
    int value = -1;
    script->getInteger(vm, 3, &value);
    switch (device) {
    case 0:
        invalidPeriod[0] = value;
        refreshPad(&pad1);
        break;
    case 32:
        invalidPeriod[1] = value;
        refreshPad(&pad2);
        break;
    case 64:
        invalidPeriod[2] = value;
        refreshPad(&pad3);
        break;
    case 96:
        invalidPeriod[3] = value;
        refreshPad(&pad4);
        break;
    default:
        return script->raiseError(vm, INPUT_LABEL(periodDevice));
    }
    expireTimers();
    return 0;
}

extern "C" int __cdecl scriptSetVibration(Vm vm) {
    if (script->getTop(vm) != 5)
        return script->raiseError(vm, INPUT_LABEL(vibrateUsage));
    int port = 0;
    script->getInteger(vm, 2, &port);
    int left = 0;
    script->getInteger(vm, 3, &left);
    int right = 0;
    script->getInteger(vm, 4, &right);
    int duration = 0;
    script->getInteger(vm, 5, &duration);
    input->vibrate(static_cast<short>(port), left, right, duration);
    return 0;
}
extern "C" int __cdecl scriptActiveDevice(Vm vm) {
    if (script->getTop(vm) != 1)
        return script->raiseError(vm, INPUT_LABEL(lastUsage));
    int value = mapper->last();
    script->pushInteger(vm, value);
    return 1;
}
extern "C" int __cdecl scriptGetChar(Vm vm) {
    int arguments = script->getTop(vm) - 1;
    if (arguments != 0 && arguments != 1)
        return script->raiseError(vm, INPUT_LABEL(firstUsage));
    int index = -1;
    if (arguments >= 1)
        script->getInteger(vm, 2, &index);
    auto key = input->firstKey(static_cast<short>(index));
    script->pushInteger(vm, static_cast<short>(key));
    return 1;
}
} // namespace GameInput
} // namespace AVS

namespace AVS {
namespace GameInput {

extern "C" int __cdecl scriptDeviceName(Vm vm) {
    int arguments = script->getTop(vm) - 1;
    if (arguments != 0 && arguments != 1)
        return script->raiseError(vm, INPUT_LABEL(deviceNameUsage));
    int index = -1;
    if (arguments >= 1)
        script->getInteger(vm, 2, &index);
    char name[512] = {};
    if (input->read(static_cast<short>(index), name, sizeof(name)) >= 0) {
        script->pushString(vm, name, -1);
        return 1;
    }
    return 0;
}
} // namespace GameInput
} // namespace AVS

namespace AVS {
namespace GameInput {
struct CursorInfo {
    unsigned size, flags;
    void *cursor;
    Point position;
};
extern GameApp *gameApp;
extern void *keyboardWindow;
extern "C" {
extern INPUT_API(void *, GetWindow, GetWindow, (void *, unsigned));
extern INPUT_API(int, GetCursorInfo, GetCursorInfo, (CursorInfo *));
}
extern "C" int __cdecl scriptCursorPos(Vm p) {
    int arguments = script->getTop(p) - 1;
    if (arguments != 0 && arguments != 1)
        return script->raiseError(p, INPUT_LABEL(mouseUsage));
    void *window = GetWindow(keyboardWindow, 5);
    CursorInfo cursor;
    memset(&cursor, 0, sizeof(cursor));
    cursor.size = sizeof(CursorInfo);
    GetCursorInfo(&cursor);
    if (window)
        ScreenToClient(window, &cursor.position);
    else
        ScreenToClient(keyboardWindow, &cursor.position);
    int x = cursor.position.x;
    int y = cursor.position.y;
    if (gameApp) {
        int width = gameApp->width();
        int height = gameApp->height();
        Rect rect;
        if (window)
            GetClientRect(window, &rect);
        else
            GetClientRect(keyboardWindow, &rect);
        int w = rect.right - rect.left, h = rect.bottom - rect.top;
        if (w && h) {
            x = width * x / w;
            y = height * y / h;
        } else {
            x = y = -1;
        }
    }
    script->newTable(p);
    script->pushString(p, INPUT_LABEL(xName), -1);
    script->pushInteger(p, x);
    script->newSlot(p, -3, 0);
    script->pushString(p, INPUT_LABEL(yName), -1);
    script->pushInteger(p, y);
    script->newSlot(p, -3, 0);
    return 1;
}

} // namespace GameInput
} // namespace AVS
