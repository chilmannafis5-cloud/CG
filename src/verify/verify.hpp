#pragma once

#include <string>

#include "game/game.hpp"

// ---------------------------------------------------------------------------
// Verification harness entry points (moved out of src/main.cpp in Phase 1.5).
// ---------------------------------------------------------------------------

int runSmoke(re::Game& game);
int runCapture(re::Game& game, const std::string& dir);
int runSoak(int days);
int runProbeCameraIndependence();
int runProofSliceTest();
int runProbeWitness();
