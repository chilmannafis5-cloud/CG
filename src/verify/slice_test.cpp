#include "verify/harness.hpp"
#include "verify/verify.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>

#include "sim/simulation.hpp"
#include "world/proof_slice.hpp"
#include "world/world.hpp"

// ---------------------------------------------------------------------------
// Phase 2.1 — Standalone Proof Slice self-test (--test-proof-slice).
//
// Exercises the re-authored ProofHall (Tavern seed 715) on a standalone
// re::Simulation with zero Game, IsoCamera, or viewport dependencies.
// Not part of --smoke (smoke stays at 98 passed, 0 failed).
// ---------------------------------------------------------------------------

namespace {

uint64_t runTraversalAndGetHash(bool& stayedPlaying, bool& crossedIn, bool& crossedOut,
                                double& maxStepDist, double& minX, double& maxX) {
    re::Simulation sim;
    sim.beginRun();
    sim.debugTeleportPlayer(re::kProofHall.exteriorApron.x, re::kProofHall.exteriorApron.z);

    stayedPlaying = true;
    crossedIn = false;
    crossedOut = false;
    maxStepDist = 0.0;
    minX = sim.debugPlayer().pos.x;
    maxX = sim.debugPlayer().pos.x;

    // Phase 1: walk west through the East facade doorway (x = -7.0) to x <= -12.0.
    // Phase 2: walk east back out through the same doorway to x >= -4.5.
    bool headingIn = true;
    constexpr int kMaxSteps = 600;
    const double doorPlaneX = re::kProofHall.doorCenter.x;

    for (int f = 0; f < kMaxSteps; ++f) {
        const re::D2 before = sim.debugPlayer().pos;
        re::SimCommand cmd;
        cmd.moveDir = headingIn ? re::D2{-1.0, 0.0} : re::D2{1.0, 0.0};
        cmd.moveMag = 1.0f;

        sim.step(kStep, cmd);
        (void)sim.drainPresentationEvents();
        if (sim.state() != re::ScreenState::Playing) {
            stayedPlaying = false;
            break;
        }

        const re::D2 after = sim.debugPlayer().pos;
        const double d = re::ddist(before, after);
        if (d > maxStepDist) maxStepDist = d;
        if (after.x < minX) minX = after.x;
        if (after.x > maxX) maxX = after.x;

        if (headingIn && before.x >= doorPlaneX && after.x < doorPlaneX) crossedIn = true;
        if (!headingIn && before.x <= doorPlaneX && after.x > doorPlaneX) crossedOut = true;

        if (headingIn && after.x <= -12.0) {
            headingIn = false;
        } else if (!headingIn && after.x >= -4.5) {
            break;
        }
    }
    return sim.stateHash();
}

}  // namespace

