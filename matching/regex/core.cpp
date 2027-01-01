#define AVS_INTERFACES_ONLY
#include "avs_abi.hpp"
#include "api.hpp"
#include <regex>

#ifdef AVS_REGEX_LINK
// Share this translation unit for the class hierarchy and standard library RTTI.
#include <intrin.h>
#include "model.cpp"
#else
#include "allocation.hpp"
#endif

namespace AVS {
namespace Regex {
bool RegexAPI::match(const char *text, const char *pattern) {
    std::string source(text);
    std::regex expression(pattern);
    std::smatch result;
    return std::regex_match(source, result, expression);
}
bool RegexAPI::search(const char *text, const char *pattern) {
    std::string source(text);
    std::regex expression(pattern);
    std::smatch result;
    return std::regex_search(source, result, expression);
}
} // namespace Regex
} // namespace AVS
