/* Independent freestanding compiler probe. The resulting PE is never run. */
#ifndef VALUE
#define VALUE 17
#endif

int entry(void) {
    return VALUE;
}