int runProofSliceTest() {
    std::printf("PHASE 2.1: PROOF SLICE SELF-TEST\n");
    int passed = 0;
    int failed = 0;
    auto check = [&](const char* label, bool ok) {
        std::printf("[%s] %s\n", ok ? "PASS" : "FAIL", label);
        if (ok) ++passed;
        else ++failed;
    };

    re::Simulation sim;
    sim.beginRun();
    const re::World& world = sim.debugWorld();

    // 1. Tavern seed 715 exists as ProofHall at (-13.0, 98.0), 12x14, 5.0/3.0, y=-8.0.
    const re::Prop* found = nullptr;
    for (const re::Prop& p : re::villageProps()) {
        if (p.seed == re::ProofHallSpec::kSeed) {
            found = &p;
            break;
        }
    }
    const bool specOk =
        found != nullptr && found->kind == re::PropKind::ProofHall &&
        found->role == static_cast<uint8_t>(re::BuildingRole::Tavern) &&
        std::fabs(found->x - re::kProofHall.center.x) < 1e-6 &&
        std::fabs(found->z - re::kProofHall.center.z) < 1e-6 &&
        std::fabs(found->w - 12.0f) < 1e-4f && std::fabs(found->d - 14.0f) < 1e-4f &&
        std::fabs(found->wallH - 5.0f) < 1e-4f && std::fabs(found->roofH - 3.0f) < 1e-4f;
    check("Tavern seed 715 is ProofHall at (-13, 98), 12x14 m, wallH=5, roofH=3", specOk);

    bool levelTerrace = true;
    const re::D2 levelSamples[] = {
        {-19.0, 91.0}, {-7.0, 91.0}, {-19.0, 105.0}, {-7.0, 105.0},
        {-13.0, 98.0}, {-4.5, 98.0}, {0.0, 98.0},    {0.0, 112.0},
    };
    for (const re::D2& pt : levelSamples) {
        if (std::fabs(world.groundHeight(pt.x, pt.z) - (-8.0f)) > 0.05f) levelTerrace = false;
    }
    check("ProofHall footprint and south avenue sit level at y = -8.0", levelTerrace);

    // 2. All 5 wall slabs, 4 columns, and counter block collision.
    const re::D2 solidPoints[] = {
        {-13.0, 91.2},   // north wall
        {-13.0, 104.8},  // south wall
        {-18.8, 98.0},   // west wall
        {-7.2, 94.0},    // east wall north jamb
        {-7.2, 102.0},   // east wall south jamb
        {-15.8, 94.5},   // column NW
        {-10.2, 94.5},   // column NE
        {-15.8, 101.5},  // column SW
        {-10.2, 101.5},  // column SE
        {-16.8, 98.0},   // counter center
    };
    bool allSolid = true;
    for (const re::D2& pt : solidPoints) {
        if (!re::blockedCircle(world, pt.x, pt.z, 0.0)) allSolid = false;
    }
    check("all 5 walls, 4 columns, and counter block collision", allSolid);

    // Also test far corners against broad-phase cull.
    const bool cornersBlocked = re::blockedCircle(world, -18.8, 91.2, 0.0) &&
                                re::blockedCircle(world, -18.8, 104.8, 0.0) &&
                                re::blockedCircle(world, -7.2, 91.2, 0.0) &&
                                re::blockedCircle(world, -7.2, 104.8, 0.0);
    check("ProofHall far corners block collision (broad-phase cull OK)", cornersBlocked);

    // 3. Exterior apron, doorway centre, and interior idle unobstructed (collision + NavGrid).
    const re::D2 clearPoints[] = {
        re::kProofHall.exteriorApron,
        re::kProofHall.doorCenter,
        re::kProofHall.interiorIdle,
    };
    bool allClear = true;
    for (const re::D2& pt : clearPoints) {
        if (re::blockedCircle(world, pt.x, pt.z, 0.36)) allClear = false;
        if (sim.debugNavBlocked(pt.x, pt.z)) allClear = false;
    }
    check("apron, doorway centre, and interior idle are clear (collision + NavGrid)", allClear);

    // 4. NavGrid continuous path from South Gate through doorway into interiorIdle.
    const bool navPathOk = sim.debugNavReachable(re::D2{0.0, 110.0}, re::kProofHall.interiorIdle);
    check("NavGrid connects South Gate (0, 110) through doorway to interiorIdle", navPathOk);

    // 5. Keep-clear zone has zero wild props after streaming around ProofHall & South Gate.
    sim.debugTeleportPlayer(re::kProofHall.center.x, re::kProofHall.center.z);
    sim.debugTeleportPlayer(re::kProofHall.southGatePos.x, re::kProofHall.southGatePos.z);
    int keepClearWild = 0;
    for (const auto& entry : sim.debugWorld().chunks()) {
        for (const re::Prop& p : entry.second.props) {
            if (p.kind == re::PropKind::ProofHall || p.kind == re::PropKind::Gate ||
                p.kind == re::PropKind::Wall) {
                continue;
            }
            if (re::inProofSliceKeepClear(p.x, p.z)) {
                ++keepClearWild;
            }
        }
    }
    check("zero wild props inside hallKeepClear or streetKeepClear", keepClearWild == 0);

    // 6. Continuous player traversal exterior -> interior -> exterior.
    bool stayedA = false, inA = false, outA = false;
    double maxStepA = 0.0, minXA = 0.0, maxXA = 0.0;
    const uint64_t hashA = runTraversalAndGetHash(stayedA, inA, outA, maxStepA, minXA, maxXA);
    const double maxAllowedStep = 5.3 * static_cast<double>(kStep) + 0.02;
    const bool traversalOk =
        stayedA && inA && outA && minXA <= -12.0 && maxXA >= -4.5 && maxStepA <= maxAllowedStep;
    std::printf("  traversal: in=%d out=%d xRange=[%.2f, %.2f] maxStep=%.4f (limit %.4f)\n",
                inA ? 1 : 0, outA ? 1 : 0, minXA, maxXA, maxStepA, maxAllowedStep);
    check("continuous exterior -> interior -> exterior traversal without jumps", traversalOk);

    // 7. NPC interior rule (Q6): Dusk sends lower-terrace villagers physically inside ProofHall.
    re::Simulation npcSim;
    npcSim.beginRun();
    npcSim.debugClearEnemies();
    npcSim.debugSetClock(17.5f);
    npcSim.debugFastForwardVillage(120.0f);
    int villagersInHall = 0;
    for (const re::Villager& v : npcSim.debugVillagers()) {
        if (!v.inside && re::insideProofHallInterior(v.pos.x, v.pos.z, 0.0)) {
            ++villagersInHall;
        }
    }
    std::printf("  dusk NPCs physically inside ProofHall (visible, !v.inside): %d\n",
                villagersInHall);
    check("Dusk sends >= 1 lower-terrace villager physically inside ProofHall",
          villagersInHall >= 1 && npcSim.debugProofHallBuildingIdx() >= 0);

    // 8. Enemy outside South Gate; gate open vs closed collision.
    re::Simulation gateSim;
    gateSim.beginRun();
    gateSim.debugClearEnemies();
    gateSim.debugSpawnEnemyAt(0.0, 116.0, 1);
    const bool enemyAlive =
        gateSim.debugEnemyCount() == 1 && gateSim.debugLastEnemy() != nullptr &&
        gateSim.debugLastEnemy()->alive && !re::blockedCircle(gateSim.debugWorld(), 0.0, 116.0, 0.0);
    const bool gateOpenClear = !re::blockedCircle(gateSim.debugWorld(), 0.0, 112.5, 0.36);
    re::World closedWorld(gateSim.debugWorld().seed());
    closedWorld.setGatesClosed(true);
    const bool gateClosedBlocks = re::blockedCircle(closedWorld, 0.0, 112.5, 0.36);
    check("enemy spawns walkable outside South Gate and gate toggles collision",
          enemyAlive && gateOpenClear && gateClosedBlocks);

    // 9. Deterministic traversal replay.
    bool stayedB = false, inB = false, outB = false;
    double maxStepB = 0.0, minXB = 0.0, maxXB = 0.0;
    const uint64_t hashB = runTraversalAndGetHash(stayedB, inB, outB, maxStepB, minXB, maxXB);
    check("traversal replays deterministically (identical stateHash)", hashA == hashB);

    std::printf("SLICE TEST RESULT: %d passed, %d failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}
