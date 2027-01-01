#define _CRT_SECURE_NO_WARNINGS
#define AVS_INTERFACES_ONLY
#include "avs_abi.hpp"
#include "api.hpp"
#include <regex>
#include <cstdlib>
#include <cstring>
#ifdef AVS_SYSTEM_LINK
// Share SystemAPI and the plugin's RTTI in a single LTCG translation unit.
#include <intrin.h>
#include "model.cpp"
#else
#include "allocation.hpp"
#include "array.hpp"
#endif

// Keep the comparison out of line and inline the two concatenation helpers.
#if defined(_MSC_VER) && !defined(__clang__)
template __declspec(noinline) std::string &std::string::assign(const char *const, unsigned);
template __declspec(noinline) std::string &std::string::append(const char *const, unsigned);
template __declspec(noinline) bool std::string::_Equal(const char *const) const noexcept;
template __forceinline std::string std::operator+(const std::string &, const char *const);
template __forceinline std::string::basic_string(std::_String_constructor_concat_tag,
    const std::string &, const char *const, unsigned, const char *const, unsigned);
template __declspec(noinline) std::basic_regex<char>::basic_regex(
    const char *, std::regex_constants::syntax_option_type);
// The parser calls the radix helper directly for decimal escapes and counts.
// Assertions copy the backtracking state through its out-of-line constructor.
template __declspec(noinline) int
    std::_Parser<const char *, char, std::regex_traits<char>>::_Do_digits(int, int);
template __declspec(noinline) std::_Bt_state_t<std::string::const_iterator>::_Bt_state_t(
    const std::_Bt_state_t<std::string::const_iterator> &);
#endif

namespace AVS {
namespace System {
#ifdef AVS_SYSTEM_LINK
// The linked suffixes occupy distinct fields of the label block. Pass the
// known lengths to the same MSVC append and concatenation paths.
__forceinline std::string indexPath(std::string &&directory) {
    return std::move(directory.append(diskSuffix, sizeof(diskSuffix) - 1));
}
__forceinline std::string attributePath(const std::string &prefix) {
    const auto length = prefix.size();
    constexpr auto suffixLength = sizeof(indexSuffix) - 1;
    if (prefix.max_size() - length < suffixLength)
        std::_Xlen_string();
    return {std::_String_constructor_concat_tag{}, prefix, prefix.c_str(), length, indexSuffix, suffixLength};
}
void buildPattern(char *, const char *);
#else
__forceinline std::string indexPath(std::string &&directory) {
    return std::move(directory) + ".index";
}
__forceinline std::string attributePath(const std::string &prefix);
__forceinline void buildPattern(char *buffer, const char *dir) {
    sprintf(buffer, "%s\\%s", dir, "*");
}
#endif

struct Search {
    char name[0x208];
    void *file;
    struct {
        unsigned char info[44];
        char filename[260];
        char alternate[14];
        char reserve[2];
    } data;
    std::regex pattern;
    std::vector<std::string> files;
    int cursor;
};
static_assert(sizeof(Search) == 0x370, "x86 search");
static_assert(sizeof(std::smatch) == 0x38, "x86 match results");
static_assert(sizeof(std::string) == 24, "x86 filename");
#ifdef AVS_SYSTEM_LINK
extern "C" __declspec(dllimport) int __stdcall FindNextFileA(void *, void *);
extern "C" __declspec(dllimport) int __stdcall FindClose(void *);
extern "C" __declspec(dllimport) unsigned __stdcall GetFileAttributesA(const char *);
#else
extern "C" int(__stdcall *FindNextFileA)(void *, void *);
extern "C" int(__stdcall *FindClose)(void *);
extern "C" unsigned(__stdcall *GetFileAttributesA)(const char *);
#endif
extern IUnknown *service2c;
struct IndexReader : IUnknown {
    virtual int count() = 0;
    virtual void reserved4() = 0;
    virtual const char *entry(int, int) = 0;
};
struct IndexService : IUnknown {
    virtual int open(const char *, IndexReader **) = 0;
};
extern IUnknown *service44;
struct DirectoryService : IUnknown {
    virtual void slot3() = 0;
    virtual void slot4() = 0;
    virtual void slot5() = 0;
    virtual void slot6() = 0;
    virtual void slot7() = 0;
    virtual void slot8() = 0;
    virtual void slot9() = 0;
    virtual int directory(char *, unsigned) = 0;
};
#ifdef AVS_SYSTEM_LINK
extern "C" __declspec(dllimport) void * __stdcall FindFirstFileA(const char *, void *);
#else
extern "C" void *(__stdcall *FindFirstFileA)(const char *, void *);
#endif

// Indexed entries and disk enumeration use separate search paths.
void *SystemAPI::findFile(const char *path, const char *filter) {
    char root[260] = {};
    std::string dir(path);
    if (static_cast<DirectoryService *>(service44)->directory(root, sizeof(root)) >= 0)
        dir = std::string(root) + dir;
    auto search = new Search;
    memset(search->name, 0, sizeof(search->name));
    search->file = nullptr;
    search->cursor = 0;
    if (filter && *filter) {
        // The historical function does not release this pattern buffer
        // after constructing the regex. This is a static comparison model.
        char *buffer = static_cast<char *>(::operator new(strlen(filter) * 2 + 1));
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
#ifdef AVS_SYSTEM_LINK
        search->pattern = std::regex(defaultPattern, 2);
#else
        search->pattern = std::regex(".*", 2);
#endif
    }
    if (service2c) {
        IndexReader *reader = nullptr;
        // Success supplies a retained reader; cell strings are borrowed until reader release/reset.
        if (static_cast<IndexService *>(service2c)->open((indexPath(std::string(dir.c_str()))).c_str(), &reader) >= 0) {
            for (int i = 0; i < reader->count(); ++i) {
                const char *key = reader->entry(0, i);
                if (!key || !*key)
                    continue;
                std::string name(key);
                std::smatch matches;
                // The two insertions have distinct exception states.
                if (!filter || !*filter)
                    search->files.push_back(key);
                else if (std::regex_match(name, matches, search->pattern) == true)
                    search->files.push_back(key);
            }
            reader->release();
            if (search->files.size() >= 1) {
                // The provider does not bound field length; callers need a name that fits this buffer.
                strcpy(search->name, search->files[0].c_str());
                return search;
            }
        }
    }
    char pattern[520] = {};
    buildPattern(pattern, dir.c_str());
    memset(&search->data, 0, sizeof(search->data));
    search->file = FindFirstFileA(pattern, &search->data);
    if (!search->file) {
        delete search;
        return nullptr;
    }
    if (!search->data.filename[0]) {
        FindClose(search->file);
        delete search;
        return nullptr;
    }
    while (search->file) {
        std::string name(search->data.filename);
        std::smatch matches;
        if (std::regex_match(name, matches, search->pattern))
            break;
        if (FindNextFileA(search->file, &search->data) != 1) {
            FindClose(search->file);
            search->file = nullptr;
            delete search;
            return nullptr;
        }
    }
    strcpy(search->name, search->data.filename);
    return search;
}
// The disk and indexed paths update different parts of the iterator.
bool SystemAPI::findNext(void *handle) {
    Search *search = static_cast<Search *>(handle);
    if (!search)
        return false;
    if (search->file) {
        while (search->file) {
            if (!FindNextFileA(search->file, &search->data)) {
                search->name[0] = 0;
                return false;
            }
            std::string name(search->data.filename);
            std::smatch matches;
            if (std::regex_match(name, matches, search->pattern) == true) {
                strcpy(search->name, search->data.filename);
                return true;
            }
        }
        return false;
    }
    if (search->cursor >= static_cast<int>(search->files.size()))
        return false;
    strcpy(search->name, search->files[search->cursor].c_str());
    ++search->cursor;
    return true;
}
// Distinct string addresses are visible in the file attribute query.
#ifndef AVS_SYSTEM_LINK
extern const char initialName[];
extern const char emptyPrefix[];
extern const char emptyName[];
extern const char indexSuffix[];
__forceinline std::string attributePath(const std::string &prefix) {
    return prefix + indexSuffix;
}
#endif

// The open call runs during construction, so an exception unwinds the
// string. On normal exit the request releases its buffer without resetting
// the temporary. This mirrors the pinned x86 MSVC release string layout.
struct IndexRequest {
    static_assert(_ITERATOR_DEBUG_LEVEL == 0, "release string storage");
    union {
        std::string path;
    };
    IndexRequest(const IndexRequest &) = delete;
    IndexRequest &operator=(const IndexRequest &) = delete;

