// Reverend Engine - entry point.
//
// Primary launch:
//   reverend_engine                             interactive True 3D Witness TPP game
//   reverend_engine --witness-slice             interactive Dusk Proof Slice
//
// Verification modes:
//   reverend_engine --smoke                     headless simulation + 3D render smoke test
//   reverend_engine --capture <dir>             scripted 3D Witness TPP screenshots
//   reverend_engine --soak [days]               headless multi-day soak, 1-60 (default 15)
//   reverend_engine --probe-camera-independence headless Phase 2 Probe 9
//   reverend_engine --test-proof-slice          headless Phase 2.1 slice self-test
//   reverend_engine --probe-witness             windowed Phase 2.2 Probes 1-8 & 10 (vsync off)

#include <cstdio>
#include <string>

#include "raylib.h"
#include "verify/verify.hpp"
#include "witness/witness_mode.hpp"

namespace {

void printUsage() {
    std::printf("Reverend Engine\n");
    std::printf("  reverend_engine                             play (True 3D Witness TPP)\n");
    std::printf("  reverend_engine --smoke                     deterministic simulation + 3D smoke\n");
    std::printf("  reverend_engine --capture <dir>             render 3D TPP verification screenshots\n");
    std::printf("  reverend_engine --soak [days]               headless multi-day soak, 1-60 (default 15)\n");
    std::printf("  reverend_engine --probe-camera-independence headless Phase 2 Probe 9\n");
    std::printf("  reverend_engine --test-proof-slice          headless Phase 2.1 slice self-test\n");
    std::printf("  reverend_engine --witness-slice             interactive Candidate A Dusk Proof Slice\n");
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
    // HIGHDPI: on scaled displays the framebuffer renders at physical pixel
    // density while layout/input stay in logical coordinates.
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
        exitCode = runSmoke();
    } else if (capture) {
        exitCode = runCapture(captureDir);
    } else if (soak) {
        exitCode = runSoak(soakDays);
    } else if (probeCamInd) {
        exitCode = runProbeCameraIndependence();
    } else if (proofSliceTest) {
        exitCode = runProofSliceTest();
    } else if (witnessSlice) {
        exitCode = re::witness::runWitnessInteractive(true);
    } else if (probeWitness) {
        exitCode = runProbeWitness();
    } else {
        exitCode = re::witness::runWitnessInteractive(false);
    }
    CloseWindow();
    return exitCode;
}
