#include "witness/witness_mode.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "raylib.h"
#include "sim/simulation.hpp"
#include "verify/harness.hpp"
#include "witness/witness_camera.hpp"
#include "witness/witness_scene.hpp"
#include "world/proof_slice.hpp"

namespace re::witness {

int runWitnessInteractive() {
    Simulation sim;
    sim.beginRun();
    // Place the slice at Dusk with lower-terrace villagers walking into ProofHall,
    // player just inside the South Gate facing ProofHall, and 1 hound outside the gate.
    sim.debugClearEnemies();
    sim.debugSetClock(17.5f);
    sim.debugFastForwardVillage(90.0f);
    sim.debugTeleportPlayer(0.0, 108.0);
    sim.debugSpawnEnemyAt(0.0, 118.0, 1);

    WitnessScene scene;
    if (!scene.init()) return 1;

    WitnessCamera cam;
    const Player& pl0 = sim.debugPlayer();
    cam.setViewport(GetScreenWidth(), GetScreenHeight());
    cam.setGatesClosed(sim.debugGatesClosed());
    cam.reset({static_cast<float>(pl0.pos.x), kTerraceY, static_cast<float>(pl0.pos.z)}, 38.0f);

    bool showTelemetry = true;
    double worldTime = 0.0;
    double accumulator = 0.0;

    while (!WindowShouldClose()) {
        if (IsKeyPressed(KEY_ESCAPE)) break;
        if (IsKeyPressed(KEY_F3)) showTelemetry = !showTelemetry;

        const int sw = GetScreenWidth();
        const int sh = GetScreenHeight();
        if (sw > 0 && sh > 0) cam.setViewport(sw, sh);

        const float frameDt = std::min(GetFrameTime(), 0.08f);
        accumulator += static_cast<double>(frameDt);

        const float moveX = (IsKeyDown(KEY_D) ? 1.0f : 0.0f) - (IsKeyDown(KEY_A) ? 1.0f : 0.0f);
        const float moveY = (IsKeyDown(KEY_W) ? 1.0f : 0.0f) - (IsKeyDown(KEY_S) ? 1.0f : 0.0f);
        const float yawAxis = (IsKeyDown(KEY_X) ? 1.0f : 0.0f) - (IsKeyDown(KEY_Z) ? 1.0f : 0.0f);

        const Vector3 fwd = cam.forwardXZ();
        const Vector3 right = cam.rightXZ();
        D2 worldMove{
            static_cast<double>(fwd.x * moveY + right.x * moveX),
            static_cast<double>(fwd.z * moveY + right.z * moveX),
        };
        const float mag = std::min(1.0f, static_cast<float>(dlen(worldMove)));
        if (mag > 0.01f) {
            worldMove = dnormalized(worldMove, {0.0, 0.0});
        }

        const bool attackPressed = IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsKeyPressed(KEY_J);
        const bool attackHeld = IsMouseButtonDown(MOUSE_BUTTON_LEFT) || IsKeyDown(KEY_J);
        const bool castPressed = IsKeyPressed(KEY_Q);
        const bool dodgePressed =
            IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_LEFT_SHIFT) || IsKeyPressed(KEY_RIGHT_SHIFT);
        const bool interactPressed = IsKeyPressed(KEY_E);
        const bool guardHeld = IsMouseButtonDown(MOUSE_BUTTON_RIGHT);

        int steps = 0;
        while (accumulator >= static_cast<double>(kStep) && steps < 5) {
            SimCommand cmd;
            cmd.moveDir = worldMove;
            cmd.moveMag = mag;
            cmd.attackPressed = (steps == 0) && attackPressed;
            cmd.attackHeld = attackHeld;
            cmd.castPressed = (steps == 0) && castPressed;
            cmd.dodgePressed = (steps == 0) && dodgePressed;
            cmd.interactPressed = (steps == 0) && interactPressed;
            cmd.guardHeld = guardHeld;
            if (mag > 0.01f) {
                cmd.hasAim = true;
                cmd.aimPoint = {sim.debugPlayer().pos.x + worldMove.x * 4.0,
                                sim.debugPlayer().pos.z + worldMove.z * 4.0};
            }
            sim.step(kStep, cmd);
            (void)sim.drainPresentationEvents();

            cam.setGatesClosed(sim.debugGatesClosed());
            const Player& pl = sim.debugPlayer();
            const float groundY = sim.debugGroundHeight(pl.pos.x, pl.pos.z);
            cam.update(kStep, {static_cast<float>(pl.pos.x), groundY, static_cast<float>(pl.pos.z)},
                       yawAxis);

            worldTime += static_cast<double>(kStep);
            accumulator -= static_cast<double>(kStep);
            ++steps;
        }
        if (accumulator > static_cast<double>(kStep) * 5.0) accumulator = 0.0;

        BeginDrawing();
        scene.render(cam, sim, worldTime, true);
        scene.renderMinimalHud(cam, sim, sw, sh, showTelemetry);
        EndDrawing();
    }

    scene.shutdown();
    return 0;
}

}  // namespace re::witness
