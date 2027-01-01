#include "interfaces.hpp"
namespace AVS { namespace Random {

GeneratorStd::GeneratorStd() {
    references = 1;
    state = 1;
}

} } // namespace AVS::Random
