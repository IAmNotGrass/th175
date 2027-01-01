// Separate the command interpreter from the VM to preserve native RTTI and vtable order.
#define AVS_PLANG_HANDLER
#include "commands.cpp"
