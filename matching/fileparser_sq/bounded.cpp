extern "C" {
unsigned long long *__cdecl localPrintfOptions();
int __cdecl commonFormat(unsigned long long, char *, unsigned, const char *, void *, char *);
int __cdecl boundedFormat(char *output, unsigned capacity, const char *format, void *locale, char *args) {
    int written = commonFormat(*localPrintfOptions() | 1, output, capacity, format, locale, args);
    return written < 0 ? -1 : written;
}
}
