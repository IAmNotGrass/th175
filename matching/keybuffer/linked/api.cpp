#include "interfaces.hpp"
namespace AVS { namespace KeyBuffer {

alignas(4) Buffers buffers;

KeyBufferAPI::KeyBufferAPI() {
    references = 1;
    buffers.write = 0;
    buffers.read = 0;
}

int KeyBufferAPI::clear() {
    buffers.write = 0;
    buffers.read = 0;
    return 0;
}

char KeyBufferAPI::get() {
    unsigned position = buffers.read;
    if (position == buffers.write)
        return 0;
    char value = buffers.bytes[position];
    buffers.read = (position + 1) & 255u;
    return value;
}

int KeyBufferAPI::push(char value) {
    unsigned position = buffers.write;
    unsigned next = (position + 1) & 255u;
    if (next == buffers.read)
        return static_cast<int>(0x80004005u);
    buffers.bytes[position] = value;
    buffers.write = next;
    return 0;
}

int KeyBufferAPI::getKey() {
    unsigned position = buffers.keyRead;
    if (position == keyWrite)
        return 0;
    // The getter sign-extends the low byte of the 32-bit event.
    char value = static_cast<char>(buffers.keys[position]);
    buffers.keyRead = (position + 1) & 255u;
    return value;
}

} } // namespace AVS::KeyBuffer
