#include <string>
constexpr bool prefixAccepts(const char *path, const char *filter) {
    if (!path)
        return false;
    char root[260] = {};
    std::string dir(path);
    return true;
}
static_assert(!prefixAccepts(nullptr,nullptr));
static_assert(prefixAccepts("",nullptr));
static_assert(prefixAccepts("dir",nullptr));
static_assert(prefixAccepts("dir","*"));