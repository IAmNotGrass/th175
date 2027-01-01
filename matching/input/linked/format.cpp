struct Id {
    unsigned words[4];
};

// Observed 12-byte records preceding the joystick format. Field meanings are unresolved.
struct Record {
    unsigned short tag;
    unsigned reserved[2];
};
static_assert(sizeof(Record) == 12, "record stride");
constexpr Record a = {0x16}, b = {0x1417}, c = {0x14}, e = {0x1415}, g = {0x18}, h = {0x1514}, j = {0x1418},
                 k = {0x15};
extern const Record formatRecords[] = {a, a, a, b, b, c, c, e, g, g, e, e, e, e, e, e, e, e, e, e, e,
                                       e, e, e, e, e, e, h, h, e, e, e, e, e, j, j, j, j, k, e, c};

#define AVS_DEFINE_FORMAT
#include "joystick.hpp"
