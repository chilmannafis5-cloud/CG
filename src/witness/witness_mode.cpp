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
namespace {

void setupWitnessSlice(Simulation& sim, WitnessCamera& cam, int sw, int sh) {
    sim.beginRun();
    // Place the slice at Dusk with lower-terrace villagers walking into ProofHall,
    // player just inside the South Gate facing ProofHall, and 1 hound outside the gate.
    sim.debugClearEnemies();
    sim.debugSetClock(17.5f);
    sim.debugFastForwardVillage(90.0f);
    sim.debugTeleportPlayer(0.0, 108.0);
    sim.debugSpawnEnemyAt(0.0, 118.0, 1);

    const Player& pl0 = sim.debugPlayer();
    cam.setWorld(&sim.debugWorld());
    cam.setViewport(std::max(1, sw), std::max(1, sh));
    cam.setGatesClosed(sim.debugGatesClosed());
    cam.reset({static_cast<float>(pl0.pos.x), kTerraceY, static_cast<float>(pl0.pos.z)}, 38.0f);
}

}  // namespace

int runWitnessInteractive() {
    Simulation sim;
    WitnessScene scene;
    if (!scene.init()) return 1;

    WitnessCamera cam;
    setupWitnessSlice(sim, cam, GetScreenWidth(), GetScreenHeight());

    bool showTelemetry = true;
    bool mouseLook = false;
    double worldTime = 0.0;
    double accumulator = 0.0;

    while (!WindowShouldClose()) {
        if (IsKeyPressed(KEY_ESCAPE)) break;
        if (IsKeyPressed(KEY_F3)) showTelemetry = !showTelemetry;
        if (IsKeyPressed(KEY_TAB)) {
            mouseLook = !mouseLook;
            if (mouseLook) DisableCursor();
            else EnableCursor();
        }

        const int sw = GetScreenWidth();
        const int sh = GetScreenHeight();
        if (sw > 0 && sh > 0) cam.setViewport(sw, sh);

        const bool defeated = (sim.state() == ScreenState::Defeat);
        const bool victory = (sim.state() == ScreenState::Victory);
        const bool ended = defeated || victory;
        if (ended && (IsKeyPressed(KEY_R) || IsKeyPressed(KEY_ENTER))) {
            setupWitnessSlice(sim, cam, sw, sh);
            accumulator = 0.0;
            continue;
        }

        const float frameDt = std::min(GetFrameTime(), 0.08f);
        accumulator += static_cast<double>(frameDt);

        const Vector2 md = GetMouseDelta();
        const bool mmbDrag = IsMouseButtonDown(MOUSE_BUTTON_MIDDLE);
        float mouseYawDelta = 0.0f;
        if (mouseLook || mmbDrag) {
            mouseYawDelta = -md.x * 0.16f;
        }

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
            if (!ended) {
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
            }

            cam.setGatesClosed(sim.debugGatesClosed());
            const Player& pl = sim.debugPlayer();
            const float groundY = sim.debugGroundHeight(pl.pos.x, pl.pos.z);
            const float stepMouseYaw = (steps == 0) ? mouseYawDelta : 0.0f;
            const bool autoFollow = (!mouseLook && !mmbDrag && !ended);
            const Vector3 moveVel{pl.vel.x, 0.0f, pl.vel.y};
            cam.update(kStep, {static_cast<float>(pl.pos.x), groundY, static_cast<float>(pl.pos.z)},
                       yawAxis, false, {0.0f, 0.0f, 0.0f}, stepMouseYaw, autoFollow, moveVel);

            worldTime += static_cast<double>(kStep);
            accumulator -= static_cast<double>(kStep);
            ++steps;
        }
        if (accumulator > static_cast<double>(kStep) * 5.0) accumulator = 0.0;

        BeginDrawing();
        scene.render(cam, sim, worldTime, true);
        scene.renderMinimalHud(cam, sim, sw, sh, showTelemetry);
        if (sim.state() == ScreenState::Defeat || sim.state() == ScreenState::Victory) {
            DrawRectangle(0, 0, sw, sh, {12, 14, 16, 165});
            const bool isWin = (sim.state() == ScreenState::Victory);
            const char* title = isWin ? "APERTURE REFINED" : "DEFEATED";
            const char* hint = isWin ? "Press R or Enter to Restart" : "Press R or Enter to Rise";
            const Color tCol = isWin ? Color{198, 174, 122, 240} : Color{186, 68, 56, 240};
            const int tSize = 44;
            const int hSize = 18;
            DrawText(title, sw / 2 - MeasureText(title, tSize) / 2, sh / 2 - 42, tSize, tCol);
            DrawText(hint, sw / 2 - MeasureText(hint, hSize) / 2, sh / 2 + 16, hSize,
                     {216, 208, 192, 230});
        }
        EndDrawing();
    }

    if (mouseLook) EnableCursor();
    scene.shutdown();
    return 0;
}

}  // namespace re::witness
