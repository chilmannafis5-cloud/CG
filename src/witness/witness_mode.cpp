#include "witness/witness_mode.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "core/audio.hpp"
#include "raylib.h"
#include "sim/simulation.hpp"
#include "verify/harness.hpp"
#include "witness/witness_camera.hpp"
#include "witness/witness_scene.hpp"
#include "world/proof_slice.hpp"

namespace re::witness {
namespace {

void setupCompoundRun(Simulation& sim, WitnessCamera& cam, int sw, int sh) {
    sim.beginRun();
    const Player& pl = sim.debugPlayer();
    const float gy = sim.debugGroundHeight(pl.pos.x, pl.pos.z);
    cam.setWorld(&sim.debugWorld());
    cam.setViewport(std::max(1, sw), std::max(1, sh));
    cam.setGatesClosed(sim.debugGatesClosed());
    cam.reset({static_cast<float>(pl.pos.x), gy, static_cast<float>(pl.pos.z)}, 20.0f);
}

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

void drawCenteredOverlay(int sw, int sh, const char* title, const char* hint, Color titleCol) {
    DrawRectangle(0, 0, sw, sh, {12, 16, 20, 175});
    const int tSize = 44;
    const int hSize = 18;
    DrawText(title, sw / 2 - MeasureText(title, tSize) / 2, sh / 2 - 44, tSize, titleCol);
    DrawText(hint, sw / 2 - MeasureText(hint, hSize) / 2, sh / 2 + 16, hSize,
             {216, 208, 192, 232});
}

void drawHelpOverlay(int sw, int sh) {
    const int pw = std::min(sw - 64, 520);
    const int ph = 310;
    const int px = (sw - pw) / 2;
    const int py = (sh - ph) / 2;
    DrawRectangle(px, py, pw, ph, {16, 22, 26, 230});
    DrawRectangleLines(px, py, pw, ph, {178, 160, 124, 180});
    DrawText("FIELD MANUAL", px + 24, py + 20, 22, {224, 214, 192, 240});
    const char* lines[] = {
        "WASD           Move (camera-relative)",
        "Tab / MMB      Toggle mouse look / Drag orbit yaw",
        "Z / X          Smooth yaw rotation",
        "F              Toggle enemy lock-on",
        "LMB / J        Crescent Sabre slash",
        "Q              Cast Moonlight Gu (15 essence)",
        "RMB (hold)     Guard / timed parry",
        "Space / Shift  Dodge roll (30 stamina)",
        "E              Interact (altar, merchant, pavilion, NPC)",
        "F3             Toggle telemetry HUD",
        "P / Esc        Pause / close overlay",
    };
    for (int i = 0; i < 11; ++i) {
        DrawText(lines[i], px + 24, py + 58 + i * 20, 13, {196, 206, 208, 230});
    }
    DrawText("Press H, F1, or Esc to close", px + 24, py + ph - 28, 12, {158, 168, 170, 215});
}

}  // namespace

int runWitnessInteractive(bool startAtProofSlice) {
    Simulation sim;
    WitnessScene scene;
    if (!scene.init()) return 1;

    SoundBank audio;
    audio.init();

    WitnessCamera cam;
    const int initW = std::max(1, GetScreenWidth());
    const int initH = std::max(1, GetScreenHeight());
    if (startAtProofSlice) {
        setupWitnessSlice(sim, cam, initW, initH);
    } else {
        sim.resetTitle();
        cam.setWorld(&sim.debugWorld());
        cam.setViewport(initW, initH);
        cam.setGatesClosed(sim.debugGatesClosed());
        cam.reset({static_cast<float>(SPAWN_X), sim.debugGroundHeight(SPAWN_X, SPAWN_Z),
                   static_cast<float>(SPAWN_Z)},
                  20.0f);
    }

    auto restart = [&]() {
        const int sw = std::max(1, GetScreenWidth());
        const int sh = std::max(1, GetScreenHeight());
        if (startAtProofSlice) setupWitnessSlice(sim, cam, sw, sh);
        else setupCompoundRun(sim, cam, sw, sh);
    };

    bool showTelemetry = startAtProofSlice;
    bool showHelp = false;
    bool mouseLook = false;
    bool quit = false;
    double worldTime = 0.0;
    double accumulator = 0.0;

    auto releaseCursor = [&]() {
        if (mouseLook) {
            EnableCursor();
            mouseLook = false;
        }
    };

    while (!WindowShouldClose() && !quit) {
        if (IsKeyPressed(KEY_F3)) showTelemetry = !showTelemetry;

        const int sw = GetScreenWidth();
        const int sh = GetScreenHeight();
        if (sw > 0 && sh > 0) cam.setViewport(sw, sh);

        const ScreenState st = sim.state();
        const bool confirmPressed = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
        const bool restartPressed = IsKeyPressed(KEY_R);
        const bool pausePressed = IsKeyPressed(KEY_P);
        const bool escPressed = IsKeyPressed(KEY_ESCAPE);
        const bool helpPressed = IsKeyPressed(KEY_H) || IsKeyPressed(KEY_F1);
        const bool quitKeyPressed = IsKeyPressed(KEY_Q);

        if (st == ScreenState::Title) {
            releaseCursor();
            if (confirmPressed) {
                restart();
                accumulator = 0.0;
                continue;
            }
            if (escPressed || quitKeyPressed) {
                quit = true;
                break;
            }
            const float frameDt = std::min(GetFrameTime(), 0.08f);
            worldTime += static_cast<double>(frameDt);
            sim.tickCosmetic(frameDt);
            cam.setGatesClosed(sim.debugGatesClosed());
            cam.update(frameDt,
                       {static_cast<float>(SPAWN_X), sim.debugGroundHeight(SPAWN_X, SPAWN_Z),
                        static_cast<float>(SPAWN_Z)},
                       0.08f);
        } else {
            if (helpPressed) {
                showHelp = !showHelp;
                if (showHelp) releaseCursor();
            } else if (escPressed) {
                if (showHelp) {
                    showHelp = false;
                } else if (st == ScreenState::Playing) {
                    sim.pauseGame();
                    releaseCursor();
                } else if (st == ScreenState::Paused) {
                    sim.resumeGame();
                } else {
                    quit = true;
                    break;
                }
            } else if (pausePressed && !showHelp) {
                if (st == ScreenState::Playing) {
                    sim.pauseGame();
                    releaseCursor();
                } else if (st == ScreenState::Paused) {
                    sim.resumeGame();
                }
            }

            const ScreenState curState = sim.state();
            const bool ended =
                (curState == ScreenState::Victory || curState == ScreenState::Defeat);
            const bool paused = (curState == ScreenState::Paused);

            if ((paused || ended) && quitKeyPressed && !showHelp) {
                quit = true;
                break;
            }
            if ((ended && (restartPressed || confirmPressed)) ||
                (paused && restartPressed && !showHelp)) {
                showHelp = false;
                restart();
                accumulator = 0.0;
                continue;
            }

            if (curState == ScreenState::Playing && !showHelp && IsKeyPressed(KEY_TAB)) {
                mouseLook = !mouseLook;
                if (mouseLook) DisableCursor();
                else EnableCursor();
            }

            const float frameDt = std::min(GetFrameTime(), 0.08f);
            accumulator += static_cast<double>(frameDt);

            const Vector2 md = GetMouseDelta();
            const bool mmbDrag = IsMouseButtonDown(MOUSE_BUTTON_MIDDLE);
            float mouseYawDelta = 0.0f;
            if (curState == ScreenState::Playing && !showHelp && (mouseLook || mmbDrag)) {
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
            const bool dodgePressed = IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_LEFT_SHIFT) ||
                                      IsKeyPressed(KEY_RIGHT_SHIFT);
            const bool interactPressed = IsKeyPressed(KEY_E);
            const bool guardHeld = IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
            const bool lockOnPressed = IsKeyPressed(KEY_F);

            int steps = 0;
            while (accumulator >= static_cast<double>(kStep) && steps < 5) {
                if (curState == ScreenState::Playing && !showHelp) {
                    SimCommand cmd;
                    cmd.moveDir = worldMove;
                    cmd.moveMag = mag;
                    cmd.attackPressed = (steps == 0) && attackPressed;
                    cmd.attackHeld = attackHeld;
                    cmd.castPressed = (steps == 0) && castPressed;
                    cmd.dodgePressed = (steps == 0) && dodgePressed;
                    cmd.interactPressed = (steps == 0) && interactPressed;
                    cmd.guardHeld = guardHeld;
                    cmd.toggleLockOn = (steps == 0) && lockOnPressed;
                    if (mag > 0.01f) {
                        cmd.hasAim = true;
                        cmd.aimPoint = {sim.debugPlayer().pos.x + worldMove.x * 4.0,
                                        sim.debugPlayer().pos.z + worldMove.z * 4.0};
                    }
                    sim.step(kStep, cmd);
                    const auto events = sim.drainPresentationEvents();
                    for (const PresentationEvent& ev : events) {
                        if (ev.kind == PresentationEventKind::Sfx) {
                            audio.play(ev.sfx, ev.volume, ev.pitch);
                        }
                    }
                } else {
                    sim.tickCosmetic(kStep);
                }

                cam.setGatesClosed(sim.debugGatesClosed());
                const Player& pl = sim.debugPlayer();
                const float groundY = sim.debugGroundHeight(pl.pos.x, pl.pos.z);
                const float stepMouseYaw = (steps == 0) ? mouseYawDelta : 0.0f;
                const bool autoFollow =
                    (curState == ScreenState::Playing && !showHelp && !mouseLook && !mmbDrag);
                const Vector3 moveVel{pl.vel.x, 0.0f, pl.vel.y};
                cam.update(kStep,
                           {static_cast<float>(pl.pos.x), groundY, static_cast<float>(pl.pos.z)},
                           yawAxis, false, {0.0f, 0.0f, 0.0f}, stepMouseYaw, autoFollow, moveVel);

                worldTime += static_cast<double>(kStep);
                accumulator -= static_cast<double>(kStep);
                ++steps;
            }
            if (accumulator > static_cast<double>(kStep) * 5.0) accumulator = 0.0;
        }

        BeginDrawing();
        scene.render(cam, sim, worldTime, true);
        const ScreenState drawState = sim.state();
        if (drawState == ScreenState::Playing || drawState == ScreenState::Paused) {
            scene.renderMinimalHud(cam, sim, sw, sh, showTelemetry);
        }
        if (drawState == ScreenState::Title) {
            drawCenteredOverlay(sw, sh, "REVEREND ENGINE",
                                "Press Enter to Begin  |  Esc / Q to Quit",
                                {216, 196, 148, 240});
        } else if (drawState == ScreenState::Paused) {
            drawCenteredOverlay(sw, sh, "PAUSED", "Esc / P Resume  |  R Restart  |  Q Quit",
                                {218, 210, 194, 240});
        } else if (drawState == ScreenState::Victory) {
            drawCenteredOverlay(sw, sh, "APERTURE REFINED",
                                "Press R or Enter to Restart  |  Q Quit",
                                {198, 174, 122, 240});
        } else if (drawState == ScreenState::Defeat) {
            drawCenteredOverlay(sw, sh, "DEFEATED", "Press R or Enter to Rise  |  Q Quit",
                                {186, 68, 56, 240});
        }
        if (showHelp) drawHelpOverlay(sw, sh);
        EndDrawing();
    }

    releaseCursor();
    audio.shutdown();
    scene.shutdown();
    return 0;
}

}  // namespace re::witness
