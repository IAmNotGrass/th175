struct Allocator;
struct Logger;
struct Registry;
Allocator *allocator;
namespace AVS {
namespace Regex {
class RegexAPI;
struct ScriptService;
ScriptService *g_squirrel;
RegexAPI *g_regex;
Registry *registry;
Logger *logger;
}
}
