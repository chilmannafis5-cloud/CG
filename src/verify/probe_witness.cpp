#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOGDI
#define NOGDI
#endif
#ifndef NOUSER
#define NOUSER
#endif
#include <windows.h>
#include <psapi.h>
#undef NOGDI
#undef NOUSER
#endif

#include "verify/harness.hpp"
#include "verify/verify.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <numeric>
#include <string>
#include <vector>

#include "raylib.h"
#include "rlgl.h"
#include "sim/simulation.hpp"
#include "witness/witness_camera.hpp"
#include "witness/witness_scene.hpp"
#include "world/proof_slice.hpp"

// ---------------------------------------------------------------------------
// Phase 2.2 — Candidate A True 3D Witness Probe Suite (--probe-witness)
//
// Runs Probes 1-8 and 10 (Probe 9 is verified by --probe-camera-independence)
// with vsync OFF against the pre-registered Charter §6 hard gates and Q1/Q5/Q11
// operational definitions. Writes contact sheets, raw log, and CSV metrics to
// docs/evidence/. Never loosens a hard gate.
// ---------------------------------------------------------------------------

namespace {

using Clock = std::chrono::steady_clock;
using re::D2;
using re::SimCommand;
using re::Simulation;
using re::witness::WitnessCamera;
using re::witness::WitnessMetrics;
using re::witness::WitnessScene;
using re::witness::kTerraceY;

struct FrameStats {
    double p50Ms = 0.0;
    double p95Ms = 0.0;
    double maxMs = 0.0;
    double meanMs = 0.0;
};

struct AggMetrics {
    int totalFrames = 0;
    int inBandFrames = 0;
    int lowAngleFrames = 0;
    int fovSnapFrames = 0;
    int insideSolidFrames = 0;
    int nearPlaneClipFrames = 0;
    int outsideAirFrames = 0;
    int nanFrames = 0;
    int visibleRouteFrames = 0;  // visibleRays >= 5/9
    int maxFullOccludedFrames = 0;
    int curFullOccludedFrames = 0;
    int flickerEvents = 0;
    int maxResponseLatencyFrames = 0;
    int curResponseLatencyFrames = 0;
    int maxCutoutClearFrames = 0;
    int curCutoutClearFrames = 0;
    int maxRestoreFrames = 0;
    int curRestoreFrames = 0;
    float maxCamStep = 0.0f;
    float maxPlayerJump = 0.0f;
    float minCharH = 1e9f;
    float maxCharH = 0.0f;
    std::vector<float> yawSpeeds;
    std::vector<double> frameMs;
    int lastCutoutToggleFrame = -1000;
    int lastCutoutToggleCount = 0;
    bool prevAnyRawBlocked = false;
    bool prevAnyCutout = false;
    bool awaitingRestore = false;
    int restoreStartFrame = -1;
};

void recordMetrics(AggMetrics& a, int frameIdx, const WitnessMetrics& m, double frameTimeMs,
                   float playerStep) {
    ++a.totalFrames;
    if (m.inFramingBand) ++a.inBandFrames;
    if (m.isLowAngle) ++a.lowAngleFrames;
    if (m.fovSnapped) ++a.fovSnapFrames;
    if (m.insideSolid) ++a.insideSolidFrames;
    if (m.nearPlaneClip) ++a.nearPlaneClipFrames;
    if (m.outsideAirVolume) ++a.outsideAirFrames;
    if (!m.finiteOk) ++a.nanFrames;
    if (m.visibleRays >= 5) ++a.visibleRouteFrames;
    if (m.stepDist > a.maxCamStep) a.maxCamStep = m.stepDist;
    if (playerStep > a.maxPlayerJump) a.maxPlayerJump = playerStep;
    if (m.charHeightFrac < a.minCharH) a.minCharH = m.charHeightFrac;
    if (m.charHeightFrac > a.maxCharH) a.maxCharH = m.charHeightFrac;
    a.yawSpeeds.push_back(m.yawSpeedDeg);
    a.frameMs.push_back(frameTimeMs);

    // Full occlusion duration (all 9 rays blocked after cutout).
    if (m.visibleRays == 0) {
        ++a.curFullOccludedFrames;
        if (a.curFullOccludedFrames > a.maxFullOccludedFrames) {
            a.maxFullOccludedFrames = a.curFullOccludedFrames;
        }
    } else {
        a.curFullOccludedFrames = 0;
    }

    // Response / clear / restore timing approximation.
    const bool anyRawBlocked = (m.rawBlockedRays > 0);
    if (anyRawBlocked && !a.prevAnyRawBlocked) {
        a.curResponseLatencyFrames = 0;
        a.curCutoutClearFrames = 0;
    }
    if (anyRawBlocked && !m.anyCutoutActive) {
        ++a.curResponseLatencyFrames;
        if (a.curResponseLatencyFrames > a.maxResponseLatencyFrames) {
            a.maxResponseLatencyFrames = a.curResponseLatencyFrames;
        }
    }
    if (anyRawBlocked && m.visibleRays < 5) {
        ++a.curCutoutClearFrames;
        if (a.curCutoutClearFrames > a.maxCutoutClearFrames) {
            a.maxCutoutClearFrames = a.curCutoutClearFrames;
        }
    }
    if (a.prevAnyRawBlocked && !anyRawBlocked && m.visibleRays < 9) {
        a.awaitingRestore = true;
        a.restoreStartFrame = frameIdx;
    }
    if (a.awaitingRestore && m.visibleRays == 9) {
        const int rf = frameIdx - a.restoreStartFrame;
        if (rf > a.maxRestoreFrames) a.maxRestoreFrames = rf;
        a.awaitingRestore = false;
    }
    if (m.cutoutOnsetCount > 0 || m.cutoutRestoreCount > 0) {
        if (frameIdx - a.lastCutoutToggleFrame <= 30) {
            ++a.lastCutoutToggleCount;
            if (a.lastCutoutToggleCount >= 3) ++a.flickerEvents;
        } else {
            a.lastCutoutToggleCount = 1;
        }
        a.lastCutoutToggleFrame = frameIdx;
    }
    a.prevAnyRawBlocked = anyRawBlocked;
    a.prevAnyCutout = m.anyCutoutActive;
}

double percentile(std::vector<double> v, double p) {
    if (v.empty()) return 0.0;
    std::sort(v.begin(), v.end());
    const size_t idx = std::min(v.size() - 1,
                                static_cast<size_t>(std::floor(p * static_cast<double>(v.size()))));
    return v[idx];
}

float percentileF(std::vector<float> v, double p) {
    if (v.empty()) return 0.0f;
    std::sort(v.begin(), v.end());
    const size_t idx = std::min(v.size() - 1,
                                static_cast<size_t>(std::floor(p * static_cast<double>(v.size()))));
    return v[idx];
}

FrameStats computeStats(const std::vector<double>& ms) {
    FrameStats s;
    if (ms.empty()) return s;
    s.p50Ms = percentile(ms, 0.50);
    s.p95Ms = percentile(ms, 0.95);
    s.maxMs = *std::max_element(ms.begin(), ms.end());
    const double sum = std::accumulate(ms.begin(), ms.end(), 0.0);
    s.meanMs = sum / static_cast<double>(ms.size());
    return s;
}

size_t currentRssBytes() {
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS pmc{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) {
        return static_cast<size_t>(pmc.WorkingSetSize);
    }
#endif
    return 0;
}

void saveCapture(const std::string& path) {
    rlDrawRenderBatchActive();
    Image img = LoadImageFromScreen();
    ExportImage(img, path.c_str());
    UnloadImage(img);
}

void saveRtCapture(RenderTexture2D rt, const std::string& path) {
    rlDrawRenderBatchActive();
    Image img = LoadImageFromTexture(rt.texture);
    ImageFlipVertical(&img);
    ExportImage(img, path.c_str());
    UnloadImage(img);
}

SimCommand walkToward(D2 pos, D2 target) {
    SimCommand cmd;
    const D2 to{target.x - pos.x, target.z - pos.z};
    const float d = re::dlen(to);
    if (d > 0.15f) {
        cmd.moveDir = {to.x / d, to.z / d};
        cmd.moveMag = 1.0f;
        cmd.hasAim = true;
        cmd.aimPoint = target;
    }
    return cmd;
}

}  // namespace

