#include "verify/harness.hpp"

#include <cstdio>

#include "raylib.h"

void Script::step(const re::InputFrame& f) { game.update(kStep, f); }

void Script::idle(int frames, re::V2 mouse) {
    re::InputFrame f;
    f.mouse = mouse;
    for (int i = 0; i < frames; ++i) game.update(kStep, f);
}

void Script::beginRun(re::V2 mouse) {
    re::InputFrame f;
    f.mouse = mouse;
    f.confirmPressed = true;
    step(f);
}

void Checker::check(bool ok, const std::string& what) {
    std::printf("[%s] %s\n", ok ? "PASS" : "FAIL", what.c_str());
    std::fflush(stdout);
    if (ok) ++pass;
    else ++fail;
}

void renderSmokeFrame(re::Game& game) {
    game.setViewport(1280.0f, 720.0f);
    BeginDrawing();
    game.render();
    EndDrawing();
}
