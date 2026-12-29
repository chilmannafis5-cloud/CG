#pragma once

#include <string>

#include "game/game.hpp"

inline constexpr float kStep = 1.0f / 60.0f;

// ---------------------------------------------------------------------------
// Shared harness helpers used by smoke, capture and soak.
// ---------------------------------------------------------------------------

struct Script {
    re::Game& game;
    void step(const re::InputFrame& f);
    void idle(int frames, re::V2 mouse = {640.0f, 360.0f});
    void beginRun(re::V2 mouse = {820.0f, 360.0f});
};

struct Checker {
    int pass = 0;
    int fail = 0;
    void check(bool ok, const std::string& what);
};

void renderSmokeFrame(re::Game& game);
