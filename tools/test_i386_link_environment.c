#include <stdio.h>
_Static_assert(sizeof(void*) == 4, "not i386");
int main(void) { return puts("ordinary link smoke") < 0; }
