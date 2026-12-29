#include "verify/harness.hpp"
#include "verify/verify.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <unordered_set>
#include <vector>

// ---------------------------------------------------------------------------
// Phase 2.0b — Probe 9: Camera Independence
//
// Replays a single frozen deterministic canonical world-space SimCommand trace
// (25,000 fixed 1/60 s steps) under two contrasting camera policies (P1 vs P2),
// a repeat of P1, and a standalone re::Simulation instance. All must match
// stateHash() on every single frame (0 differing frames). A negative control
// feeds raw screen-space InputFrames through Game::update() under P1 vs P2
// and MUST diverge.
//
// Not part of --smoke (smoke stays at 98 passed, 0 failed).
// ---------------------------------------------------------------------------

namespace {

constexpr int kTotalFrames = 25000;
constexpr int kNegControlFrames = 120;

struct CameraPolicy {
    const char* name = "";
    re::CameraMode mode = re::CameraMode::Locked;
    float viewW = 1280.0f;
    float viewH = 720.0f;
    re::D2 rtsCenter{0.0, 0.0};
    float yawRad = 0.0f;
    float zoom = 1.28f;
    re::InputFrame viewInput{};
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

// Fixed-frame simulation-only setup events (no camera/viewport/debugSetPlayer).
void applyScheduledSimSetup(re::Simulation& sim, int frame) {
    // Ensure paid guards at Dusk so gates reliably close at Night (22:00).
    if (frame == 10) {
        sim.debugSetTreasuryStones(10);
    }
    // Hound #1 close-east of spawn for guard/block, dodge, and melee slash.
    if (frame == 20) {
        sim.debugSpawnEnemyAt(re::SPAWN_X + 2.1, re::SPAWN_Z, 1);
    }
    // Hound #2 medium-east of spawn for ranged Moonlight Gu projectile hit.
    if (frame == 280) {
        sim.debugSpawnEnemyAt(sim.debugPlayer().pos.x + 4.0, sim.debugPlayer().pos.z, 1);
    }
    // Keep player alive across wild encounters with identical fixed-frame heals.
    if (frame >= 500 && frame % 120 == 0) {
        sim.debugRestorePlayer();
    }
}

// Records a frozen world-space SimCommand trace (zero screen coordinates,
// camera positions, viewports, yaw, zoom, or camera modes). The resulting
// array is replayed verbatim into P1, P2, P1-repeat, and standalone Simulation.
std::vector<re::SimCommand> buildCanonicalTrace() {
    std::vector<re::SimCommand> trace(kTotalFrames);
    re::Simulation sim;
    sim.beginRun();

    // Pure world-space waypoints steering from spawn clear of village houses,
    // straight out the open East Gate (150, 0) past x = 205, and back inside.
    const re::D2 waypoints[] = {
        {-0.8, 10.0},   // exit south between training posts
        {0.5, 19.0},    // pass west of House (2.5, 15.5)
        {0.5, 28.0},    // enter clear mid-terrace lane north of tier edge 37.5
        {35.0, 28.0},   // east clear of village core
        {35.0, 0.0},    // align with open East Gate (150, 0)
        {210.0, 0.0},   // out past x = 200 into wilderness
        {35.0, 0.0},    // return back inside the village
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
            // 1. Guard / parry against Hound #1.
            cmd.guardHeld = true;
            cmd.hasAim = true;
            cmd.aimPoint = {re::SPAWN_X + 2.1, re::SPAWN_Z};
        } else if (f == 150) {
            // 2. Dodge west along a world-space vector.
            cmd.moveDir = {-1.0, 0.0};
            cmd.moveMag = 1.0f;
            cmd.dodgePressed = true;
        } else if (f >= 180 && f < 210) {
            // 3a. Approach Hound #1.
            cmd.moveDir = {1.0, 0.0};
            cmd.moveMag = 1.0f;
        } else if (f == 215 || f == 238 || f == 261) {
            // 3b. Melee slash toward nearest alive enemy (or east).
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
            // 4. Cast Moonlight Gu at Hound #2 (world position).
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
            // 5. Interact attempt near spawn/village.
            cmd.interactPressed = true;
        } else if (f == 450) {
            // 6a. Accepted RTS-style move order to an open spot.
            cmd.issueMoveOrder = true;
            cmd.moveOrderTarget = {0.0, 1.5};
        } else if (f == 520) {
            // 6b. Rejected RTS-style move order into solid East Wall.
            cmd.issueMoveOrder = true;
            cmd.moveOrderTarget = {150.0, 12.0};
        } else if (f == 560) {
            cmd.cancelMoveOrder = true;
        } else if (f >= 650 && wpIdx < kWaypointCount) {
            // 7. World-space waypoint walk out past x = 200 and back inside.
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
                    // Perpendicular world-space sidestep around small obstacles/trees.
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

        // Snapshot enemies and in-flight projectiles before step (cleanupEntities
        // runs at the end of step() and removes hit projectiles immediately).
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

        // Chunk loads / evictions.
        std::unordered_set<uint64_t> curChunks;
        for (const auto& entry : sim.debugWorld().chunks()) {
            curChunks.insert(entry.first);
            if (prevChunks.count(entry.first) == 0) ++out.cov.chunkLoads;
        }
        for (uint64_t ck : prevChunks) {
            if (curChunks.count(ck) == 0) ++out.cov.chunkEvictions;
        }
        prevChunks.swap(curChunks);

        // Prop count changes.
        const int curPropCount = sim.debugPropCount();
        if (curPropCount != prevPropCount) {
            ++out.cov.propCountChanges;
            prevPropCount = curPropCount;
        }

        // Wild/chunk spawns or scheduled enemy additions.
        const auto& enemies = sim.debugEnemies();
        if (static_cast<int>(enemies.size()) > enemiesBeforeStep) {
            out.cov.spawns += static_cast<int>(enemies.size()) - enemiesBeforeStep;
        }

        // Enemy HP drops -> enemyHits.
        const size_t minE = std::min(prevEnemyHp.size(), enemies.size());
        bool anyEnemyDamagedThisFrame = false;
        for (size_t i = 0; i < minE; ++i) {
            if (enemies[i].hp < prevEnemyHp[i] - 1e-3f) {
                ++out.cov.enemyHits;
                anyEnemyDamagedThisFrame = true;
            }
        }

        // Casts and projectile impacts (cleanupEntities erases dead projectiles
        // at the end of step(), so detect an early in-flight disappearance on a
        // frame where an enemy took damage).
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

        // Dodges.
        const int curDodges = sim.debugDodges();
        if (curDodges > prevDodges) {
            out.cov.dodges += (curDodges - prevDodges);
            prevDodges = curDodges;
        }

        // Move orders accepted / rejected.
        if (cmd.issueMoveOrder) {
            const bool targetMatches =
                std::fabs(pl.moveTarget.x - cmd.moveOrderTarget.x) < 1e-6 &&
                std::fabs(pl.moveTarget.z - cmd.moveOrderTarget.z) < 1e-6;
            const bool changedToCmd = (!hadOrderBefore && pl.hasMoveOrder && targetMatches) ||
                                      (pl.hasMoveOrder && targetMatches &&
                                       (std::fabs(prevTarget.x - pl.moveTarget.x) > 1e-6 ||
                                        std::fabs(prevTarget.z - pl.moveTarget.z) > 1e-6));
            if (changedToCmd) {
                ++out.cov.moveOrdersAccepted;
            } else {
                ++out.cov.moveOrdersRejected;
            }
        }

        // Gate transitions.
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

RunResult runGameWithPolicy(const std::vector<re::SimCommand>& trace, const CameraPolicy& pol) {
    re::Game game;
    game.init(false);
    game.startRunHeadless();
    game.setCameraPolicy(pol.mode, pol.viewW, pol.viewH, pol.rtsCenter, pol.yawRad, pol.zoom);
    RunResult res = runTrace(trace, game, [&](const re::SimCommand& cmd) {
        game.stepCanonical(kStep, cmd, pol.viewInput);
    });
    game.shutdown();
    return res;
}

int runNegativeControl(const CameraPolicy& p1, const CameraPolicy& p2) {
    re::Game g1;
    re::Game g2;
    g1.init(false);
    g2.init(false);
    g1.startRunHeadless();
    g2.startRunHeadless();
    g1.setCameraPolicy(p1.mode, p1.viewW, p1.viewH, p1.rtsCenter, p1.yawRad, p1.zoom);
    g2.setCameraPolicy(p2.mode, p2.viewW, p2.viewH, p2.rtsCenter, p2.yawRad, p2.zoom);

    int firstDiff = -1;
    for (int f = 0; f < kNegControlFrames; ++f) {
        re::InputFrame in;
        in.moveX = 1.0f;
        in.moveY = 0.5f;
        in.mouse = {900.0f, 300.0f};
        in.attackPressed = (f == 15);
        in.rmbPressed = (f == 30);
        g1.update(kStep, in);
        g2.update(kStep, in);
        if (g1.stateHash() != g2.stateHash()) {
            firstDiff = f;
            break;
        }
    }
    g1.shutdown();
    g2.shutdown();
    return firstDiff;
}

}  // namespace

int runProbeCameraIndependence() {
    std::printf("PROBE 9: CAMERA INDEPENDENCE\n");
    std::printf("Frames: %d  dt: 1/60 s\n", kTotalFrames);

    CameraPolicy p1;
    p1.name = "P1 (Locked 1280x720 yaw=0deg zoom=1.28 shake=on)";
    p1.mode = re::CameraMode::Locked;
    p1.viewW = 1280.0f;
    p1.viewH = 720.0f;
    p1.rtsCenter = {0.0, 0.0};
    p1.yawRad = 0.0f;
    p1.zoom = 1.28f;

    CameraPolicy p2;
    p2.name = "P2 (RTS (500,-500) 2560x1080 yaw=137deg zoom=0.55 shake=on)";
    p2.mode = re::CameraMode::Rts;
    p2.viewW = 2560.0f;
    p2.viewH = 1080.0f;
    p2.rtsCenter = {500.0, -500.0};
    p2.yawRad = 137.0f * (re::PI / 180.0f);
    p2.zoom = 0.55f;
    // Active camera-only pan/rotate input to stress-test isolation.
    p2.viewInput.moveX = 0.7f;
    p2.viewInput.moveY = -0.4f;
    p2.viewInput.rotateAxis = 1.0f;

    const std::vector<re::SimCommand> trace = buildCanonicalTrace();

    std::printf("Running %s ...\n", p1.name);
    const RunResult rP1 = runGameWithPolicy(trace, p1);
    std::printf("Running %s ...\n", p2.name);
    const RunResult rP2 = runGameWithPolicy(trace, p2);
    std::printf("Running P1 repeat ...\n");
    const RunResult rP1b = runGameWithPolicy(trace, p1);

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
    std::printf("Negative control (raw screen-space InputFrame, P1 vs P2): firstDiffFrame=%d (of %d)\n",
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
    check("negative control diverges under P1 vs P2 (screen-space InputFrame)",
          negFirstDiff >= 0);

    std::printf("PROBE 9 RESULT: %d passed, %d failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}
