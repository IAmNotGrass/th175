#define AVS_DECLARE_DELETE_ONLY
#define AVS_MESSAGES_HEADER "constants.hpp"
#include "avs_abi.hpp"

const Labels labels = {
    "Unknown exception",
    "bad allocation",
#define LIQUID_TEXT(name, value) value,
#define LIQUID_ID(name, ...) __VA_ARGS__,
#define LIQUID_PARAMETERS 14.f, .03f, 1.5f, 20.f, 1.4f, 1.4f, .25f, 1.1f,
#include "values.hpp"
#undef LIQUID_TEXT
#undef LIQUID_ID
#undef LIQUID_PARAMETERS
};

namespace AVS {
namespace Liquid {
extern const float interactionRadius = 14.f;
}
} // namespace AVS
