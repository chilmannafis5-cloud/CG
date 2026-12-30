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

void setupCompoundRun(Simulation& sim, WitnessCamera& cam, int sw, int sh,
                      const CharacterIdentity& id) {
    sim.beginRunWithCharacter(id);
    const Player& pl = sim.debugPlayer();
    const float gy = sim.debugGroundHeight(pl.pos.x, pl.pos.z);
    cam.setWorld(&sim.debugWorld());
    cam.setViewport(std::max(1, sw), std::max(1, sh));
    cam.setGatesClosed(sim.debugGatesClosed());
    cam.reset({static_cast<float>(pl.pos.x), gy, static_cast<float>(pl.pos.z)}, 30.0f);
}

void drawCenteredOverlay(const WitnessScene& scene, int sw, int sh,
                         const char* title, const char* hint, Color titleCol,
                         const char* subHint = nullptr) {
    DrawRectangle(0, 0, sw, sh, {12, 16, 20, 178});
    const float tSize = 44.0f;
    const float hSize = 18.0f;
    scene.drawUiText(title, (static_cast<float>(sw) - scene.measureUiText(title, tSize, true)) * 0.5f,
                     static_cast<float>(sh) * 0.5f - 54.0f, tSize, titleCol, true);
    scene.drawUiText(hint, (static_cast<float>(sw) - scene.measureUiText(hint, hSize, false)) * 0.5f,
                     static_cast<float>(sh) * 0.5f + 12.0f, hSize, {220, 212, 198, 236}, false);
    if (subHint != nullptr) {
        const float sSize = 15.0f;
        scene.drawUiText(
            subHint, (static_cast<float>(sw) - scene.measureUiText(subHint, sSize, false)) * 0.5f,
            static_cast<float>(sh) * 0.5f + 42.0f, sSize, {182, 194, 196, 224}, false);
    }
}

void drawHelpOverlay(const WitnessScene& scene, int sw, int sh) {
    const int pw = std::min(sw - 64, 520);
    const int ph = 318;
    const int px = (sw - pw) / 2;
    const int py = (sh - ph) / 2;
    DrawRectangle(px, py, pw, ph, {16, 21, 25, 234});
    DrawRectangleLines(px, py, pw, ph, {178, 160, 124, 185});
    scene.drawUiText("FIELD MANUAL", static_cast<float>(px + 24), static_cast<float>(py + 18),
                     22.0f, {226, 218, 200, 244}, true);
    const char* lines[] = {
        "WASD           Move (camera-relative)",
        "Mouse          Orbit camera (yaw & pitch; Tab frees cursor)",
        "Scroll Wheel   Zoom camera in / out",
        "Arrows / Z X   Keyboard camera orbit",
        "F              Toggle enemy lock-on",
        "LMB / J        Crescent Sabre slash",
        "Q              Cast Moonlight Gu (15 essence)",
        "RMB (hold)     Guard / timed parry",
        "Space / Shift  Dodge roll (30 stamina)",
        "E              Interact (altar, merchant, pavilion, NPC)",
        "F3 / F4        Toggle telemetry HUD / post-FX mode",
        "P / Esc        Pause / close overlay",
    };
    for (int i = 0; i < 12; ++i) {
        scene.drawUiText(lines[i], static_cast<float>(px + 24),
                         static_cast<float>(py + 56 + i * 20), 14.0f,
                         {200, 210, 212, 234}, false);
    }
    scene.drawUiText("Press H, F1, or Esc to close", static_cast<float>(px + 24),
                     static_cast<float>(py + ph - 28), 12.5f, {164, 174, 178, 218}, false);
}

}  // namespace

