#include <string>
#include <cstdlib>
constexpr char initialName[] = "";
constexpr char emptyPrefix[] = "";
constexpr char emptyName[] = "";
struct IndexReader { constexpr int count(){return 0;} constexpr const char* entry(int,int){return nullptr;} constexpr void release(){} };
struct IndexRequest { constexpr IndexRequest(const std::string&, IndexReader**,bool& opened){ opened=false; } };
struct SystemAPI {
    const void* service2c = nullptr;
    static constexpr unsigned GetFileAttributesA(const char*) { return 0x20u; }
    constexpr unsigned fileAttributes(const char*);
};
constexpr unsigned SystemAPI::fileAttributes(const char *path) {
    if (!path)
        return ~0u;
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
static_assert(SystemAPI{}.fileAttributes(nullptr)==~0u);
static_assert(SystemAPI{}.fileAttributes("")==~0u);
static_assert(SystemAPI{}.fileAttributes("plain")==~0u);
static_assert(SystemAPI{}.fileAttributes("dir/file")==0x20u);
static_assert(SystemAPI{}.fileAttributes("dir\\file")==0x20u);