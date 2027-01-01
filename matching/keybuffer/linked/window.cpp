#include "interfaces.hpp"

extern "C" {
__declspec(dllimport) void* __stdcall ImmGetContext(void*);
__declspec(dllimport) int __stdcall ImmReleaseContext(void*, void*);
__declspec(dllimport) int __stdcall ImmNotifyIME(void*, unsigned, unsigned, unsigned);
__declspec(dllimport) long __stdcall CallWindowProcA(long, void*, unsigned, unsigned, long);
}

namespace AVS { namespace KeyBuffer {

extern "C" long __stdcall windowProc(void* window, unsigned message, unsigned key, long parameter) {
    // WM_IME_STARTCOMPOSITION cancels composition on the host window.
    if (message == 0x10d) {
        void* context = ImmGetContext(window);
        ImmNotifyIME(context, 0x15, 4, 0);
        ImmReleaseContext(window, context);
        return 0;
    }
    if (message == 0x100) { // WM_KEYDOWN
        if (key == 0x2e) {
            unsigned next = (buffers.write + 1) & 255u;
            if (next != buffers.read) {
                buffers.bytes[buffers.write] = static_cast<char>(key);
                buffers.write = next;
            }
        }
        unsigned next = (keyWrite + 1) & 255u;
        if (next != buffers.keyRead) {
            buffers.keys[keyWrite] = static_cast<unsigned short>(key);
            keyWrite = next;
        }
    } else if (message == 0x101) { // WM_KEYUP
        unsigned next = (keyWrite + 1) & 255u;
        if (next != buffers.keyRead) {
            unsigned position = keyWrite;
            unsigned value = -static_cast<int>(static_cast<unsigned short>(key));
            buffers.keys[position] = value;
            keyWrite = next;
        }
    } else if (message == 0x102) { // WM_CHAR
        unsigned next = (buffers.write + 1) & 255u;
        if (next != buffers.read) {
            buffers.bytes[buffers.write] = static_cast<char>(key);
            buffers.write = next;
        }
    }
    return CallWindowProcA(previousProc, window, message, key, parameter);
}

} } // namespace AVS::KeyBuffer