int runWitnessInteractive() {
    Simulation sim;
    WitnessScene scene;
    if (!scene.init()) return 1;

    SoundBank audio;
    audio.init();

    uint32_t charRollCounter = 0u;
    CharacterIdentity activeChar = CharacterIdentity{"Lin Shen", AptitudeGrade::C, 50, BASE_WORLD_SEED};

    WitnessCamera cam;
    const int initW = std::max(1, GetScreenWidth());
    const int initH = std::max(1, GetScreenHeight());
    sim.resetTitle();
    cam.setWorld(&sim.debugWorld());
    cam.setViewport(initW, initH);
    cam.setGatesClosed(sim.debugGatesClosed());
    cam.reset({static_cast<float>(SPAWN_X), sim.debugGroundHeight(SPAWN_X, SPAWN_Z),
               static_cast<float>(SPAWN_Z)},
              30.0f);

    auto restart = [&]() {
        const int sw = std::max(1, GetScreenWidth());
        const int sh = std::max(1, GetScreenHeight());
        setupCompoundRun(sim, cam, sw, sh, activeChar);
    };

    bool showTelemetry = false;
    bool showHelp = false;
    bool mouseLook = false;
    bool quit = false;
    double worldTime = 0.0;
    double accumulator = 0.0;
    float pendingMouseDx = 0.0f;
    float pendingMouseDy = 0.0f;
    float pendingWheel = 0.0f;

    auto releaseCursor = [&]() {
        if (mouseLook) {
            EnableCursor();
            mouseLook = false;
        }
    };
    auto lockCursor = [&]() {
        if (!mouseLook) {
            DisableCursor();
            mouseLook = true;
        }
    };

    while (!WindowShouldClose() && !quit) {
        if (IsKeyPressed(KEY_F3)) showTelemetry = !showTelemetry;
        if (IsKeyPressed(KEY_F4)) scene.togglePostMode();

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
            if (IsKeyPressed(KEY_N)) {
                ++charRollCounter;
                activeChar = rollCharacterIdentity(BASE_WORLD_SEED + charRollCounter * 9973u);
            }
            if (confirmPressed) {
                restart();
                lockCursor();
                pendingMouseDx = 0.0f;
                pendingMouseDy = 0.0f;
                pendingWheel = 0.0f;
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
                else if (st == ScreenState::Playing) lockCursor();
            } else if (escPressed) {
                if (showHelp) {
                    showHelp = false;
                    if (st == ScreenState::Playing) lockCursor();
                } else if (st == ScreenState::Playing) {
                    sim.pauseGame();
                    releaseCursor();
                } else if (st == ScreenState::Paused) {
                    sim.resumeGame();
                    lockCursor();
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
                    lockCursor();
                }
            }

            const ScreenState curState = sim.state();
            const bool ended =
                (curState == ScreenState::Victory || curState == ScreenState::Defeat);
            const bool paused = (curState == ScreenState::Paused);
            if (ended) releaseCursor();

            if ((paused || ended) && quitKeyPressed && !showHelp) {
                quit = true;
                break;
            }
            if ((ended && (restartPressed || confirmPressed)) ||
                (paused && restartPressed && !showHelp)) {
                showHelp = false;
                restart();
                lockCursor();
                pendingMouseDx = 0.0f;
                pendingMouseDy = 0.0f;
                pendingWheel = 0.0f;
                accumulator = 0.0;
                continue;
            }

            if (curState == ScreenState::Playing && !showHelp && IsKeyPressed(KEY_TAB)) {
                if (mouseLook) releaseCursor();
                else lockCursor();
            }

            const float frameDt = std::min(GetFrameTime(), 0.08f);
            accumulator += static_cast<double>(frameDt);

            if (curState == ScreenState::Playing && !showHelp) {
                const Vector2 md = GetMouseDelta();
                if (mouseLook || IsMouseButtonDown(MOUSE_BUTTON_MIDDLE)) {
                    pendingMouseDx += -md.x * 0.22f;
                    pendingMouseDy += md.y * 0.16f;
                }
                pendingWheel += GetMouseWheelMove();
            } else {
                pendingMouseDx = 0.0f;
                pendingMouseDy = 0.0f;
                pendingWheel = 0.0f;
            }

            const float moveX = (IsKeyDown(KEY_D) ? 1.0f : 0.0f) - (IsKeyDown(KEY_A) ? 1.0f : 0.0f);
            const float moveY = (IsKeyDown(KEY_W) ? 1.0f : 0.0f) - (IsKeyDown(KEY_S) ? 1.0f : 0.0f);
            const float keyYawAxis =
                ((IsKeyDown(KEY_X) || IsKeyDown(KEY_RIGHT)) ? 1.0f : 0.0f) -
                ((IsKeyDown(KEY_Z) || IsKeyDown(KEY_LEFT)) ? 1.0f : 0.0f);
            const float keyPitchAxis =
                (IsKeyDown(KEY_DOWN) ? 1.0f : 0.0f) - (IsKeyDown(KEY_UP) ? 1.0f : 0.0f);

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
                InteractiveCameraInput camIn;
                camIn.enabled = (curState == ScreenState::Playing && !showHelp);
                if (steps == 0) {
                    camIn.mouseYawDeltaDeg = pendingMouseDx;
                    camIn.mousePitchDeltaDeg = pendingMouseDy;
                    camIn.zoomDelta = pendingWheel;
                    pendingMouseDx = 0.0f;
                    pendingMouseDy = 0.0f;
                    pendingWheel = 0.0f;
                }
                if (camIn.enabled) {
                    camIn.keyYawAxis = keyYawAxis;
                    camIn.keyPitchAxis = keyPitchAxis;
                    if (sim.debugHasLockOn()) {
                        const D2 lp = sim.debugLockOnPos();
                        camIn.hasLockTarget = true;
                        camIn.lockTargetPos = {static_cast<float>(lp.x),
                                               sim.debugGroundHeight(lp.x, lp.z),
                                               static_cast<float>(lp.z)};
                    }
                }
                cam.updateInteractive(kStep,
                                      {static_cast<float>(pl.pos.x), groundY,
                                       static_cast<float>(pl.pos.z)},
                                      camIn);

                worldTime += static_cast<double>(kStep);
                accumulator -= static_cast<double>(kStep);
                ++steps;
            }
            if (accumulator > static_cast<double>(kStep) * 5.0) accumulator = 0.0;
        }

        BeginDrawing();
        scene.renderWithPostFX(cam, sim, worldTime, sw, sh, true);
        const ScreenState drawState = sim.state();
        if (drawState == ScreenState::Playing || drawState == ScreenState::Paused) {
            scene.renderMinimalHud(cam, sim, sw, sh, showTelemetry);
        }
        if (drawState == ScreenState::Title) {
            char charBuf[128];
            std::snprintf(charBuf, sizeof(charBuf),
                          "Vessel: %s  |  Innate Aptitude: Grade %s (%d%%)",
                          activeChar.name.c_str(), aptitudeGradeName(activeChar.aptitude),
                          activeChar.aperturePct);
            drawCenteredOverlay(scene, sw, sh, "REVEREND ENGINE",
                                "Press Enter to Begin  |  N Roll Vessel  |  Esc / Q Quit",
                                {220, 200, 152, 242}, charBuf);
        } else if (drawState == ScreenState::Paused) {
            drawCenteredOverlay(scene, sw, sh, "PAUSED",
                                "Esc / P Resume  |  R Restart  |  Q Quit",
                                {222, 214, 198, 242});
        } else if (drawState == ScreenState::Victory) {
            drawCenteredOverlay(scene, sw, sh, "APERTURE REFINED",
                                "Press R or Enter to Restart  |  Q Quit",
                                {204, 180, 126, 242});
        } else if (drawState == ScreenState::Defeat) {
            drawCenteredOverlay(scene, sw, sh, "DEFEATED",
                                "Press R or Enter to Rise  |  Q Quit",
                                {192, 74, 62, 242});
        }
        if (showHelp) drawHelpOverlay(scene, sw, sh);
        EndDrawing();
    }

    releaseCursor();
    audio.shutdown();
    scene.shutdown();
    return 0;
}

}  // namespace re::witness
