#pragma once
namespace AVS {
namespace Liquid {
struct SolverSettings {
    float iterationScale, velocityLimit;
};
extern SolverSettings solver;
} // namespace Liquid
} // namespace AVS
