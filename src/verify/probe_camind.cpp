#include "verify/harness.hpp"
#include "verify/verify.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <unordered_set>
#include <vector>

#include "witness/witness_camera.hpp"

// ---------------------------------------------------------------------------
// Phase 2.0b — Probe 9: Camera Independence (ported to WitnessCamera)
//
// Replays a single frozen deterministic canonical world-space SimCommand trace
// (25,000 fixed 1/60 s steps) under two contrasting WitnessCamera policies
// (P1 vs P2), a repeat of P1, and a standalone re::Simulation instance. All
// must match stateHash() on every single frame (0 differing frames).
// Negative control feeds raw screen-space WASD converted through each
// WitnessCamera's forwardXZ()/rightXZ() under P1 vs P2 and MUST diverge.
// ---------------------------------------------------------------------------

namespace {

constexpr int kTotalFrames = 25000;
constexpr int kNegControlFrames = 120;

struct CameraPolicy {
    const char* name = "";
    int viewW = 1280;
    int viewH = 720;
    float yawDeg = 0.0f;
    float manualYawAxis = 0.0f;
};

struct Coverage {
    int chunkLoads = 0;
    int chunkEvictions = 0;
    int spawns = 0;
    int enemyHits = 0;
    int projectileHits = 0;
    int casts = 0;
    int dodges = 0;
    int moveOrdersAccepted = 0;
    int moveOrdersRejected = 0;
    int gateTransitions = 0;
    int propCountChanges = 0;

