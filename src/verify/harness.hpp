#pragma once

#include <string>

#include "sim/simulation.hpp"

namespace re::witness {
class WitnessCamera;
class WitnessScene;
}  // namespace re::witness

inline constexpr float kStep = 1.0f / 60.0f;

// ---------------------------------------------------------------------------
// Shared harness helpers used by smoke, capture, soak, and probes.
// ---------------------------------------------------------------------------

struct SimScript {
    re::Simulation& sim;
    void step(const re::SimCommand& cmd);
    void idle(int frames);
    void beginRun();
};

struct Checker {
    int pass = 0;
    int fail = 0;
    void check(bool ok, const std::string& what);
};

void renderWitnessSmokeFrame(re::witness::WitnessScene& scene, re::witness::WitnessCamera& cam,
                             const re::Simulation& sim, double worldTime);
