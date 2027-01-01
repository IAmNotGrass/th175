#include "ranges.hpp"
#include <algorithm>
#include <iterator>
#include <memory>

namespace AVS {
namespace VSpace {

int entityDistance(Entity **begin, Entity **end) {
    return std::distance(begin, end);
}

void uninitializedCopyEntities(Entity **begin, Entity **end, Entity **out) {
    std::uninitialized_copy(begin, end, out);
}

void copyContacts(Entity **begin, Entity **end, Entity **out) {
    std::copy(begin, end, out);
}
} // namespace VSpace
} // namespace AVS