    bool allPositive() const {
        return chunkLoads > 0 && chunkEvictions > 0 && spawns > 0 && enemyHits > 0 &&
               projectileHits > 0 && dodges > 0 && moveOrdersAccepted > 0 &&
               moveOrdersRejected > 0 && gateTransitions > 0 && propCountChanges > 0;
    }
};

struct RunResult {
    std::vector<uint64_t> hashes;
    uint64_t finalHash = 0;
    bool stayedPlaying = true;
    int endFrame = 0;
    double maxPlayerX = -1e9;
    double minPlayerX = 1e9;
    double endPlayerX = 0.0;
    double endPlayerZ = 0.0;
    bool gatesClosedAtEnd = false;
    int finalDayClockHour = 0;
    Coverage cov;
};

void applyScheduledSimSetup(re::Simulation& sim, int frame) {
    if (frame == 10) sim.debugSetTreasuryStones(10);
    if (frame == 20) sim.debugSpawnEnemyAt(re::SPAWN_X + 2.1, re::SPAWN_Z, 1);
    if (frame == 280) sim.debugSpawnEnemyAt(sim.debugPlayer().pos.x + 4.0, sim.debugPlayer().pos.z, 1);
    if (frame >= 500 && frame % 120 == 0) sim.debugRestorePlayer();
}

std::vector<re::SimCommand> buildCanonicalTrace() {
    std::vector<re::SimCommand> trace(kTotalFrames);
    re::Simulation sim;
    sim.beginRun();

    const re::D2 waypoints[] = {
        {-0.8, 10.0},
        {0.5, 19.0},
        {0.5, 28.0},
        {35.0, 28.0},
        {35.0, 0.0},
        {210.0, 0.0},
        {35.0, 0.0},
    };
    constexpr int kWaypointCount = static_cast<int>(sizeof(waypoints) / sizeof(waypoints[0]));
    int wpIdx = 0;
    int stuckFrames = 0;
    int sidestepFrames = 0;
    double sidestepSign = 1.0;
    re::D2 prevPos = sim.debugPlayer().pos;

    for (int f = 0; f < kTotalFrames; ++f) {
        applyScheduledSimSetup(sim, f);
        re::SimCommand cmd;
        const re::D2 p = sim.debugPlayer().pos;

        if (f >= 25 && f < 140) {
            cmd.guardHeld = true;
            cmd.hasAim = true;
            cmd.aimPoint = {re::SPAWN_X + 2.1, re::SPAWN_Z};
        } else if (f == 150) {
            cmd.moveDir = {-1.0, 0.0};
            cmd.moveMag = 1.0f;
            cmd.dodgePressed = true;
        } else if (f >= 180 && f < 210) {
            cmd.moveDir = {1.0, 0.0};
            cmd.moveMag = 1.0f;
        } else if (f == 215 || f == 238 || f == 261) {
            cmd.hasAim = true;
            cmd.aimPoint = {p.x + 2.0, p.z};
            double bestD = 1e9;
            for (const re::Enemy& e : sim.debugEnemies()) {
                if (!e.alive) continue;
                const double d = re::ddist(p, e.pos);
                if (d < bestD) {
                    bestD = d;
                    cmd.aimPoint = e.pos;
                }
            }
            cmd.attackPressed = true;
        } else if (f == 285 || f == 325 || f == 365) {
            cmd.hasAim = true;
            cmd.aimPoint = {p.x + 4.0, p.z};
            double bestD = 1e9;
            for (const re::Enemy& e : sim.debugEnemies()) {
                if (!e.alive) continue;
                const double d = re::ddist(p, e.pos);
                if (d > 1.5 && d < 12.0 && d < bestD) {
                    bestD = d;
                    cmd.aimPoint = e.pos;
                }
            }
            cmd.castPressed = true;
        } else if (f == 400) {
            cmd.interactPressed = true;
        } else if (f == 450) {
            cmd.issueMoveOrder = true;
            cmd.moveOrderTarget = {0.0, 1.5};
        } else if (f == 520) {
            cmd.issueMoveOrder = true;
            cmd.moveOrderTarget = {150.0, 12.0};
        } else if (f == 560) {
            cmd.cancelMoveOrder = true;
        } else if (f >= 650 && wpIdx < kWaypointCount) {
            const re::D2 wp = waypoints[wpIdx];
            const re::D2 to{wp.x - p.x, wp.z - p.z};
            const double dist = re::dlen(to);
            if (dist < 1.2) {
                ++wpIdx;
                stuckFrames = 0;
                sidestepFrames = 0;
            } else {
                const double moved = re::ddist(p, prevPos);
                if (moved < 0.015) ++stuckFrames;
                else stuckFrames = 0;

                if (stuckFrames >= 8 && sidestepFrames == 0) {
                    sidestepFrames = 26;
                    sidestepSign = -sidestepSign;
                    stuckFrames = 0;
                }
                if (sidestepFrames > 0) {
                    const re::D2 fwd{to.x / dist, to.z / dist};
                    cmd.moveDir = {-fwd.z * sidestepSign, fwd.x * sidestepSign};
                    cmd.moveMag = 1.0f;
                    --sidestepFrames;
                } else {
                    cmd.moveDir = {to.x / dist, to.z / dist};
                    cmd.moveMag = 1.0f;
                }
            }
        } else if (f == 7400) {
            cmd.interactPressed = true;
        }

        prevPos = p;
        trace[static_cast<size_t>(f)] = cmd;
        sim.step(kStep, cmd);
        (void)sim.drainPresentationEvents();
    }

    return trace;
}

template <typename StepFn>
RunResult runTrace(const std::vector<re::SimCommand>& trace, re::Simulation& sim, StepFn&& stepFn) {
    RunResult out;
    out.hashes.resize(trace.size(), 0);

    std::unordered_set<uint64_t> prevChunks;
    for (const auto& entry : sim.debugWorld().chunks()) prevChunks.insert(entry.first);
    int prevPropCount = sim.debugPropCount();
    bool prevGates = sim.debugGatesClosed();
    int prevDodges = sim.debugDodges();
    int prevCasts = sim.debugCasts();
    std::vector<float> prevEnemyHp;

    for (int f = 0; f < static_cast<int>(trace.size()); ++f) {
        applyScheduledSimSetup(sim, f);
        const re::SimCommand& cmd = trace[static_cast<size_t>(f)];

        const bool hadOrderBefore = sim.debugPlayer().hasMoveOrder;
        const re::D2 prevTarget = sim.debugPlayer().moveTarget;

        prevEnemyHp.clear();
        for (const re::Enemy& e : sim.debugEnemies()) prevEnemyHp.push_back(e.hp);
        const int enemiesBeforeStep = static_cast<int>(sim.debugEnemies().size());
        int earlyProjsBefore = 0;
        for (const re::Projectile& pr : sim.debugProjectiles()) {
            if (pr.alive && pr.t < 0.90f) ++earlyProjsBefore;
        }

        stepFn(cmd);

        out.hashes[static_cast<size_t>(f)] = sim.stateHash();
        out.endFrame = f + 1;

        if (sim.state() != re::ScreenState::Playing) {
            out.stayedPlaying = false;
            break;
        }

        const re::Player& pl = sim.debugPlayer();
        if (pl.pos.x > out.maxPlayerX) out.maxPlayerX = pl.pos.x;
        if (pl.pos.x < out.minPlayerX) out.minPlayerX = pl.pos.x;

        std::unordered_set<uint64_t> curChunks;
        for (const auto& entry : sim.debugWorld().chunks()) {
            curChunks.insert(entry.first);
            if (prevChunks.count(entry.first) == 0) ++out.cov.chunkLoads;
        }
        for (uint64_t ck : prevChunks) {
            if (curChunks.count(ck) == 0) ++out.cov.chunkEvictions;
        }
        prevChunks.swap(curChunks);

        const int curPropCount = sim.debugPropCount();
        if (curPropCount != prevPropCount) {
            ++out.cov.propCountChanges;
            prevPropCount = curPropCount;
        }

        const auto& enemies = sim.debugEnemies();
        if (static_cast<int>(enemies.size()) > enemiesBeforeStep) {
            out.cov.spawns += static_cast<int>(enemies.size()) - enemiesBeforeStep;
        }

        const size_t minE = std::min(prevEnemyHp.size(), enemies.size());
        bool anyEnemyDamagedThisFrame = false;
        for (size_t i = 0; i < minE; ++i) {
            if (enemies[i].hp < prevEnemyHp[i] - 1e-3f) {
                ++out.cov.enemyHits;
                anyEnemyDamagedThisFrame = true;
            }
        }

        const int curCasts = sim.debugCasts();
        const int castDelta = curCasts - prevCasts;
        if (castDelta > 0) {
            out.cov.casts += castDelta;
            prevCasts = curCasts;
        }
        int activeProjsAfter = 0;
        for (const re::Projectile& pr : sim.debugProjectiles()) {
            if (pr.alive) ++activeProjsAfter;
        }
        const int expectedAfter = earlyProjsBefore + std::max(0, castDelta);
        if (anyEnemyDamagedThisFrame && activeProjsAfter < expectedAfter) {
            out.cov.projectileHits += (expectedAfter - activeProjsAfter);
        }

        const int curDodges = sim.debugDodges();
        if (curDodges > prevDodges) {
            out.cov.dodges += (curDodges - prevDodges);
            prevDodges = curDodges;
        }

        if (cmd.issueMoveOrder) {
            const bool targetMatches =
                std::fabs(pl.moveTarget.x - cmd.moveOrderTarget.x) < 1e-6 &&
                std::fabs(pl.moveTarget.z - cmd.moveOrderTarget.z) < 1e-6;
            const bool changedToCmd = (!hadOrderBefore && pl.hasMoveOrder && targetMatches) ||
                                      (pl.hasMoveOrder && targetMatches &&
                                       (std::fabs(prevTarget.x - pl.moveTarget.x) > 1e-6 ||
                                        std::fabs(prevTarget.z - pl.moveTarget.z) > 1e-6));
            if (changedToCmd) ++out.cov.moveOrdersAccepted;
            else ++out.cov.moveOrdersRejected;
        }

        const bool curGates = sim.debugGatesClosed();
        if (curGates != prevGates) {
            ++out.cov.gateTransitions;
            prevGates = curGates;
        }
    }

    out.finalHash = out.endFrame > 0 ? out.hashes[static_cast<size_t>(out.endFrame - 1)] : 0;
    out.endPlayerX = sim.debugPlayer().pos.x;
    out.endPlayerZ = sim.debugPlayer().pos.z;
    out.gatesClosedAtEnd = sim.debugGatesClosed();
    out.finalDayClockHour = static_cast<int>(std::floor(sim.debugDayClock()));
    return out;
}

int countHashDiffs(const RunResult& a, const RunResult& b, int* firstDiff) {
    if (firstDiff) *firstDiff = -1;
    const int n = std::min(a.endFrame, b.endFrame);
    int diffs = (a.endFrame != b.endFrame) ? std::abs(a.endFrame - b.endFrame) : 0;
    for (int i = 0; i < n; ++i) {
        if (a.hashes[static_cast<size_t>(i)] != b.hashes[static_cast<size_t>(i)]) {
            if (firstDiff && *firstDiff < 0) *firstDiff = i;
            ++diffs;
        }
    }
    if (firstDiff && *firstDiff < 0 && a.endFrame != b.endFrame) *firstDiff = n;
    return diffs;
}

RunResult runWithWitnessPolicy(const std::vector<re::SimCommand>& trace, const CameraPolicy& pol) {
    re::Simulation sim;
    sim.beginRun();

    re::witness::WitnessCamera cam;
    cam.setWorld(&sim.debugWorld());
    cam.setViewport(pol.viewW, pol.viewH);
    const re::Player& p0 = sim.debugPlayer();
    cam.reset({static_cast<float>(p0.pos.x), sim.debugGroundHeight(p0.pos.x, p0.pos.z),
               static_cast<float>(p0.pos.z)},
              pol.yawDeg);

    return runTrace(trace, sim, [&](const re::SimCommand& cmd) {
        sim.step(kStep, cmd);
        (void)sim.drainPresentationEvents();
        const re::Player& pl = sim.debugPlayer();
        cam.setGatesClosed(sim.debugGatesClosed());
        cam.update(kStep,
                   {static_cast<float>(pl.pos.x), sim.debugGroundHeight(pl.pos.x, pl.pos.z),
                    static_cast<float>(pl.pos.z)},
                   pol.manualYawAxis);
    });
}

int runNegativeControl(const CameraPolicy& p1, const CameraPolicy& p2) {
    re::Simulation s1;
    re::Simulation s2;
    s1.beginRun();
    s2.beginRun();

    re::witness::WitnessCamera c1;
    re::witness::WitnessCamera c2;
    c1.setWorld(&s1.debugWorld());
    c2.setWorld(&s2.debugWorld());
    c1.setViewport(p1.viewW, p1.viewH);
    c2.setViewport(p2.viewW, p2.viewH);
    const re::Player& pl1 = s1.debugPlayer();
    const re::Player& pl2 = s2.debugPlayer();
    c1.reset({static_cast<float>(pl1.pos.x), s1.debugGroundHeight(pl1.pos.x, pl1.pos.z),
              static_cast<float>(pl1.pos.z)},
             p1.yawDeg);
    c2.reset({static_cast<float>(pl2.pos.x), s2.debugGroundHeight(pl2.pos.x, pl2.pos.z),
              static_cast<float>(pl2.pos.z)},
             p2.yawDeg);

    auto makeScreenMoveCmd = [](const re::witness::WitnessCamera& cam, float mx, float my) {
        re::SimCommand cmd;
        const Vector3 fwd = cam.forwardXZ();
        const Vector3 right = cam.rightXZ();
        cmd.moveDir = re::dnormalized({fwd.x * my + right.x * mx, fwd.z * my + right.z * mx},
                                      {0.0, 0.0});
        cmd.moveMag = 1.0f;
        return cmd;
    };

    int firstDiff = -1;
    for (int f = 0; f < kNegControlFrames; ++f) {
        s1.step(kStep, makeScreenMoveCmd(c1, 1.0f, 0.5f));
        s2.step(kStep, makeScreenMoveCmd(c2, 1.0f, 0.5f));
        (void)s1.drainPresentationEvents();
        (void)s2.drainPresentationEvents();
        if (s1.stateHash() != s2.stateHash()) {
            firstDiff = f;
            break;
        }
    }
    return firstDiff;
}

}  // namespace

