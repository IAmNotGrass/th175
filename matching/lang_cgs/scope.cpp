#define AVS_INTERFACES_ONLY
#include "avs_abi.hpp"
#include <map>
#include <string>
#include <vector>

namespace AVS {
namespace CGS {
#include "records.hpp"
struct Identifier {
    std::string name;
    int kind;
    const IdentifierData *source;
    IdentifierData data;
    unsigned scope;
};
using Identifiers = std::map<std::string, Identifier>;
class ScopedIdentifier {
  public:
    Identifiers identifiers;
    ScopedIdentifier *previous, *next;
    unsigned scope;
    virtual ~ScopedIdentifier();
};
static_assert(sizeof(ScopedIdentifier) == 0x18, "x86 scope");
static_assert(sizeof(Identifier) == 0x138, "x86 mapped value");
} // namespace CGS
} // namespace AVS

// Preserve the out-of-line map operations emitted by the x86 build.
using Table = AVS::CGS::Identifiers;
template __declspec(noinline) Table::_Mybase::~_Tree();
// Only MSVC accepts explicit instantiation of the implicit pair destructor.
#if defined(_MSC_VER) && !defined(__clang__)
template __declspec(noinline) Table::value_type::~pair();
#endif
template __declspec(noinline) bool std::less<std::string>::operator()(const std::string &, const std::string &) const;
template __declspec(noinline) AVS::CGS::Identifier &Table::operator[](std::string &&);

namespace AVS {
namespace CGS {
ScopedIdentifier::~ScopedIdentifier() {
    auto before = previous, after = next;
    if (before)
        before->next = after;
    if (after)
        after->previous = before;
}
} // namespace CGS
} // namespace AVS

namespace AVS {
namespace CGS {
struct NativeEntry {
    std::string name;
    int index, flags;
};
} // namespace CGS
} // namespace AVS
template __declspec(noinline) std::string std::operator+(std::string &&, const char *const);

// Retain the native template through a C++ call so LTCG selects its internal ABI.
namespace AVS {
namespace CGS {
std::string appendSuffixProbe(std::string &&prefix, const char *suffix) {
    return std::move(prefix) + suffix;
}
} // namespace CGS
} // namespace AVS

// Keep the compiler's individual vector growth and cleanup paths visible to LTCG.
using namespace AVS::CGS;
template __declspec(noinline) void std::_Default_allocator_traits<std::allocator<NativeEntry>>::construct(
    std::allocator<NativeEntry> &, NativeEntry *const, const NativeEntry &);
template __declspec(noinline) void
std::_Destroy_range<std::allocator<std::string>>(std::string *, std::string *const, std::allocator<std::string> &) noexcept;
template __declspec(noinline) void
std::_Destroy_range<std::allocator<NativeEntry>>(NativeEntry *, NativeEntry *const, std::allocator<NativeEntry> &) noexcept;
template __declspec(noinline) std::string *std::vector<std::string>::_Emplace_reallocate(std::string *const, std::string &&);
template __declspec(noinline) Binding *std::vector<Binding>::_Emplace_reallocate(Binding *const, const Binding &);
template __declspec(noinline) Record *std::vector<Record>::_Emplace_reallocate(Record *const, const Record &);
template __declspec(noinline) Label *std::vector<Label>::_Emplace_reallocate(Label *const, const Label &);
template __declspec(noinline) Instruction *std::vector<Instruction>::_Emplace_reallocate(Instruction *const, const Instruction &);
template __declspec(noinline) NativeEntry *std::vector<NativeEntry>::_Emplace_reallocate(NativeEntry *const, const NativeEntry &);

// Keep the two native string entries available to the other compiler paths.
template __declspec(noinline) std::string &std::string::assign(const char *const, std::string::size_type);
template std::string::~basic_string();

namespace AVS {
namespace CGS {
void *allocateStringStorage(unsigned bytes) {
    return std::_Allocate<8>(bytes);
}
} // namespace CGS
} // namespace AVS

// VM::slot4 stores each program record with the value retained from its resolver.
using Resolved = std::pair<AVS::CGS::Record *, IUnknown *>;
static_assert(sizeof(Resolved) == 8, "resolved binding stride");
template __declspec(noinline) Resolved *std::vector<Resolved>::_Emplace_reallocate(Resolved *const, const Resolved &);
// The VM::slot4 unwind at 0x18280 releases the same 8-byte pair vector.
template __declspec(noinline) void std::vector<Resolved>::_Tidy() noexcept;