int runProbeWitness() {
    namespace fs = std::filesystem;
    const fs::path evidenceDir = fs::path("..") / "docs" / "evidence";
    const fs::path capDir = evidenceDir / "witness_captures";
    fs::create_directories(capDir);

    std::string log;
    auto logLine = [&](const std::string& s) {
        std::printf("%s\n", s.c_str());
        log += s + "\n";
    };

    logLine("PHASE 2.2: CANDIDATE A TRUE 3D WITNESS PROBE SUITE");
    logLine("Window: vsync OFF, fixed sim dt = 1/60 s");

    WitnessScene scene;
    if (!scene.init()) {
        logLine("[FAIL] WitnessScene shader/mesh initialization failed");
        return 1;
    }

    Simulation sim;
    sim.beginRun();
    sim.debugClearEnemies();
    sim.debugSetClock(17.5f);
    sim.debugFastForwardVillage(90.0f);
    sim.debugTeleportPlayer(0.0, 118.0);
    sim.debugSpawnEnemyAt(0.0, 121.0, 1);

    WitnessCamera cam;
    cam.setViewport(1280, 720);
    cam.setGatesClosed(sim.debugGatesClosed());
    cam.reset({0.0f, kTerraceY, 118.0f}, 38.0f);

    std::ofstream csv((evidenceDir / "phase2_2_metrics.csv").string());
    csv << "probe,frame,charH,anchorY,inBand,lowAngle,yawDeg,yawSpeed,stepDist,visRays,rawBlk,cutout,insideSolid,nearClip,frameMs\n";

    double worldTime = 0.0;
    int globalFrame = 0;

    auto tickAndRender = [&](const char* probeName, AggMetrics& agg, const SimCommand& cmd,
                             bool hasNpc = false, Vector3 npcPos = {0, 0, 0},
                             float yawAxis = 0.0f, bool drawRain = true,
                             const std::string& savePath = "") {
        const D2 before = sim.debugPlayer().pos;
        const auto t0 = Clock::now();
        sim.step(kStep, cmd);
        (void)sim.drainPresentationEvents();
        const D2 after = sim.debugPlayer().pos;
        const float pStep = static_cast<float>(re::ddist(before, after));

        cam.setGatesClosed(sim.debugGatesClosed());
        cam.update(kStep, {static_cast<float>(after.x), kTerraceY, static_cast<float>(after.z)},
                   yawAxis, hasNpc, npcPos);

        BeginDrawing();
        scene.render(cam, sim, worldTime, drawRain);
        scene.renderMinimalHud(cam, sim, 1280, 720, false);
        if (!savePath.empty()) saveCapture(savePath);
        EndDrawing();

        const auto t1 = Clock::now();
        const double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
        const WitnessMetrics& m = cam.metrics();
        recordMetrics(agg, globalFrame, m, ms, pStep);
        csv << probeName << "," << globalFrame << "," << m.charHeightFrac << ","
            << m.feetAnchorYFrac << "," << (m.inFramingBand ? 1 : 0) << ","
            << (m.isLowAngle ? 1 : 0) << "," << m.yawDeg << "," << m.yawSpeedDeg << ","
            << m.stepDist << "," << m.visibleRays << "," << m.rawBlockedRays << ","
            << (m.anyCutoutActive ? 1 : 0) << "," << (m.insideSolid ? 1 : 0) << ","
            << (m.nearPlaneClip ? 1 : 0) << "," << ms << "\n";
        worldTime += static_cast<double>(kStep);
        ++globalFrame;
    };

    // Warmup 300 frames (excluded from performance/stability stats).
    {
        AggMetrics dummy;
        for (int i = 0; i < 300; ++i) {
            SimCommand idle;
            tickAndRender("warmup", dummy, idle);
        }
    }

    int passed = 0;
    int failed = 0;
    auto check = [&](const char* label, bool ok, const std::string& detail = "") {
        std::string line = std::string(ok ? "[PASS] " : "[FAIL] ") + label;
        if (!detail.empty()) line += " (" + detail + ")";
        logLine(line);
        if (ok) ++passed;
        else ++failed;
    };

    // --- Probe 1: Gate / Street Follow ---
    AggMetrics p1;
    {
        const D2 pts[] = {{0.0, 112.5}, {0.0, 98.0}, {-4.5, 98.0}};
        int wi = 0;
        for (int i = 0; i < 360 && wi < 3; ++i) {
            const D2 pos = sim.debugPlayer().pos;
            if (re::ddist(pos, pts[wi]) < 0.55) ++wi;
            if (wi >= 3) break;
            std::string cap;
            if (i == 95) cap = (capDir / "01_gate_approach.png").string();
            if (i == 220) cap = (capDir / "02_street_follow.png").string();
            tickAndRender("P1_follow", p1, walkToward(pos, pts[wi]), false, {}, 0.0f, true, cap);
        }
        const float bandPct =
            p1.totalFrames > 0 ? 100.0f * static_cast<float>(p1.inBandFrames) / p1.totalFrames : 0.0f;
        const float p95Yaw = percentileF(p1.yawSpeeds, 0.95);
        char buf[160];
        std::snprintf(buf, sizeof(buf),
                      "frames=%d band=%.1f%% H=[%.1f%%..%.1f%%] low=%d p95Yaw=%.2f maxStep=%.3f fovSnap=%d",
                      p1.totalFrames, bandPct, p1.minCharH * 100.0f, p1.maxCharH * 100.0f,
                      p1.lowAngleFrames, p95Yaw, p1.maxCamStep, p1.fovSnapFrames);
        check("Probe 1: Gate/Street Follow (framing, low-angle, yaw, step, FOV)",
              bandPct >= 90.0f && p1.lowAngleFrames == 0 && p95Yaw < 20.0f &&
                  p1.maxCamStep <= 0.15f && p1.fovSnapFrames == 0,
              buf);
    }

    // --- Probe 2: Doorway Transition (exterior -> interior -> exterior) ---
    AggMetrics p2;
    sim.debugRestorePlayer();
    {
        bool crossedIn = false, crossedOut = false;
        const D2 pts[] = {{-12.5, 98.0}, {-4.5, 98.0}};
        int wi = 0;
        for (int i = 0; i < 360 && wi < 2; ++i) {
            const D2 before = sim.debugPlayer().pos;
            std::string cap;
            if (i == 45) cap = (capDir / "03_doorway_threshold.png").string();
            if (i == 135) cap = (capDir / "04_interior_hall.png").string();
            tickAndRender("P2_doorway", p2, walkToward(before, pts[wi]));
            const D2 after = sim.debugPlayer().pos;
            if (wi == 0 && before.x >= -7.2 && after.x < -7.2) crossedIn = true;
            if (wi == 1 && before.x <= -7.2 && after.x > -7.2) crossedOut = true;
            if (re::ddist(after, pts[wi]) < 0.45) ++wi;
            if (!cap.empty()) {
                // Re-render saved screenshot with exact current pose handled in next line.
                BeginDrawing();
                scene.render(cam, sim, worldTime, true);
                scene.renderMinimalHud(cam, sim, 1280, 720, true);
                saveCapture(cap);
                EndDrawing();
            }
        }
        const float maxAllowedJump = 5.3f * kStep + 0.02f;
        const FrameStats fs = computeStats(p2.frameMs);
        char buf[160];
        std::snprintf(buf, sizeof(buf),
                      "in=%d out=%d maxJump=%.4f maxMs=%.2f solid=%d clip=%d",
                      crossedIn ? 1 : 0, crossedOut ? 1 : 0, p2.maxPlayerJump, fs.maxMs,
                      p2.insideSolidFrames, p2.nearPlaneClipFrames);
        check("Probe 2: Continuous Doorway Transition (zero swap/jump/stall)",
              crossedIn && crossedOut && p2.maxPlayerJump <= maxAllowedJump && fs.maxMs <= 100.0 &&
                  p2.insideSolidFrames == 0 && p2.nearPlaneClipFrames == 0,
              buf);
    }

    // --- Probe 3: Interior Constraint ---
    AggMetrics p3;
    sim.debugRestorePlayer();
    {
        const D2 pts[] = {{-12.5, 98.0}, {-17.8, 92.6}, {-8.2, 92.6}, {-8.2, 103.6}, {-17.8, 103.6}};
        int wi = 0;
        for (int i = 0; i < 480 && wi < 5; ++i) {
            const D2 pos = sim.debugPlayer().pos;
            tickAndRender("P3_interior", p3, walkToward(pos, pts[wi]));
            if (re::ddist(sim.debugPlayer().pos, pts[wi]) < 0.75) ++wi;
        }
        char buf[128];
        std::snprintf(buf, sizeof(buf), "frames=%d solid=%d clip=%d outAir=%d low=%d",
                      p3.totalFrames, p3.insideSolidFrames, p3.nearPlaneClipFrames,
                      p3.outsideAirFrames, p3.lowAngleFrames);
        check("Probe 3: Interior Constraint (wall clearance, near-plane, no voids)",
              p3.insideSolidFrames == 0 && p3.nearPlaneClipFrames == 0 &&
                  p3.outsideAirFrames == 0 && p3.lowAngleFrames == 0,
              buf);
    }

    // --- Probe 4: Occlusion Sweep (columns, jambs, passing NPC) ---
    AggMetrics p4;
    sim.debugRestorePlayer();
    {
        const D2 pts[] = {{-15.8, 93.2}, {-10.2, 93.2}, {-8.5, 97.8}, {-10.2, 102.2}};
        int wi = 0;
        for (int i = 0; i < 360 && wi < 4; ++i) {
            const D2 pos = sim.debugPlayer().pos;
            // Synthetic passing NPC moving across camera->player sight corridor.
            const float npcT = static_cast<float>(i % 120) / 120.0f;
            const Vector3 npcPos{static_cast<float>(pos.x) + 1.2f + (npcT - 0.5f) * 3.0f,
                                 kTerraceY,
                                 static_cast<float>(pos.z) + 1.6f};
            tickAndRender("P4_occlusion", p4, walkToward(pos, pts[wi]), true, npcPos, 0.25f);
            if (i == 110) {
                BeginDrawing();
                scene.render(cam, sim, worldTime, true);
                scene.renderMinimalHud(cam, sim, 1280, 720, true);
                saveCapture((capDir / "05_occlusion_cutout.png").string());
                EndDrawing();
            }
            if (re::ddist(sim.debugPlayer().pos, pts[wi]) < 0.85) ++wi;
        }
        const float visPct = p4.totalFrames > 0
                                 ? 100.0f * static_cast<float>(p4.visibleRouteFrames) / p4.totalFrames
                                 : 0.0f;
        const float maxFullMs = p4.maxFullOccludedFrames * (1000.0f / 60.0f);
        const float maxRespMs = p4.maxResponseLatencyFrames * (1000.0f / 60.0f);
        char buf[160];
        std::snprintf(buf, sizeof(buf),
                      "vis=%.1f%% maxFull=%.1fms resp=%.1fms flicker=%d",
                      visPct, maxFullMs, maxRespMs, p4.flickerEvents);
        check("Probe 4: Occlusion Sweep (<=250ms, >=98% visible, 0 flicker)",
              visPct >= 98.0f && maxFullMs <= 250.0f && p4.maxResponseLatencyFrames <= 2 &&
                  p4.flickerEvents == 0,
              buf);
    }

    // --- Probe 5: Geometry-Driven Reveal ---
    AggMetrics p5;
    sim.debugRestorePlayer();
    {
        sim.debugTeleportPlayer(-5.0, 106.5);
        const D2 pts[] = {{-5.0, 98.0}, {-12.5, 98.0}, {-4.5, 98.0}};
        int wi = 0;
        for (int i = 0; i < 360 && wi < 3; ++i) {
            tickAndRender("P5_reveal", p5, walkToward(sim.debugPlayer().pos, pts[wi]));
            if (re::ddist(sim.debugPlayer().pos, pts[wi]) < 0.6) ++wi;
        }
        char buf[96];
        std::snprintf(buf, sizeof(buf), "maxStep=%.3f fovSnap=%d", p5.maxCamStep, p5.fovSnapFrames);
        check("Probe 5: Geometry-Driven Reveal (no jump, no FOV snap)",
              p5.maxCamStep <= 0.15f && p5.fovSnapFrames == 0, buf);
    }

    // --- Probe 6: Corner Trap ---
    AggMetrics p6;
    sim.debugRestorePlayer();
    sim.debugTeleportPlayer(-12.5, 98.0);
    cam.reset({-12.5f, kTerraceY, 98.0f}, 38.0f);
    {
        const D2 corners[] = {{-18.2, 91.9}, {-7.8, 91.9}, {-7.8, 104.1}, {-18.2, 104.1}};
        for (int c = 0; c < 4; ++c) {
            for (int f = 0; f < 130; ++f) {
                tickAndRender("P6_corner", p6, walkToward(sim.debugPlayer().pos, corners[c]));
            }
            if (c == 0) {
                BeginDrawing();
                scene.render(cam, sim, worldTime, true);
                scene.renderMinimalHud(cam, sim, 1280, 720, true);
                saveCapture((capDir / "06_corner_trap.png").string());
                EndDrawing();
            }
        }
        char buf[128];
        std::snprintf(buf, sizeof(buf), "solid=%d clip=%d outAir=%d",
                      p6.insideSolidFrames, p6.nearPlaneClipFrames, p6.outsideAirFrames);
        check("Probe 6: Corner Trap (0 solid, 0 near-clip, 0 void leaks)",
              p6.insideSolidFrames == 0 && p6.nearPlaneClipFrames == 0 && p6.outsideAirFrames == 0,
              buf);
    }

    // --- Probe 7: Aspect & Viewport Matrix + Q5 Perf Gate (1280x720 & 1920x1080) ---
    bool allViewportsOk = true;
    struct VP { int w, h; const char* name; };
    const VP viewports[] = {
        {960, 540, "960x540"},
        {1280, 720, "1280x720"},
        {1920, 1080, "1920x1080"},
        {1280, 800, "1280x800"},
        {2560, 1080, "2560x1080"},
        {1024, 768, "1024x768"},
    };
    sim.debugTeleportPlayer(-2.5, 102.0);
    cam.reset({-2.5f, kTerraceY, 102.0f}, 38.0f);
    for (const VP& vp : viewports) {
        RenderTexture2D rt = LoadRenderTexture(vp.w, vp.h);
        BeginTextureMode(rt);
        scene.render(cam, sim, worldTime, true);
        scene.renderMinimalHud(cam, sim, vp.w, vp.h, true);
        EndTextureMode();
        const WitnessMetrics fm = cam.evaluateFramingAt({-2.5f, kTerraceY, 102.0f}, vp.w, vp.h);
        if (!fm.inFramingBand || fm.isLowAngle || fm.insideSolid || fm.nearPlaneClip) {
            allViewportsOk = false;
        }
        if (vp.w == 2560 && vp.h == 1080) {
            saveRtCapture(rt, (capDir / "08_viewport_21x9.png").string());
        }
        char vpBuf[128];
        std::snprintf(vpBuf, sizeof(vpBuf), "  viewport %s: H=%.1f%% anchor=%.2f band=%s",
                      vp.name, fm.charHeightFrac * 100.0f, fm.feetAnchorYFrac,
                      fm.inFramingBand ? "OK" : "FAIL");
        logLine(vpBuf);
        UnloadRenderTexture(rt);
    }
    check("Probe 7a: 6-viewport aspect matrix (incl. 16:10, 21:9, 4:3)", allViewportsOk);

    // Q5 Performance benchmark: 300 warmup + 600 measured frames at 1280x720 AND 1920x1080.
    auto benchResolution = [&](int w, int h) -> FrameStats {
        RenderTexture2D rt = LoadRenderTexture(w, h);
        const int warmup = 300;
        const int sampleN = 600;
        std::vector<double> ms;
        ms.reserve(sampleN);
        for (int i = 0; i < warmup + sampleN; ++i) {
            const float ang = 38.0f + std::sin(static_cast<float>(i) * 0.01f) * 4.0f;
            cam.update(kStep, {-2.5f, kTerraceY, 102.0f}, (i % 2 == 0 ? 0.0f : 0.05f * (ang > 38 ? 1.0f : -1.0f)));
            const auto t0 = Clock::now();
            BeginTextureMode(rt);
            scene.render(cam, sim, worldTime + i * kStep, true);
            scene.renderMinimalHud(cam, sim, w, h, false);
            EndTextureMode();
            // Present to swapchain cleanly so UHD 620 driver actually executes the frame.
            BeginDrawing();
            ClearBackground(scene.mistClearColor());
            DrawTexturePro(rt.texture,
                           {0.0f, 0.0f, static_cast<float>(w), -static_cast<float>(h)},
                           {0.0f, 0.0f, static_cast<float>(GetScreenWidth()),
                            static_cast<float>(GetScreenHeight())},
                           {0.0f, 0.0f}, 0.0f, WHITE);
            EndDrawing();
            const auto t1 = Clock::now();
            if (i >= warmup) {
                ms.push_back(std::chrono::duration<double, std::milli>(t1 - t0).count());
            }
        }
        UnloadRenderTexture(rt);
        return computeStats(ms);
    };

    const FrameStats perf720 = benchResolution(1280, 720);
    const FrameStats perf1080 = benchResolution(1920, 1080);
    {
        char b1[160], b2[160];
        const double fps720 = perf720.p95Ms > 0.01 ? 1000.0 / perf720.p95Ms : 0.0;
        const double fps1080 = perf1080.p95Ms > 0.01 ? 1000.0 / perf1080.p95Ms : 0.0;
        std::snprintf(b1, sizeof(b1), "p50=%.2fms p95=%.2fms (%.1f FPS) max=%.2fms mean=%.2fms",
                      perf720.p50Ms, perf720.p95Ms, fps720, perf720.maxMs, perf720.meanMs);
        std::snprintf(b2, sizeof(b2), "p50=%.2fms p95=%.2fms (%.1f FPS) max=%.2fms mean=%.2fms",
                      perf1080.p50Ms, perf1080.p95Ms, fps1080, perf1080.maxMs, perf1080.meanMs);
        check("Probe 7b (A-2 Perf 1280x720): p95<=33.3ms & max<=50.0ms",
              perf720.p95Ms <= 33.3 && perf720.maxMs <= 50.0, b1);
        check("Probe 7c (A-2 Perf 1920x1080): p95<=33.3ms & max<=50.0ms",
              perf1080.p95Ms <= 33.3 && perf1080.maxMs <= 50.0, b2);
    }

    // --- Probe 8: Weather & Doorway Transition ---
    AggMetrics p8;
    sim.debugRestorePlayer();
    {
        sim.debugTeleportPlayer(-5.0, 98.0);
        cam.reset({-5.0f, kTerraceY, 98.0f}, 38.0f);
        for (int i = 0; i < 200; ++i) {
            const D2 goal = (i < 100) ? D2{-12.0, 98.0} : D2{-4.5, 98.0};
            tickAndRender("P8_weather", p8, walkToward(sim.debugPlayer().pos, goal), false, {},
                          0.0f, true);
            if (i == 35) {
                BeginDrawing();
                scene.render(cam, sim, worldTime, true);
                scene.renderMinimalHud(cam, sim, 1280, 720, true);
                saveCapture((capDir / "07_weather_doorway.png").string());
                EndDrawing();
            }
        }
        const FrameStats wfs = computeStats(p8.frameMs);
        const double fps8 = wfs.p95Ms > 0.01 ? 1000.0 / wfs.p95Ms : 0.0;
        char buf[128];
        std::snprintf(buf, sizeof(buf), "maxMs=%.2f p95=%.2f (%.1f FPS)", wfs.maxMs, wfs.p95Ms, fps8);
        check("Probe 8: Weather & Doorway Transition (A-2: max frame <= 50.0 ms)",
              wfs.maxMs <= 50.0, buf);
    }

    // --- Probe 10: 100-Cycle Camera Soak Route ---
    sim.debugRestorePlayer();
    {
        AggMetrics p10;
        const D2 routePts[] = {{-4.5, 98.0}, {-11.0, 98.0}, {-4.5, 98.0}, {0.0, 108.0}};
        size_t rssCycle10 = 0;
        size_t rssEnd = 0;
        std::vector<double> earlyMs, lateMs;
        for (int cycle = 0; cycle < 100; ++cycle) {
            const D2 goal = routePts[cycle % 4];
            for (int f = 0; f < 40; ++f) {
                tickAndRender("P10_soak", p10, walkToward(sim.debugPlayer().pos, goal));
                if (cycle >= 10 && cycle < 20) earlyMs.push_back(p10.frameMs.back());
                if (cycle >= 90 && cycle < 100) lateMs.push_back(p10.frameMs.back());
            }
            if (cycle == 9) rssCycle10 = currentRssBytes();
        }
        rssEnd = currentRssBytes();
        const double rssGrowthPct =
            (rssCycle10 > 0)
                ? 100.0 * (static_cast<double>(rssEnd) - static_cast<double>(rssCycle10)) /
                      static_cast<double>(rssCycle10)
                : 0.0;
        const double earlyP95 = percentile(earlyMs, 0.95);
        const double lateP95 = percentile(lateMs, 0.95);
        const double p95DriftPct =
            earlyP95 > 0.01 ? 100.0 * (lateP95 - earlyP95) / earlyP95 : 0.0;
        char buf[160];
        std::snprintf(buf, sizeof(buf),
                      "cycles=100 nan=%d rssGrowth=%.2f%% earlyP95=%.2fms lateP95=%.2fms drift=%.1f%%",
                      p10.nanFrames, rssGrowthPct, earlyP95, lateP95, p95DriftPct);
        check("Probe 10: 100-Cycle Camera Soak (0 NaN, RSS<=5%, p95 drift<=10%)",
              p10.nanFrames == 0 && p10.insideSolidFrames == 0 && rssGrowthPct <= 5.0 &&
                  p95DriftPct <= 10.0,
              buf);
    }

    logLine("PROBE WITNESS RESULT: " + std::to_string(passed) + " passed, " +
            std::to_string(failed) + " failed");

    std::ofstream outLog((evidenceDir / "phase2_2_probe_witness.txt").string());
    outLog << log;
    outLog.close();
    csv.close();
    scene.shutdown();
    return failed == 0 ? 0 : 1;
}
