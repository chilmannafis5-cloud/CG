#include "verify/harness.hpp"

#include <cstdio>

#include "raylib.h"
#include "witness/witness_camera.hpp"
#include "witness/witness_scene.hpp"

void SimScript::step(const re::SimCommand& cmd) {
    sim.step(kStep, cmd);
    (void)sim.drainPresentationEvents();
}

void SimScript::idle(int frames) {
    const re::SimCommand empty{};
    for (int i = 0; i < frames; ++i) step(empty);
}

void SimScript::beginRun() {
    sim.beginRun();
    (void)sim.drainPresentationEvents();
}

void Checker::check(bool ok, const std::string& what) {
    std::printf("[%s] %s\n", ok ? "PASS" : "FAIL", what.c_str());
    std::fflush(stdout);
    if (ok) ++pass;
    else ++fail;
}

void renderWitnessSmokeFrame(re::witness::WitnessScene& scene, re::witness::WitnessCamera& cam,
                             const re::Simulation& sim, double worldTime) {
    cam.setViewport(1280, 720);
    cam.setGatesClosed(sim.debugGatesClosed());
    BeginDrawing();
    scene.render(cam, sim, worldTime, true);
    scene.renderMinimalHud(cam, sim, 1280, 720, false);
    EndDrawing();
}
