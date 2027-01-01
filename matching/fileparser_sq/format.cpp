#include <stdarg.h>
extern "C" {
int __cdecl formatList(char *, const char *, void *, char *);
int __cdecl formatIndex(char *output, const char *format, ...) {
    int result;
    va_list args;
    va_start(args, format);
    result = formatList(output, format, nullptr, args);
    va_end(args);
    return result;
}
}
