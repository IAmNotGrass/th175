extern "C" unsigned long long printfFlags;
extern "C" __declspec(noinline) inline unsigned long long *__cdecl __local_stdio_printf_options() {
    return &printfFlags;
}
extern "C" int __cdecl __stdio_common_vsprintf(unsigned long long, char *, unsigned, const char *, void *,
                                               char *);
extern "C" int __cdecl formatText(char *out, const char *format, ...) {
    int result = __stdio_common_vsprintf(*__local_stdio_printf_options() | 1, out, ~0u, format, nullptr,
                                         reinterpret_cast<char *>(&format) + 4);
    return result < 0 ? -1 : result;
}