int runProbeCameraIndependence() {
    std::printf("PROBE 9: CAMERA INDEPENDENCE (Witness 3D)\n");
    std::printf("Frames: %d  dt: 1/60 s\n", kTotalFrames);

    CameraPolicy p1;
    p1.name = "P1 (Witness 1280x720 yaw=0deg rate=0)";
    p1.viewW = 1280;
    p1.viewH = 720;
    p1.yawDeg = 0.0f;
    p1.manualYawAxis = 0.0f;

    CameraPolicy p2;
    p2.name = "P2 (Witness 2560x1080 yaw=137deg sweep=0.35)";
    p2.viewW = 2560;
    p2.viewH = 1080;
    p2.yawDeg = 137.0f;
    p2.manualYawAxis = 0.35f;

    const std::vector<re::SimCommand> trace = buildCanonicalTrace();

    std::printf("Running %s ...\n", p1.name);
    const RunResult rP1 = runWithWitnessPolicy(trace, p1);
    std::printf("Running %s ...\n", p2.name);
    const RunResult rP2 = runWithWitnessPolicy(trace, p2);
    std::printf("Running P1 repeat ...\n");
    const RunResult rP1b = runWithWitnessPolicy(trace, p1);

    std::printf("Running standalone re::Simulation ...\n");
    re::Simulation standalone;
    standalone.beginRun();
    const RunResult rSim = runTrace(trace, standalone, [&](const re::SimCommand& cmd) {
        standalone.step(kStep, cmd);
        (void)standalone.drainPresentationEvents();
    });

    int firstDiffP1P2 = -1;
    const int diffsP1P2 = countHashDiffs(rP1, rP2, &firstDiffP1P2);
    int firstDiffRepeat = -1;
    const int diffsRepeat = countHashDiffs(rP1, rP1b, &firstDiffRepeat);
    int firstDiffStandalone = -1;
    const int diffsStandalone = countHashDiffs(rP1, rSim, &firstDiffStandalone);

    const int negFirstDiff = runNegativeControl(p1, p2);

    int passed = 0;
    int failed = 0;
    auto check = [&](const char* label, bool ok) {
        std::printf("[%s] %s\n", ok ? "PASS" : "FAIL", label);
        if (ok) ++passed;
        else ++failed;
    };

    std::printf("\n--- Summary ---\n");
    std::printf("P1 finalHash:         %016llx  frames=%d  stayedPlaying=%d  xRange=[%.2f, %.2f]  endPos=(%.2f, %.2f)  endHour=%d  gatesClosed=%d\n",
                static_cast<unsigned long long>(rP1.finalHash), rP1.endFrame,
                rP1.stayedPlaying ? 1 : 0, rP1.minPlayerX, rP1.maxPlayerX,
                rP1.endPlayerX, rP1.endPlayerZ,
                rP1.finalDayClockHour, rP1.gatesClosedAtEnd ? 1 : 0);
    std::printf("P2 finalHash:         %016llx  diffs_vs_P1=%d  firstDiff=%d\n",
                static_cast<unsigned long long>(rP2.finalHash), diffsP1P2, firstDiffP1P2);
    std::printf("P1 repeat finalHash:  %016llx  diffs_vs_P1=%d  firstDiff=%d\n",
                static_cast<unsigned long long>(rP1b.finalHash), diffsRepeat, firstDiffRepeat);
    std::printf("Standalone finalHash: %016llx  diffs_vs_P1=%d  firstDiff=%d\n",
                static_cast<unsigned long long>(rSim.finalHash), diffsStandalone, firstDiffStandalone);
    std::printf("Negative control (camera-relative WASD, P1 vs P2): firstDiffFrame=%d (of %d)\n",
                negFirstDiff, kNegControlFrames);

    std::printf("\n--- Coverage Counters (P1) ---\n");
    std::printf("  chunkLoads:         %d\n", rP1.cov.chunkLoads);
    std::printf("  chunkEvictions:     %d\n", rP1.cov.chunkEvictions);
    std::printf("  spawns:             %d\n", rP1.cov.spawns);
    std::printf("  enemyHits:          %d\n", rP1.cov.enemyHits);
    std::printf("  projectileHits:     %d (casts=%d)\n", rP1.cov.projectileHits, rP1.cov.casts);
    std::printf("  dodges:             %d\n", rP1.cov.dodges);
    std::printf("  moveOrdersAccepted: %d\n", rP1.cov.moveOrdersAccepted);
    std::printf("  moveOrdersRejected: %d\n", rP1.cov.moveOrdersRejected);
    std::printf("  gateTransitions:    %d\n", rP1.cov.gateTransitions);
    std::printf("  propCountChanges:   %d\n", rP1.cov.propCountChanges);

    std::printf("\n--- Checks ---\n");
    check("all runs stayed in Playing for full trace",
          rP1.stayedPlaying && rP2.stayedPlaying && rP1b.stayedPlaying && rSim.stayedPlaying &&
              rP1.endFrame == kTotalFrames);
    check("camera independence: P1 vs P2 have 0 differing stateHash frames", diffsP1P2 == 0);
    check("repeat determinism: P1 run A vs run B have 0 differing stateHash frames",
          diffsRepeat == 0);
    check("standalone re::Simulation matches P1 on all frames", diffsStandalone == 0);
    check("east walk reached x >= 200 m", rP1.maxPlayerX >= 200.0);
    check("all 10 coverage counters strictly > 0", rP1.cov.allPositive());
    check("negative control diverges under P1 vs P2 (camera-relative WASD)", negFirstDiff >= 0);

    std::printf("PROBE 9 RESULT: %d passed, %d failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}
