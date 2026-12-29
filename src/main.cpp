// Reverend Engine - entry point.
//
// Four ways to run:
//   reverend_engine                     interactive game (audio on)
//   reverend_engine --smoke             headless deterministic verification
//   reverend_engine --capture <dir>     scripted verification screenshots
//   reverend_engine --soak [days]       headless multi-day soak (default 15)
//
// The interactive loop feeds raylib input into a fixed 60 Hz simulation step.
// Pressed/edge events are accumulated across frames and consumed by the first
// simulation step, so quick clicks are never lost on high-refresh displays.
//
// The smoke / capture / soak verification harness lives under src/verify/.

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "game/game.hpp"
#include "raylib.h"
#include "rlgl.h"
#include "verify/verify.hpp"
#include "verify/harness.hpp"
#include "witness/witness_mode.hpp"

namespace {

using re::InputFrame;
using re::V2;

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------

struct PendingEdges {
    bool attack = false;
    bool cast = false;
    bool dodge = false;
    bool interact = false;
    bool toggleCamera = false;
    bool rmb = false;
    bool confirm = false;
    bool pause = false;
    bool escape = false;
    bool restart = false;
    bool help = false;
    bool quit = false;
    float wheel = 0.0f;
    V2 mouseDelta{0.0f, 0.0f};
};

InputFrame sampleBaseInput(bool hideCursor) {
    InputFrame f;
    const Vector2 m = GetMousePosition();
    f.mouse = {m.x, m.y};
    if (hideCursor) {
        f.mouse = {static_cast<float>(GetScreenWidth()) * 0.5f, static_cast<float>(GetScreenHeight()) * 0.5f};
    }
    f.moveX = (IsKeyDown(KEY_D) ? 1.0f : 0.0f) - (IsKeyDown(KEY_A) ? 1.0f : 0.0f);
    f.moveY = (IsKeyDown(KEY_W) ? 1.0f : 0.0f) - (IsKeyDown(KEY_S) ? 1.0f : 0.0f);
    f.rotateAxis = (IsKeyDown(KEY_X) ? 1.0f : 0.0f) - (IsKeyDown(KEY_Z) ? 1.0f : 0.0f);
    f.attackHeld = IsMouseButtonDown(MOUSE_BUTTON_LEFT) || IsKeyDown(KEY_J);
    f.castHeld = IsKeyDown(KEY_Q);
    f.blockHeld = IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
    f.mmbHeld = IsMouseButtonDown(MOUSE_BUTTON_MIDDLE);
    return f;
}

PendingEdges sampleEdges() {
    PendingEdges e;
    e.attack = IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsKeyPressed(KEY_J);
    e.cast = IsKeyPressed(KEY_Q);
    e.rmb = IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);
    e.dodge = IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_LEFT_SHIFT) || IsKeyPressed(KEY_RIGHT_SHIFT);
    e.interact = IsKeyPressed(KEY_E);
    e.toggleCamera = IsKeyPressed(KEY_C) || IsKeyPressed(KEY_TAB);
    e.confirm = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
    e.pause = IsKeyPressed(KEY_P);
    e.escape = IsKeyPressed(KEY_ESCAPE);
    e.restart = IsKeyPressed(KEY_R);
    e.help = IsKeyPressed(KEY_H) || IsKeyPressed(KEY_F1);
    e.quit = IsKeyPressed(KEY_Q);
    e.wheel = GetMouseWheelMove();
    const Vector2 d = GetMouseDelta();
    e.mouseDelta = {d.x, d.y};
    return e;
}

void mergeEdges(PendingEdges& dst, const PendingEdges& src) {
    dst.attack = dst.attack || src.attack;
    dst.cast = dst.cast || src.cast;
    dst.dodge = dst.dodge || src.dodge;
    dst.interact = dst.interact || src.interact;
    dst.toggleCamera = dst.toggleCamera || src.toggleCamera;
    dst.rmb = dst.rmb || src.rmb;
    dst.confirm = dst.confirm || src.confirm;
    dst.pause = dst.pause || src.pause;
    dst.escape = dst.escape || src.escape;
    dst.restart = dst.restart || src.restart;
    dst.help = dst.help || src.help;
    dst.quit = dst.quit || src.quit;
    dst.wheel += src.wheel;
    dst.mouseDelta.x += src.mouseDelta.x;
    dst.mouseDelta.y += src.mouseDelta.y;
}

void applyEdges(InputFrame& f, const PendingEdges& e) {
    f.attackPressed = e.attack;
    f.castPressed = e.cast;
    f.dodgePressed = e.dodge;
    f.interactPressed = e.interact;
    f.toggleCameraPressed = e.toggleCamera;
    f.rmbPressed = e.rmb;
    f.confirmPressed = e.confirm;
    f.pausePressed = e.pause;
    f.escapePressed = e.escape;
    f.restartPressed = e.restart;
    f.helpPressed = e.help;
    f.quitPressed = e.quit;
    f.wheel = e.wheel;
    f.mouseDelta = e.mouseDelta;
}

// ---------------------------------------------------------------------------
// Interactive loop
// ---------------------------------------------------------------------------

