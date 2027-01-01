#include <cassert>
#include <cstdio>
#include <cstring>
#include <memory>
#include <regex>
#include <new>
static void* scratch = nullptr;
static int scratchCount = 0, searchCount = 0;
static void* trackedNew(std::size_t length) {
    assert(!scratch);
    scratch = ::operator new(length);
    ++scratchCount;
    return scratch;
}
static void trackedDelete(void* p) noexcept {
    assert(p == scratch);
    ::operator delete(p);
    scratch = nullptr;
    --scratchCount;
}
struct PatternStorageDeleter {
    void operator()(char *buffer) const noexcept {
        trackedDelete(buffer);
    }
};
struct Search {
    static Search* latest;
    char name[16];
    void* file;
    int cursor;
    std::regex pattern;
    Search() { assert(!latest); latest = this; ++searchCount; }
    ~Search() { latest = nullptr; --searchCount; }
};
Search* Search::latest = nullptr;
static Search* createPattern(const char* filter) {
#ifdef BASELINE
    auto search = new Search;
    memset(search->name, 0, sizeof(search->name));
    search->file = nullptr;
    search->cursor = 0;
    if (filter && *filter) {
        // The historical function does not release this pattern buffer
        // after constructing the regex. This is a static comparison model.
        char *buffer = static_cast<char *>(trackedNew(strlen(filter) * 2 + 1));
        char *p = buffer;
        *p = 0;
        const char *input = filter;
        for (unsigned i = 0; *input; ++i, ++input) {
            if (!i && *input == '*') {
                *p++ = '.';
                *p++ = '*';
            } else {
                *p++ = *input;
            }
            *p = 0;
        }
        search->pattern = std::regex(buffer);
    } else {
        search->pattern = std::regex(".*");
    }
#else
    std::unique_ptr<Search> pendingSearch(new Search);
    auto search = pendingSearch.get();
    memset(search->name, 0, sizeof(search->name));
    search->file = nullptr;
    search->cursor = 0;
    if (filter && *filter) {
        // The regex owns its compiled pattern; this scalar buffer is scratch.
        std::unique_ptr<char, PatternStorageDeleter> buffer(
            static_cast<char *>(trackedNew(strlen(filter) * 2 + 1)));
        char *p = buffer.get();
        *p = 0;
        const char *input = filter;
        for (unsigned i = 0; *input; ++i, ++input) {
            if (!i && *input == '*') {
                *p++ = '.';
                *p++ = '*';
            } else {
                *p++ = *input;
            }
            *p = 0;
        }
        search->pattern = std::regex(buffer.get());
    } else {
        search->pattern = std::regex(".*");
    }
    search = pendingSearch.release();
#endif
    return search;
}
static void discardOutstanding() {
    if (scratch) trackedDelete(scratch);
    if (Search::latest) delete Search::latest;
}
static bool validCase(const char* filter, const char* text, bool expected) {
    Search* s = createPattern(filter);
    bool result = std::regex_match(text, s->pattern) == expected &&
        searchCount == 1 && scratchCount == 0 && s->file == nullptr && s->cursor == 0;
    delete s;
    result = result && searchCount == 0;
    discardOutstanding(); // avoid keeping allocations from the deliberately rejected baseline
    return result;
}
static bool invalidCase() {
    bool threw = false;
    try { (void)createPattern("["); }
    catch (const std::regex_error&) { threw = true; }
    bool result = threw && searchCount == 0 && scratchCount == 0;
    discardOutstanding();
    return result;
}
int main() {
    const bool wildcard = validCase("*ok", "xxok", true);
    const bool noFilter = validCase(nullptr, "abc", true);
    const bool invalid = invalidCase();
    std::printf("wildcard=%d default=%d invalid_cleanup=%d\n", wildcard, noFilter, invalid);
    return wildcard && noFilter && invalid ? 0 : 1;
}