    __forceinline IndexRequest(const std::string &prefix, IndexReader **reader, bool &opened)
        : path(attributePath(prefix)) {
        opened = static_cast<IndexService *>(service2c)->open(path.c_str(), reader) >= 0;
    }
    __forceinline ~IndexRequest() noexcept {
        // The pinned MSVC string stores up to 15 bytes inline. A heap buffer
        // comes from the string allocator and includes the null terminator.
        const auto capacity = path.capacity();
        char *buffer = &path[0];
        if (capacity >= 16)
            path.get_allocator().deallocate(buffer, capacity + 1);
    }
};

unsigned SystemAPI::fileAttributes(const char *path) {
    std::string prefix(path);
    std::string name(initialName, 0);
    auto pos = prefix.rfind('/');
    if (pos != std::string::npos) {
        name = prefix.substr(pos + 1);
        prefix = prefix.substr(0, pos + 1);
    } else if ((pos = prefix.rfind('\\')) != std::string::npos) {
        name = prefix.substr(pos + 1);
        prefix = prefix.substr(0, pos + 1);
    } else {
        prefix.assign(emptyPrefix, 0);
    }
    if (name == emptyName)
        return ~0u;
    if (service2c) {
        IndexReader *reader = nullptr;
        bool opened;
        IndexRequest(prefix, &reader, opened);
        if (opened) {
            for (int i = 0; i < reader->count(); ++i) {
                const char *key = reader->entry(0, i);
                if (key && name == key) {
                    unsigned result = 0;
                    const char *value = reader->entry(1, i);
                    if (value)
                        result = atoi(value);
                    reader->release();
                    return result;
                }
            }
            reader->release();
        }
    }
    return GetFileAttributesA(path);
}
int SystemAPI::findClose(void *handle) {
    if (!handle)
        return 0x80070057;
    auto search = static_cast<Search *>(handle);
    if (search->file) {
        FindClose(search->file);
        search->file = nullptr;
    }
    delete search;
    return 0;
}
} // namespace System
} // namespace AVS
