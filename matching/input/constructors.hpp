#pragma once
namespace AVS {
namespace GameInput {
Keyboard::Keyboard() : references(1), enabled(false) {}
Keyboard::~Keyboard() {}
XInput::XInput(int slot) : references(1), enabled(false), initialized(false) {
    memset(&state, 0, sizeof(state));
    index = slot;
    const char *names[] = {INPUT_LABEL(controller1), INPUT_LABEL(controller2), INPUT_LABEL(controller3),
                           INPUT_LABEL(controller4)};
    strcpy(state.name, names[slot]);
}
XInput::~XInput() {}

} // namespace GameInput
} // namespace AVS
InputMapper::~InputMapper() {}
InputMapper::InputMapper() : references(1) {
    memset(counts, 0, sizeof(counts) + sizeof(deviceReferences));
}
