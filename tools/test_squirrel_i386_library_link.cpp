#include <squirrel.h>
static_assert(sizeof(void*) == 4, "not i386");
static_assert(SQUIRREL_VERSION_NUMBER == 310, "unexpected Squirrel headers");
int main() {
    HSQUIRRELVM vm = sq_open(16);
    if (!vm) return 1;
    sq_close(vm);
    return 0;
}
