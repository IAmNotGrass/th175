#pragma once
// DirectInput joystick data format, using the Win32 x86 ABI.
struct Guid {
    unsigned data1;
    unsigned short data2, data3;
    unsigned char data4[8];
};
struct ObjectFormat {
    const Guid *guid;
    unsigned offset, type, flags;
};
struct DataFormat {
    unsigned size, objectSize, flags, dataSize, objectCount;
    ObjectFormat *objects;
};
static_assert(sizeof(Guid) == 16 && sizeof(ObjectFormat) == 16 && sizeof(DataFormat) == 24, "x86 ABI");

#if defined(AVS_INPUT_LINK) && !defined(AVS_DEFINE_FORMAT)
extern "C" const DataFormat c_dfDIJoystick;
extern "C" const Id directSystemId, directDeviceId;
#else
extern "C" {
extern ObjectFormat rgodfDIJoystick[44];
extern const DataFormat c_dfDIJoystick = {sizeof(DataFormat), sizeof(ObjectFormat), 1, 0x50, 44,
                                          rgodfDIJoystick};
#ifdef AVS_DEFINE_FORMAT

extern const Id directSystemId = {{0xbf798030, 0x4da2483a, 0x645d99aa, 0x009736ed}};
extern const Id directDeviceId = {{0x54d41080, 0x4833dc15, 0x8f741ba4, 0x7981a373}};
#endif
#define AXIS_GUID(name, first)                                                                               \
    extern const Guid name = {first, 0xc9f3, 0x11cf, {0xbf, 0xc7, 0x44, 0x45, 0x53, 0x54, 0, 0}}
AXIS_GUID(GUID_XAxis, 0xa36d02e0);
AXIS_GUID(GUID_YAxis, 0xa36d02e1);
AXIS_GUID(GUID_ZAxis, 0xa36d02e2);
AXIS_GUID(GUID_RxAxis, 0xa36d02f4);
AXIS_GUID(GUID_RyAxis, 0xa36d02f5);
AXIS_GUID(GUID_RzAxis, 0xa36d02e3);
AXIS_GUID(GUID_Slider, 0xa36d02e4);
AXIS_GUID(GUID_POV, 0xa36d02f2);
#undef AXIS_GUID

// Any instance, optional objects. Axes carry the position aspect.
constexpr unsigned optional = 0x80000000u, anyInstance = 0x00ffff00u;
constexpr unsigned axisType = 3, povType = 0x10, buttonType = 0x0c, positionAspect = 0x100;
#define AXIS(g, o) {&g, o, optional | anyInstance | axisType, positionAspect}
#define POV(o) {&GUID_POV, o, optional | anyInstance | povType, 0}
#define BUTTON(n) {nullptr, 0x30 + (n), optional | anyInstance | buttonType, 0}
ObjectFormat rgodfDIJoystick[] = {AXIS(GUID_XAxis, 0x00),
                                  AXIS(GUID_YAxis, 0x04),
                                  AXIS(GUID_ZAxis, 0x08),
                                  AXIS(GUID_RxAxis, 0x0c),
                                  AXIS(GUID_RyAxis, 0x10),
                                  AXIS(GUID_RzAxis, 0x14),
                                  AXIS(GUID_Slider, 0x18),
                                  AXIS(GUID_Slider, 0x1c),
                                  POV(0x20),
                                  POV(0x24),
                                  POV(0x28),
                                  POV(0x2c),
                                  BUTTON(0),
                                  BUTTON(1),
                                  BUTTON(2),
                                  BUTTON(3),
                                  BUTTON(4),
                                  BUTTON(5),
                                  BUTTON(6),
                                  BUTTON(7),
                                  BUTTON(8),
                                  BUTTON(9),
                                  BUTTON(10),
                                  BUTTON(11),
                                  BUTTON(12),
                                  BUTTON(13),
                                  BUTTON(14),
                                  BUTTON(15),
                                  BUTTON(16),
                                  BUTTON(17),
                                  BUTTON(18),
                                  BUTTON(19),
                                  BUTTON(20),
                                  BUTTON(21),
                                  BUTTON(22),
                                  BUTTON(23),
                                  BUTTON(24),
                                  BUTTON(25),
                                  BUTTON(26),
                                  BUTTON(27),
                                  BUTTON(28),
                                  BUTTON(29),
                                  BUTTON(30),
                                  BUTTON(31)};
#undef AXIS
#undef POV
#undef BUTTON
static_assert(sizeof(rgodfDIJoystick) / sizeof(rgodfDIJoystick[0]) == 44, "joystick objects");
}

#endif
