// Ordinary non-LTCG storage unit. Replace matching/regex/support.cpp for
// independent linking; do not link a second definition of these globals.
struct Allocator;
struct Registry;
struct Logger;

namespace AVS {
namespace Regex {
struct ScriptService;
class RegexAPI;
ScriptService *g_squirrel;
RegexAPI *g_regex;
Registry *registry;
} // namespace Regex
} // namespace AVS

Allocator *allocator;

namespace AVS {
namespace Regex {
Logger *logger;
} // namespace Regex
} // namespace AVS

// The fixed MSVC STL / static CRT supplies locale::id and _Facetptr
// statics. Keep them in their native units and retain them through references.