int runInteractive(re::Game& game) {
    game.init(true);
    PendingEdges pending;
    double accumulator = 0.0;

    while (!WindowShouldClose() && !game.quitRequested()) {
        const int sw = GetScreenWidth();
        const int sh = GetScreenHeight();
        if (sw > 0 && sh > 0) game.setViewport(static_cast<float>(sw), static_cast<float>(sh));

        const float frameDt = std::min(GetFrameTime(), 0.08f);
        accumulator += static_cast<double>(frameDt);
        const InputFrame base = sampleBaseInput(false);
        mergeEdges(pending, sampleEdges());

        int steps = 0;
        while (accumulator >= static_cast<double>(kStep) && steps < 5) {
            InputFrame frame = base;
            if (steps == 0) {
                applyEdges(frame, pending);
                pending = PendingEdges{};
            } else {
                frame.mouseDelta = {0.0f, 0.0f};
                frame.wheel = 0.0f;
            }
            game.update(kStep, frame);
            accumulator -= static_cast<double>(kStep);
            ++steps;
            if (game.quitRequested()) break;
        }
        if (accumulator > static_cast<double>(kStep) * 5.0) accumulator = 0.0;

        BeginDrawing();
        game.render();
        EndDrawing();
    }
    game.shutdown();
    return 0;
}

void printUsage() {
    std::printf("Reverend Engine\n");
    std::printf("  reverend_engine                             play\n");
    std::printf("  reverend_engine --smoke                     headless deterministic verification\n");
    std::printf("  reverend_engine --capture <dir>             render verification screenshots\n");
    std::printf("  reverend_engine --soak [days]               headless multi-day soak, 1-60 (default 15)\n");
    std::printf("  reverend_engine --probe-camera-independence headless Phase 2 Probe 9\n");
    std::printf("  reverend_engine --test-proof-slice          headless Phase 2.1 slice self-test\n");
    std::printf("  reverend_engine --witness-slice             interactive Candidate A 3D Witness slice\n");
    std::printf("  reverend_engine --probe-witness             windowed Phase 2.2 Probes 1-8 & 10 (vsync off)\n");
}

}  // namespace

int main(int argc, char** argv) {
    bool smoke = false;
    bool capture = false;
    bool soak = false;
    bool probeCamInd = false;
    bool proofSliceTest = false;
    bool witnessSlice = false;
    bool probeWitness = false;
    int soakDays = 15;
    std::string captureDir;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--smoke") {
            smoke = true;
        } else if (arg == "--capture") {
            capture = true;
            if (i + 1 < argc) {
                captureDir = argv[++i];
            } else {
                std::printf("error: --capture needs an output directory\n");
                return 2;
            }
        } else if (arg == "--soak") {
            soak = true;
            if (i + 1 < argc) {
                const std::string value = argv[i + 1];
                bool ok = !value.empty();
                long parsed = 0;
                for (const char c : value) {
                    if (c < '0' || c > '9') {
                        ok = false;
                        break;
                    }
                    parsed = parsed * 10 + (c - '0');
                    if (parsed > 60) break;  // range check; the scan continues harmlessly
                }
                if (!ok || parsed < 1 || parsed > 60) {
                    std::printf("error: --soak needs an integer number of in-game days from 1 to 60\n");
                    printUsage();
                    return 2;
                }
                soakDays = static_cast<int>(parsed);
                ++i;
            }
        } else if (arg == "--probe-camera-independence") {
            probeCamInd = true;
        } else if (arg == "--test-proof-slice") {
            proofSliceTest = true;
        } else if (arg == "--witness-slice") {
            witnessSlice = true;
        } else if (arg == "--probe-witness") {
            probeWitness = true;
        } else if (arg == "--help" || arg == "-h") {
            printUsage();
            return 0;
        } else {
            std::printf("error: unknown argument '%s'\n", arg.c_str());
            printUsage();
            return 2;
        }
    }

    SetTraceLogLevel(LOG_WARNING);
    // HIGHDPI: on scaled displays the framebuffer renders at the physical pixel
    // density (crisp text and vector edges) while layout/input stay in logical
    // coordinates.
    unsigned int flags = FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT;
    if (!probeWitness) flags |= FLAG_VSYNC_HINT | FLAG_WINDOW_HIGHDPI;
    if (smoke || soak || probeCamInd || proofSliceTest) flags |= FLAG_WINDOW_HIDDEN;
    SetConfigFlags(flags);
    InitWindow(1280, 720, witnessSlice ? "Witness Slice - 3D" : "Reverend Engine");
    if (!IsWindowReady()) {
        std::printf("error: could not create a window / OpenGL context\n");
        return 1;
    }
    SetWindowMinSize(960, 540);
    SetExitKey(KEY_NULL);
    if (!smoke && !capture && !soak && !probeCamInd && !proofSliceTest && !probeWitness) {
        SetTargetFPS(60);
    }

    int exitCode = 0;
    if (smoke) {
        {
            re::Game game;
            game.init(false);
            re::Game* g = &game;
            // run the deterministic script, then unload fonts before closing raylib
            exitCode = runSmoke(*g);
            game.shutdown();
        }
        CloseWindow();
        return exitCode;
    }

    if (capture) {
        {
            re::Game game;
            game.init(false);
            game.setViewport(1280.0f, 720.0f);
            exitCode = runCapture(game, captureDir);
            game.shutdown();
        }
        CloseWindow();
        return exitCode;
    }

    if (soak) {
        // Two fresh Game instances, replayed identically; the window exists only
        // so font loading has a GL context. No render() calls are ever made.
        exitCode = runSoak(soakDays);
        CloseWindow();
        return exitCode;
    }

    if (probeCamInd) {
        exitCode = runProbeCameraIndependence();
        CloseWindow();
        return exitCode;
    }

    if (proofSliceTest) {
        exitCode = runProofSliceTest();
        CloseWindow();
        return exitCode;
    }

    if (witnessSlice) {
        exitCode = re::witness::runWitnessInteractive();
        CloseWindow();
        return exitCode;
    }

    if (probeWitness) {
        exitCode = runProbeWitness();
        CloseWindow();
        return exitCode;
    }

    {
        re::Game game;
        exitCode = runInteractive(game);
    }
    CloseWindow();
    return exitCode;
}
