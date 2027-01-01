extern "C" {
int __cdecl boundedFormat(char *, unsigned, const char *, void *, char *);
int __cdecl formatList(char *output, const char *format, void *locale, char *args) {
    return boundedFormat(output, ~0u, format, locale, args);
}
}
