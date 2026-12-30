#include "verify/harness.hpp"
#include "verify/verify.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

#include "witness/witness_camera.hpp"
#include "witness/witness_scene.hpp"
#include "world/village_layout.hpp"

using re::ALTAR_X;
using re::ALTAR_Z;
using re::D2;
using re::Enemy;
using re::EnemyState;
using re::ScreenState;
using re::SimCommand;
using re::Simulation;
using re::ddist;
using re::witness::WitnessCamera;
using re::witness::WitnessMetrics;
using re::witness::WitnessScene;

// ---------------------------------------------------------------------------
// Smoke test: deterministic headless simulation + True 3D Witness TPP render
// ---------------------------------------------------------------------------

int runSmoke() {
    Checker ck;
    Simulation sim;
    SimScript s{sim};
    WitnessCamera cam;
    WitnessScene scene;
    ck.check(scene.init(), "Witness 3D dual shader scene initializes cleanly");

    double worldTime = 0.0;
    auto syncAndRender = [&]() {
        const re::Player& pl = sim.debugPlayer();
        const float gy = sim.debugGroundHeight(pl.pos.x, pl.pos.z);
        cam.setWorld(&sim.debugWorld());
        cam.setViewport(1280, 720);
        cam.setGatesClosed(sim.debugGatesClosed());
        cam.reset({static_cast<float>(pl.pos.x), gy, static_cast<float>(pl.pos.z)}, 20.0f);
        renderWitnessSmokeFrame(scene, cam, sim, worldTime);
        worldTime += static_cast<double>(kStep);
    };

    // --- Title --------------------------------------------------------------
    sim.resetTitle();
    s.idle(12);
    ck.check(sim.state() == ScreenState::Title, "boots to Title screen");
    ck.check(sim.debugChunkCount() > 0 && sim.debugChunkCount() <= 121,
             "title loads chunks inside the 121-chunk budget (" +
                 std::to_string(sim.debugChunkCount()) + ")");
    ck.check(sim.debugPropCount() > 20,
             "title generates village props (" + std::to_string(sim.debugPropCount()) + ")");
    syncAndRender();

    // --- Begin run ----------------------------------------------------------
    s.beginRun();
    s.idle(42);
    ck.check(sim.state() == ScreenState::Playing, "beginRun starts a run");
    ck.check(sim.debugPickupCount() >= 4,
             "village spawns at least 4 Primeval Stone pickups (" +
                 std::to_string(sim.debugPickupCount()) + ")");
    ck.check(sim.debugPropCount() > 0,
             "village props exist after reset (" + std::to_string(sim.debugPropCount()) + ")");
    ck.check(sim.debugChunkCount() > 0 && sim.debugChunkCount() <= 121,
             "run chunks inside budget (" + std::to_string(sim.debugChunkCount()) + ")");
    syncAndRender();

    // --- World-space movement -----------------------------------------------
    {
        const D2 p0 = sim.debugPlayer().pos;
        SimCommand mv;
        mv.moveDir = {1.0, 0.0};
        mv.moveMag = 1.0f;
        for (int i = 0; i < 24; ++i) s.step(mv);
        const float moved = re::ddist(p0, sim.debugPlayer().pos);
        ck.check(moved > 0.6f, "world-space movement advances player with damped acceleration (" +
                                   std::to_string(moved) + " units)");
    }

    // --- Pickup magnetism ---------------------------------------------------
    {
        const int before = sim.debugStones();
        sim.debugTeleportPlayer(5.0, 4.1);
        s.idle(46);
        ck.check(sim.debugStones() > before,
                 "walking near the village stone at (5.4, 4.1) collects it (" +
                     std::to_string(sim.debugStones()) + " stones)");
    }

    // --- Slash combat -------------------------------------------------------
    {
        sim.debugTeleportPlayer(-0.6, 2.6);
        sim.debugRestorePlayer();
        s.idle(4);
        const int killsBefore = sim.debugKills();
        const int enemiesBefore = sim.debugEnemyCount();
        sim.debugSpawnEnemyAt(1.55, 2.6, 1);
        ck.check(sim.debugEnemyCount() == enemiesBefore + 1 && sim.debugLastEnemy() != nullptr,
                 "debug spawn adds a Bloodfang Hound");
        for (int swing = 0;
             swing < 6 && sim.debugLastEnemy() != nullptr && sim.debugLastEnemy()->alive;
             ++swing) {
            Enemy* hound = sim.debugLastEnemy();
            SimCommand af;
            af.hasAim = true;
            af.aimPoint = hound->pos;
            af.attackPressed = true;
            s.step(af);
            SimCommand hold;
            hold.hasAim = true;
            hold.aimPoint = hound->pos;
            for (int i = 0; i < 24; ++i) s.step(hold);
        }
        ck.check(sim.debugKills() == killsBefore + 1,
                 "Crescent Sabre slashes kill a Bloodfang Hound (kills " +
                     std::to_string(sim.debugKills()) + ")");
    }

    // --- Moonlight Gu along a Bezier ---------------------------------------
    {
        sim.debugTeleportPlayer(-0.6, 2.6);
        sim.debugRestorePlayer();
        s.idle(4);
        const int killsBefore = sim.debugKills();
        sim.debugSpawnEnemyAt(1.75, 2.6, 1);
        Enemy* hound = sim.debugLastEnemy();
        {
            SimCommand af;
            af.hasAim = true;
            af.aimPoint = hound->pos;
            af.attackPressed = true;
            s.step(af);
        }
        s.idle(24);
        const float essBefore = sim.debugPlayer().essence;
        SimCommand cast;
        cast.hasAim = true;
        cast.aimPoint = {7.0, 2.6};
        cast.castPressed = true;
        s.step(cast);
        ck.check(sim.debugProjectileCount() > 0, "Q launches a Moonlight Gu projectile");
        ck.check(sim.debugPlayer().essence < essBefore - 10.0f,
                 "Moonlight Gu spends 15 primeval essence (essence now " +
                     std::to_string(sim.debugPlayer().essence) + ")");
        SimCommand hold;
        hold.hasAim = true;
        hold.aimPoint = {7.0, 2.6};
        for (int i = 0; i < 85 && sim.debugKills() == killsBefore; ++i) s.step(hold);
        ck.check(sim.debugKills() == killsBefore + 1,
                 "Moonlight Gu hits and finishes the wounded hound");
    }

    // --- Dodge roll ---------------------------------------------------------
    {
        sim.debugRestorePlayer();
        sim.debugTeleportPlayer(-0.6, 2.6);
        s.idle(2);
        const D2 p0 = sim.debugPlayer().pos;
        const float stamina0 = sim.debugPlayer().stamina;
        SimCommand df;
        df.moveDir = {1.0, 0.0};
        df.moveMag = 1.0f;
        df.dodgePressed = true;
        s.step(df);
        ck.check(sim.debugPlayer().rolling, "Shift/Space starts a dodge roll");
        ck.check(sim.debugPlayer().stamina <= stamina0 - 29.0f,
                 "dodge spends 30 stamina (stamina now " +
                     std::to_string(sim.debugPlayer().stamina) + ")");
        s.idle(27);
        const float rolled = re::ddist(p0, sim.debugPlayer().pos);
        ck.check(rolled > 2.0f, "dodge follows its Bezier path away from danger (" +
                                    std::to_string(rolled) + " units)");
        ck.check(!sim.debugPlayer().rolling, "dodge completes within its roll duration");
        ck.check(sim.debugPlayer().stamina < stamina0 - 15.0f,
                 "stamina stays spent during its regeneration delay");
    }

    // --- Guard: hold RMB ----------------------------------------------------
    {
        sim.debugRestorePlayer();
        sim.debugTeleportPlayer(-0.6, 2.6);
        s.idle(2);
        SimCommand guard;
        guard.hasAim = true;
        guard.aimPoint = {1.35, 2.6};
        guard.guardHeld = true;
        s.step(guard);
        ck.check(sim.debugPlayer().blocking, "holding RMB raises the guard");

        sim.debugSpawnEnemyAt(1.35, 2.6, 1);
        const float hp0 = sim.debugPlayer().hp;
        const float st0 = sim.debugPlayer().stamina;
        for (int i = 0; i < 74; ++i) s.step(guard);
        ck.check(sim.debugPlayer().hp > hp0 - 16.0f,
                 "a guarded hit deals only chip damage (" +
                     std::to_string(hp0 - sim.debugPlayer().hp) + ")");
        ck.check(sim.debugPlayer().stamina < st0 - 5.0f, "guarding a hit drains stamina");

        sim.debugPlayer().stamina = 4.0f;
        bool broke = false;
        for (int i = 0; i < 240 && !broke; ++i) {
            s.step(guard);
            broke = sim.debugPlayer().guardBreakT > 0.0f;
        }
        ck.check(broke, "a hit beyond the guard's stamina breaks it");

        sim.debugPlayer().hp = 100.0f;
        sim.debugPlayer().stamina = 100.0f;
        bool parried = false;
        for (int i = 0; i < 260 && !parried; ++i) {
            const Enemy* hound = sim.debugLastEnemy();
            const bool lateWindup = hound != nullptr && hound->alive &&
                                    hound->state == EnemyState::Windup &&
                                    hound->stateT > hound->windupDur - 0.10f;
            SimCommand f;
            f.hasAim = true;
            f.aimPoint = hound ? hound->pos : D2{1.35, 2.6};
            f.guardHeld = lateWindup;
            s.step(f);
            hound = sim.debugLastEnemy();
            parried = hound != nullptr && hound->state == EnemyState::Recover && hound->stateT < 0.0f;
        }
        ck.check(parried, "guarding within the parry window staggers the attacker");
    }

    // --- Grounded DS2 movement, input buffer, two-phase roll & lock-on ------
    {
        // 1. Input buffer during dodge roll.
        sim.debugClearEnemies();
        sim.debugRestorePlayer();
        sim.debugTeleportPlayer(-0.6, 2.6);
        s.idle(2);
        SimCommand startRoll;
        startRoll.moveDir = {1.0, 0.0};
        startRoll.moveMag = 1.0f;
        startRoll.dodgePressed = true;
        s.step(startRoll);
        s.idle(13);  // rollT ~= 0.233s (within 0.25s of roll completion)
        const uint32_t serial0 = sim.debugPlayer().attackSerial;
        SimCommand bufAtk;
        bufAtk.attackPressed = true;
        s.step(bufAtk);
        const bool buffered = sim.debugBufferedAction() == re::BufferedAction::Attack;
        s.idle(12);
        ck.check(buffered && sim.debugPlayer().attackSerial == serial0 + 1 &&
                     sim.debugBufferedAction() == re::BufferedAction::None,
                 "0.25s input buffer queues slash during dodge and fires on recovery");

        // 2. Two-phase dodge roll (early i-frames, late vulnerable recovery).
        // Roll South against the terrace cliff at (10.0, 37.5) so the player stays
        // in front of the hound's jaws through the entire roll animation.
        sim.debugClearEnemies();
        sim.debugRestorePlayer();
        sim.debugTeleportPlayer(10.0, 36.8);
        s.idle(2);
        sim.debugSpawnEnemyAt(10.0, 34.9, 1);  // Bloodfang Hound: windupDur = 0.50s
        bool earlyInvuln = false;
        bool lateRecoveryHit = false;
        int guard = 0;
        while (guard++ < 120) {
            const Enemy* hound = sim.debugLastEnemy();
            if (hound != nullptr && hound->state == EnemyState::Windup &&
                hound->stateT >= 0.22f) {
                break;
            }
            s.idle(1);
        }
        const float hpBeforeRoll = sim.debugPlayer().hp;
        SimCommand rollIntoCliff;
        rollIntoCliff.moveDir = {0.0, 1.0};
        rollIntoCliff.moveMag = 1.0f;
        rollIntoCliff.dodgePressed = true;
        s.step(rollIntoCliff);
        for (int i = 0; i < 24; ++i) {
            const auto& pl = sim.debugPlayer();
            if (pl.rolling && pl.rollT < 0.20f && pl.invuln > 0.0f) earlyInvuln = true;
            if (pl.rolling && pl.rollT >= 0.24f && pl.hp < hpBeforeRoll) lateRecoveryHit = true;
            s.idle(1);
        }
        ck.check(earlyInvuln && lateRecoveryHit && sim.debugPlayer().pos.z < 37.5,
                 "two-phase dodge roll has early i-frames, vulnerable late recovery, and no cliff tunnel (early=" +
                     std::to_string(earlyInvuln ? 1 : 0) +
                     " lateHit=" + std::to_string(lateRecoveryHit ? 1 : 0) +
                     " z=" + std::to_string(sim.debugPlayer().pos.z) +
                     " dmg=" + std::to_string(hpBeforeRoll - sim.debugPlayer().hp) + ")");

        // 3. Grounded pivot inertia.
        sim.debugClearEnemies();
        sim.debugRestorePlayer();
        sim.debugTeleportPlayer(-0.6, 2.6);
        SimCommand goEast;
        goEast.moveDir = {1.0, 0.0};
        goEast.moveMag = 1.0f;
        for (int i = 0; i < 18; ++i) s.step(goEast);
        const float eastVx = sim.debugPlayer().vel.x;
        SimCommand goWest;
        goWest.moveDir = {-1.0, 0.0};
        goWest.moveMag = 1.0f;
        for (int i = 0; i < 3; ++i) s.step(goWest);
        ck.check(eastVx > 4.0f && sim.debugPlayer().vel.x > 0.0f,
                 "grounded pivot inertia decelerates reversals (" + std::to_string(eastVx) +
                     " -> " + std::to_string(sim.debugPlayer().vel.x) + ")");

        // 4. Grounded swing commitment.
        sim.debugRestorePlayer();
        sim.debugTeleportPlayer(-0.6, 2.6);
        SimCommand swingMove = goEast;
        swingMove.attackPressed = true;
        s.step(swingMove);
        for (int i = 0; i < 7; ++i) s.step(goEast);
        const float swingSpeed = re::length(sim.debugPlayer().vel);
        ck.check(sim.debugPlayer().attackAnim > 0.0f && swingSpeed < 3.0f,
                 "swing commitment damps movement speed during attack (" +
                     std::to_string(swingSpeed) + " m/s)");

        // 5. Canonical lock-on toggle, strafe facing, and auto-clear on death.
        sim.debugClearEnemies();
        sim.debugRestorePlayer();
        sim.debugTeleportPlayer(-0.6, 2.6);
        sim.debugSpawnEnemyAt(5.4, 2.6, 1);
        SimCommand lockCmd;
        lockCmd.toggleLockOn = true;
        s.step(lockCmd);
        const bool lockedOn = sim.debugHasLockOn();
        SimCommand strafeN;
        strafeN.moveDir = {0.0, -1.0};
        strafeN.moveMag = 1.0f;
        for (int i = 0; i < 20; ++i) s.step(strafeN);
        const D2 lockPos = sim.debugLockOnPos();
        const float aimDiff = std::fabs(
            re::angleDelta(sim.debugPlayer().facing,
                           re::dangle(lockPos - sim.debugPlayer().pos)));
        for (int attempt = 0; attempt < 4 && sim.debugHasLockOn(); ++attempt) {
            const D2 ep = sim.debugLockOnPos();
            sim.debugTeleportPlayer(ep.x - 1.2, ep.z);
            sim.debugRestorePlayer();
            SimCommand slash;
            slash.attackPressed = true;
            s.step(slash);
            s.idle(24);
        }
        ck.check(lockedOn && aimDiff < 0.35f && !sim.debugHasLockOn(),
                 "lock-on tracks target while strafing and auto-clears on death");
    }

    // --- Classless loadout/apparatus & Rank 1-5 perception gulf (Phase 3.5b) -
    {
        // 1. Starter loadout preserves baseline movement/combat.
        s.beginRun();
        const re::LoadoutSummary& startLs = sim.debugLoadoutSummary();
        ck.check(sim.debugPlayerRank() == 1 &&
                     sim.debugLoadout().hasCapability(re::CapabilityFlag::Melee) &&
                     sim.debugLoadout().hasCapability(re::CapabilityFlag::Arcane) &&
                     std::fabs(startLs.effectiveAgility - 1.0f) < 1e-4f &&
                     !startLs.overburdened && !startLs.overstrained && !startLs.essenceStarved,
                 "starter cultivator loadout keeps Rank 1, Melee|Arcane, and 1.0x agility");

        // 2. Classless unlimited apparatus + weight/strain tradeoffs.
        re::EquipmentModule plate;
        plate.id = 10u;
        plate.slot = re::ModuleSlot::Armor;
        plate.pathTagId = re::pathTag("iron");
        plate.name = "Iron Carapace";
        plate.rank = 1;
        plate.weight = 34.0f;
        plate.strainCost = 20.0f;
        sim.debugEquipModule(plate);

        re::EquipmentModule bow;
        bow.id = 11u;
        bow.slot = re::ModuleSlot::Weapon;
        bow.pathTagId = re::pathTag("wind");
        bow.name = "Recurve Bow";
        bow.rank = 1;
        bow.weight = 3.0f;
        bow.capabilities = static_cast<uint32_t>(re::CapabilityFlag::Ranged);
        sim.debugEquipModule(bow);

        re::EquipmentModule summonGu;
        summonGu.id = 12u;
        summonGu.slot = re::ModuleSlot::Apparatus;
        summonGu.pathTagId = re::pathTag("beast");
        summonGu.name = "Rank 3 Beast Summon Gu";
        summonGu.rank = 3;
        summonGu.essenceUpkeep = 40.0f;
        summonGu.strainCost = 45.0f;
        summonGu.capabilities = static_cast<uint32_t>(re::CapabilityFlag::Summon);
        sim.debugEquipModule(summonGu);

        const re::LoadoutSummary& heavyLs = sim.debugLoadoutSummary();
        const bool allVerbs = sim.debugLoadout().hasCapability(re::CapabilityFlag::Melee) &&
                              sim.debugLoadout().hasCapability(re::CapabilityFlag::Ranged) &&
                              sim.debugLoadout().hasCapability(re::CapabilityFlag::Summon) &&
                              sim.debugLoadout().hasCapability(re::CapabilityFlag::Arcane);
        sim.debugClearEnemies();
        sim.debugRestorePlayer();
        sim.debugTeleportPlayer(-0.6, 2.6);
        SimCommand walkEast;
        walkEast.moveDir = {1.0, 0.0};
        walkEast.moveMag = 1.0f;
        for (int i = 0; i < 18; ++i) s.step(walkEast);
        ck.check(allVerbs && heavyLs.overburdened && heavyLs.overstrained &&
                     heavyLs.effectiveAgility < 0.70f && sim.debugPlayer().vel.x < 3.5f,
                 "classless apparatus mixes all verbs with weight/strain slowdown (agi=" +
                     std::to_string(heavyLs.effectiveAgility) + " vx=" +
                     std::to_string(sim.debugPlayer().vel.x) + ")");

        // 3. Equipment-driven verb gating: toggling Moonlight Gu disables/restores cast.
        s.beginRun();
        sim.debugClearEnemies();
        sim.debugRestorePlayer();
        sim.debugSetModuleActive(3u, false);
        SimCommand castCmd;
        castCmd.hasAim = true;
        castCmd.aimPoint = {6.0, 2.6};
        castCmd.castPressed = true;
        s.step(castCmd);
        const int projOff = sim.debugProjectileCount();
        sim.debugSetModuleActive(3u, true);
        s.step(castCmd);
        const int projOn = sim.debugProjectileCount();
        ck.check(projOff == 0 && projOn > 0,
                 "Moonlight Gu toggle gates Arcane cast cleanly (off=" + std::to_string(projOff) +
                     " on=" + std::to_string(projOn) + ")");

        // 4. Qualitative Rank perception math.
        const re::TierPerception p12 = re::resolveTierPerception(1, 2);
        const re::TierPerception p35 = re::resolveTierPerception(3, 5);
        const re::TierPerception u34 = re::resolveTierPerception(3, 4, 0.8f);
        const re::TierPerception u35 = re::resolveTierPerception(3, 5, 0.8f);
        ck.check(p12.telegraphClarity < 0.7f && p12.auraPressure > 0.35f &&
                     p12.damageToSubjectScale < 0.6f &&
                     p35.telegraphClarity < 0.7f && p35.auraPressure > 0.35f &&
                     p35.damageToSubjectScale < 0.6f &&
                     u34.upsetChance > u35.upsetChance,
                 "Rank 1-5 perception gulf scales clarity, pressure, resistance, and upset chance");

        // 5. Live Rank-gap combat & oppressive aura pressure.
        s.beginRun();
        sim.debugClearEnemies();
        sim.debugRestorePlayer();
        sim.debugTeleportPlayer(-0.6, 2.6);
        sim.debugSpawnEnemyAt(1.30, 2.6, 1, 3);  // Rank 3 Bloodfang Hound
        s.idle(15);
        const float r1Pressure = sim.debugAuraPressure();
        Enemy* r3Hound = sim.debugLastEnemy();
        const float hHp0 = r3Hound ? r3Hound->hp : 0.0f;
        SimCommand slash;
        slash.hasAim = true;
        slash.aimPoint = r3Hound ? r3Hound->pos : D2{1.30, 2.6};
        slash.attackPressed = true;
        s.step(slash);
        const float playerDmgDealt = hHp0 - (r3Hound ? r3Hound->hp : 0.0f);
        // Let the Rank 3 hound strike the Rank 1 player.
        const float pHp0 = sim.debugPlayer().hp;
        for (int i = 0; i < 90 && sim.debugPlayer().hp >= pHp0; ++i) s.idle(1);
        const float houndDmgDealt = pHp0 - sim.debugPlayer().hp;
        ck.check(r1Pressure > 0.5f && playerDmgDealt > 0.0f && playerDmgDealt < 12.0f &&
                     houndDmgDealt > 25.0f,
                 "Rank 1 vs Rank 3 imposes aura pressure and asymmetric damage (p=" +
                     std::to_string(r1Pressure) + " deal=" + std::to_string(playerDmgDealt) +
                     " take=" + std::to_string(houndDmgDealt) + ")");

        // 6. Progression makes the formerly invincible enemy readable.
        sim.debugSetPlayerRank(3);
        sim.debugRestorePlayer();
        sim.debugClearEnemies();
        sim.debugTeleportPlayer(-0.6, 2.6);
        sim.debugSpawnEnemyAt(1.30, 2.6, 1, 3);
        s.idle(60);
        const float r3Pressure = sim.debugAuraPressure();
        Enemy* r3Hound2 = sim.debugLastEnemy();
        const float hHp1 = r3Hound2 ? r3Hound2->hp : 0.0f;
        slash.aimPoint = r3Hound2 ? r3Hound2->pos : D2{1.30, 2.6};
        s.step(slash);
        const float equalDmgDealt = hHp1 - (r3Hound2 ? r3Hound2->hp : 0.0f);
        ck.check(r3Pressure < 0.05f && equalDmgDealt >= 25.0f,
                 "advancing to Rank 3 clears aura pressure and restores full damage (p=" +
                     std::to_string(r3Pressure) + " deal=" + std::to_string(equalDmgDealt) + ")");

        // Reset cleanly back to Rank 1 starter state before Forensics checks.
        s.beginRun();
    }

    // --- Forensics, Tamper Scars & Epistemic Rumor Network (Phase 3.6) ------
    {
        // 1. Moonlight Gu cast leaves a Metaphysical trace detectable by tracker.
        sim.debugClearEnemies();
        sim.debugRestorePlayer();
        sim.debugTeleportPlayer(-0.6, 2.6);
        SimCommand castTrace;
        castTrace.hasAim = true;
        castTrace.aimPoint = {5.0, 2.6};
        castTrace.castPressed = true;
        s.step(castTrace);
        const auto metaHits = sim.debugRunTrackerQuery(
            {-0.6, 2.6}, 20.0, static_cast<uint32_t>(re::TraceChannel::Metaphysical), 2);
        ck.check(!metaHits.empty() && metaHits[0].actorId == re::kPlayerActorId,
                 "Moonlight Gu cast emits Metaphysical trace for trackers");

        // 2. Isolated murder leaves Corpse|Physical|Scent traces with zero omniscient witnesses.
        s.beginRun();
        sim.debugClearEnemies();
        sim.debugSetClock(12.0f);
        sim.debugFastForwardVillage(2.0f);
        const D2 ljPos0 = sim.debugLumberjackPos();
        for (int attempt = 0; attempt < 5 && sim.debugLumberjackAlive(); ++attempt) {
            const D2 lp = sim.debugLumberjackPos();
            sim.debugTeleportPlayer(lp.x - 1.1, lp.z);
            sim.debugRestorePlayer();
            SimCommand sl;
            sl.hasAim = true;
            sl.aimPoint = lp;
            sl.attackPressed = true;
            s.step(sl);
            s.idle(24);
        }
        const auto murderHits = sim.debugRunTrackerQuery(
            ljPos0, 12.0,
            re::TraceChannel::Corpse | re::TraceChannel::Physical | re::TraceChannel::Scent, 2);
        ck.check(!sim.debugLumberjackAlive() && !murderHits.empty() &&
                     sim.debugRumorNetwork().beliefCount() == 0u,
                 "isolated lumberjack murder emits traces with zero omniscient witnesses");

        // 3. Channel-specific concealment suppresses Physical|Scent, preserves Corpse, emits Tamper scar.
        const int suppressed1 = sim.debugApplyConcealment(
            ljPos0, 8.0, re::TraceChannel::Physical | re::TraceChannel::Scent, 1);
        const auto psAfter = sim.debugRunTrackerQuery(
            ljPos0, 12.0, re::TraceChannel::Physical | re::TraceChannel::Scent, 2);
        const auto corpseAfter = sim.debugRunTrackerQuery(
            ljPos0, 12.0, static_cast<uint32_t>(re::TraceChannel::Corpse), 2);
        const auto tamperAfter = sim.debugRunTrackerQuery(
            ljPos0, 12.0, static_cast<uint32_t>(re::TraceChannel::Tamper), 2);
        ck.check(suppressed1 > 0 && psAfter.empty() && !corpseAfter.empty() &&
                     !tamperAfter.empty(),
                 "concealment clears targeted channels, preserves Corpse, leaves Tamper scar");

        // 4. Higher-rank trace resists weaker concealment until matched rank is applied.
        sim.debugSetPlayerRank(3);
        sim.debugRestorePlayer();
        sim.debugTeleportPlayer(0.0, 2.6);
        SimCommand r3Cast;
        r3Cast.hasAim = true;
        r3Cast.aimPoint = {6.0, 2.6};
        r3Cast.castPressed = true;
        s.step(r3Cast);
        const int weakClear = sim.debugApplyConcealment(
            {0.0, 2.6}, 8.0, static_cast<uint32_t>(re::TraceChannel::Metaphysical), 1);
        const auto stillThere = sim.debugRunTrackerQuery(
            {0.0, 2.6}, 12.0, static_cast<uint32_t>(re::TraceChannel::Metaphysical), 3);
        const int strongClear = sim.debugApplyConcealment(
            {0.0, 2.6}, 8.0, static_cast<uint32_t>(re::TraceChannel::Metaphysical), 3);
        const auto goneNow = sim.debugRunTrackerQuery(
            {0.0, 2.6}, 12.0, static_cast<uint32_t>(re::TraceChannel::Metaphysical), 3);
        ck.check(weakClear == 0 && !stillThere.empty() && strongClear > 0 && goneNow.empty(),
                 "Rank 3 trace resists Rank 1 concealment and yields to Rank 3");

        // 5. Epistemic witness belief + hop-attenuated rumor sharing + dialogue reflection.
        s.beginRun();
        sim.debugClearEnemies();
        sim.debugSetGranaryGrain(60);
        sim.debugSetTreasuryStones(12);
        sim.debugSetClock(12.0f);
        sim.debugFastForwardVillage(2.0f);
        int victimIdx = -1, witnessIdx = -1, distantIdx = -1;
        const auto& vs = sim.debugVillagers();
        for (int i = 0; i < static_cast<int>(vs.size()) && victimIdx < 0; ++i) {
            const re::Villager& a = vs[static_cast<size_t>(i)];
            if (!a.alive || a.inside || a.merchant ||
                a.role == static_cast<uint8_t>(re::VillagerRole::Lumberjack)) {
                continue;
            }
            for (int j = 0; j < static_cast<int>(vs.size()); ++j) {
                if (j == i) continue;
                const re::Villager& b = vs[static_cast<size_t>(j)];
                if (!b.alive || b.inside || b.merchant) continue;
                if (re::ddist(a.pos, b.pos) <= 12.0 &&
                    re::ddist(b.pos, sim.debugMerchantPos()) > 3.5 &&
                    re::ddist(b.pos, D2{ALTAR_X, ALTAR_Z}) > 5.0 &&
                    re::ddist(b.pos, sim.debugPavilionDoor()) > 5.0) {
                    victimIdx = i;
                    witnessIdx = j;
                    break;
                }
            }
        }
        if (victimIdx >= 0) {
            for (int k = 0; k < static_cast<int>(vs.size()); ++k) {
                if (k == victimIdx || k == witnessIdx) continue;
                const re::Villager& c = vs[static_cast<size_t>(k)];
                if (c.alive && re::ddist(vs[static_cast<size_t>(victimIdx)].pos, c.pos) > 20.0) {
                    distantIdx = k;
                    break;
                }
            }
        }
        bool rumorOk = false;
        bool witnessLineOk = false;
        if (victimIdx >= 0 && witnessIdx >= 0 && distantIdx >= 0) {
            const uint32_t witSeed = vs[static_cast<size_t>(witnessIdx)].seed;
            const uint32_t distSeed = vs[static_cast<size_t>(distantIdx)].seed;
            for (int attempt = 0; attempt < 5 && vs[static_cast<size_t>(victimIdx)].alive; ++attempt) {
                const D2 vp = vs[static_cast<size_t>(victimIdx)].pos;
                sim.debugTeleportPlayer(vp.x - 1.1, vp.z);
                sim.debugRestorePlayer();
                SimCommand sl;
                sl.hasAim = true;
                sl.aimPoint = vp;
                sl.attackPressed = true;
                s.step(sl);
                s.idle(24);
            }
            re::AgentBelief bWit, bDistBefore, bDistAfter;
            const bool hasWit =
                sim.debugRumorNetwork().strongestBelief(witSeed, re::kPlayerActorId, bWit);
            const bool hasDistBefore =
                sim.debugRumorNetwork().strongestBelief(distSeed, re::kPlayerActorId, bDistBefore);
            const int shared = sim.debugShareRumors(witSeed, distSeed);
            const bool hasDistAfter =
                sim.debugRumorNetwork().strongestBelief(distSeed, re::kPlayerActorId, bDistAfter);
            rumorOk = hasWit && bWit.hops == 0u && bWit.confidence > 0.85f &&
                      !hasDistBefore && shared > 0 && hasDistAfter &&
                      bDistAfter.hops == 1u && bDistAfter.confidence < bWit.confidence;

            const D2 wp = vs[static_cast<size_t>(witnessIdx)].pos;
            sim.debugTeleportPlayer(wp.x + 0.6, wp.z + 0.4);
            s.idle(2);
            SimCommand talk;
            talk.interactPressed = true;
            s.step(talk);
            witnessLineOk =
                sim.debugLastSpeech().find("blood on your hands") != std::string::npos;
        }
        ck.check(rumorOk && witnessLineOk,
                 "epistemic witness forms direct belief, shares attenuated rumor, and speaks warning");

        // 6. Evidence-based Investigator Sweep aggregates ledger + tamper scars + witness rumors.
        sim.debugApplyConcealment(vs[static_cast<size_t>(victimIdx >= 0 ? victimIdx : 0)].pos,
                                  6.0, static_cast<uint32_t>(re::TraceChannel::Physical), 1);
        const re::InvestigatorReport rep =
            sim.debugRunInvestigatorSweep({0.0, 0.0}, 180.0, 2);
        ck.check(rep.dispatched && rep.traceHits > 0 && rep.tamperHits > 0 &&
                     rep.suspectedActorId == re::kPlayerActorId && rep.suspicion > 0.5f,
                 "investigator sweep builds suspicion from traces, tamper scars, and witnesses (susp=" +
                     std::to_string(rep.suspicion) + ")");

        // Clean reset before Phase 3.7 checks.
        s.beginRun();
    }

    // --- Character Aptitude, Dynamic Nav Masks & Binary Snapshot (Phase 3.7) -
    {
        // 1. Default identity removes "Fang Yuan" placeholder; roll is deterministic across seeds.
        const re::CharacterIdentity& defId = sim.debugCharacter();
        const re::CharacterIdentity r1a = re::rollCharacterIdentity(12345u);
        const re::CharacterIdentity r1b = re::rollCharacterIdentity(12345u);
        uint32_t gradeMask = 0u;
        for (uint32_t seed = 1u; seed <= 80u; ++seed) {
            const re::CharacterIdentity cid = re::rollCharacterIdentity(seed * 7919u);
            gradeMask |= (1u << static_cast<uint32_t>(cid.aptitude));
        }
        ck.check(!defId.name.empty() && defId.name != "Fang Yuan" &&
                     r1a.name == r1b.name && r1a.aptitude == r1b.aptitude &&
                     r1a.aperturePct == r1b.aperturePct && gradeMask == 0x0Fu,
                 "character identity replaces placeholder and spans A/B/C/D deterministically");

        // 2. Emergent aptitude scaling (Grade A vs Grade D).
        sim.debugSetCharacter({"A-Test", re::AptitudeGrade::A, 92, 1u});
        const float maxEssA = sim.debugPlayer().maxEssence;
        const float upkeepA = sim.debugLoadout().limits().maxEssenceUpkeep;
        sim.debugSetCharacter({"D-Test", re::AptitudeGrade::D, 25, 2u});
        const float maxEssD = sim.debugPlayer().maxEssence;
        const float upkeepD = sim.debugLoadout().limits().maxEssenceUpkeep;
        ck.check(maxEssA > maxEssD && upkeepA > upkeepD,
                 "Grade A aptitude provides higher essence capacity & upkeep than Grade D");

        // 3. Dynamic NavGrid gate mask toggles without full rebuild.
        s.beginRun();
        const bool openReach = sim.debugNavReachable({0.0, 108.0}, {0.0, 118.0});
        sim.debugSetDay(1);
        sim.debugSetTreasuryStones(12);
        sim.debugSetClock(18.0f);
        sim.debugFastForwardVillage(1.0f);
        sim.debugSetClock(22.0f);
        sim.debugFastForwardVillage(1.0f);
        const bool closedReach = sim.debugNavReachable({0.0, 108.0}, {0.0, 118.0});
        sim.debugSetClock(5.0f);
        sim.debugFastForwardVillage(1.0f);
        const bool reopenedReach = sim.debugNavReachable({0.0, 108.0}, {0.0, 118.0});
        ck.check(openReach && !closedReach && reopenedReach,
                 "dynamic NavGrid gate mask blocks South Gate at night and reopens at dawn");

        // 4. NavGrid off-mesh links connect separated regions across solid walls.
        re::NavGrid testNav;
        testNav.buildEmpty(-10.0, -10.0, 10.0, 10.0, 1.0f);
        testNav.setStaticBlockedRect(-0.5, -10.0, 0.5, 10.0, true, 0.0);
        const bool blockedBefore = testNav.findPath({-5.0, 0.0}, {5.0, 0.0}).empty();
        testNav.addOffMeshLink({-2.0, 0.0}, {2.0, 0.0}, 1.0f, 7u, true);
        const bool reachableAfter = !testNav.findPath({-5.0, 0.0}, {5.0, 0.0}).empty();
        ck.check(blockedBefore && reachableAfter,
                 "NavGrid off-mesh link routes seamlessly across a dividing barrier");

        // 5. Binary checksum Snapshot round-trip.
        s.beginRun();
        sim.debugSetCharacter({"Shen Yue", re::AptitudeGrade::A, 88, 99u});
        sim.debugSetPlayerRank(3);
        sim.debugSetStones(4);
        sim.debugSetTimberStock(29);
        sim.debugSetBarricadeIntegrity(73);
        re::EquipmentModule blade;
        blade.id = 42u;
        blade.slot = re::ModuleSlot::Weapon;
        blade.pathTagId = re::pathTag("blade");
        blade.name = "Iron Fang";
        blade.rank = 2;
        blade.weight = 4.0f;
        blade.powerBonus = 0.25f;
        blade.capabilities = static_cast<uint32_t>(re::CapabilityFlag::Melee);
        sim.debugEquipModule(blade);
        const std::vector<uint8_t> snap = sim.serializeCoreSnapshot();

        s.beginRun();  // reset live simulation completely
        const bool loaded = sim.deserializeCoreSnapshot(snap);
        ck.check(loaded && sim.debugCharacter().name == "Shen Yue" &&
                     sim.debugCharacter().aptitude == re::AptitudeGrade::A &&
                     sim.debugCharacter().aperturePct == 88 &&
                     sim.debugPlayerRank() == 3 && sim.debugStones() == 4 &&
                     sim.debugTimberStock() == 29 && sim.debugBarricadeIntegrity() == 73 &&
                     sim.debugLoadout().modules().size() == 4u,
                 "binary checksum Snapshot round-trips identity, rank, stocks, and loadout");

        // 6. Corrupted snapshot is rejected without mutating live simulation state.
        std::vector<uint8_t> badSnap = snap;
        if (badSnap.size() > 16u) badSnap[12] ^= 0xFFu;
        const int stonesBeforeBad = sim.debugStones();
        const bool rejected = !sim.deserializeCoreSnapshot(badSnap);
        ck.check(rejected && sim.debugStones() == stonesBeforeBad &&
                     sim.debugCharacter().name == "Shen Yue",
                 "corrupted Snapshot checksum is rejected without mutating state");

        // Clean reset before Phase 3.8 checks.
        s.beginRun();
    }

    // --- Indoor Camera Pull-In & Enemy LOS / Doorway A* (Phase 3.8) ---------
    {
        // 1. Hound cannot see/aggro through the solid West stone wall of ProofHall.
        sim.debugClearEnemies();
        sim.debugRestorePlayer();
        sim.debugTeleportPlayer(-16.5, 98.0);
        sim.debugSpawnEnemyAt(-20.5, 98.0, 1);  // 4.0 m away, solid stone wall between
        s.idle(45);
        const Enemy* wallHound = sim.debugLastEnemy();
        ck.check(wallHound != nullptr && wallHound->state == EnemyState::Idle,
                 "enemy does not aggro through solid stone wall");

        // 2. Aggroed hound routes THROUGH the East doorway via A* when player breaks LOS.
        sim.debugClearEnemies();
        sim.debugRestorePlayer();
        sim.debugTeleportPlayer(-11.0, 98.0);
        sim.debugSpawnEnemyAt(-5.2, 98.0, 1);  // clear LOS through East doorway
        s.idle(12);
        const Enemy* chaseHound = sim.debugLastEnemy();
        const bool aggroed = chaseHound != nullptr && chaseHound->state == EnemyState::Chase;
        sim.debugTeleportPlayer(-10.5, 93.0);  // hide behind East-North jamb
        bool enteredHall = false;
        for (int i = 0; i < 180; ++i) {
            s.idle(1);
            const Enemy* h = sim.debugLastEnemy();
            if (h != nullptr && h->pos.x < -7.4) enteredHall = true;
        }
        ck.check(aggroed && enteredHall,
                 "aggroed enemy routes through ProofHall East doorway via A* (x=" +
                     std::to_string(sim.debugLastEnemy() ? sim.debugLastEnemy()->pos.x : 0.0) +
                     ")");

        // 3. Indoor camera pulls inside ProofHall without clipping or wall transparency.
        cam.setWorld(&sim.debugWorld());
        cam.setViewport(1280, 720);
        const Vector3 inFeet{-12.5f, sim.debugGroundHeight(-12.5, 98.0), 98.0f};
        cam.reset(inFeet, 38.0f);
        for (int i = 0; i < 30; ++i) cam.update(kStep, inFeet, 0.0f);
        const Vector3 cp = cam.raylibCamera().position;
        const WitnessMetrics im = cam.metrics();
        const bool camInside = cp.x > -19.0f && cp.x < -7.0f && cp.z > 91.0f && cp.z < 105.0f;
        ck.check(cam.isIndoor() && camInside && !im.insideSolid && !im.nearPlaneClip &&
                     !im.isLowAngle && im.visibleRays >= 7,
                 "indoor camera pulls inside ProofHall cleanly (x=" + std::to_string(cp.x) +
                     " z=" + std::to_string(cp.z) + " vis=" + std::to_string(im.visibleRays) +
                     "/9)");

        // Clean reset before Village checks.
        s.beginRun();
    }

    // --- Villagers + market merchant ----------------------------------------
    {
        ck.check(sim.debugVillagerCount() >= 15,
                 "Gu Yue Village is populated (" + std::to_string(sim.debugVillagerCount()) +
                     " villagers)");
        sim.debugRestorePlayer();
        const D2 mp = sim.debugMerchantPos();
        sim.debugTeleportPlayer(mp.x + 1.2, mp.z + 0.8);
        s.idle(3);
        ck.check(sim.debugMerchantNearby(), "the market merchant is detected nearby");
        sim.debugSetWellStones(5);
        sim.debugPlayer().hp = 40.0f;
        sim.debugSetStones(1);
        SimCommand buy;
        buy.interactPressed = true;
        s.step(buy);
        ck.check(sim.debugPlayer().hp > 60.0f && sim.debugStones() == 0,
                 "E buys a spirit draught for one Primeval Stone");
        sim.debugSetStones(0);
        sim.debugPlayer().hp = sim.debugPlayer().maxHp;

        ck.check(sim.debugVillageBuildingCount() >= 25,
                 "the village has semantic buildings (" +
                     std::to_string(sim.debugVillageBuildingCount()) + ")");
        sim.debugClearEnemies();
        sim.debugSetClock(2.0f);
        sim.debugFastForwardVillage(180.0f);
        ck.check(sim.debugVillagersInside() >= (sim.debugVillagerCount() * 3) / 4,
                 "night sends the village home (" + std::to_string(sim.debugVillagersInside()) +
                     "/" + std::to_string(sim.debugVillagerCount()) + " indoors)");
        sim.debugSetClock(5.0f);
        sim.debugFastForwardVillage(1.0f);
        sim.debugSetClock(12.0f);
        sim.debugFastForwardVillage(90.0f);
        ck.check(sim.debugVillagersInside() == 0, "daytime empties the houses into the trades");
        ck.check(sim.debugNavBlocked(-14.5, -62.0), "navigation treats the clan pavilion as solid");
        {
            bool layoutClean = true;
            for (const re::BuildingLot& lot : re::villageBuildingLots()) {
                if (lot.kind == re::PropKind::Stall || lot.kind == re::PropKind::Well ||
                    lot.kind == re::PropKind::Altar) {
                    continue;
                }
                const double hw = static_cast<double>(lot.w) * 0.5;
                const double hd = static_cast<double>(lot.d) * 0.5;
                if (re::rectOverlapsRoad(lot.x - hw, lot.x + hw, lot.z - hd, lot.z + hd, true, 0.2)) {
                    layoutClean = false;
                }
            }
            for (const re::FoliageSpot& f : re::villageFoliage()) {
                if (re::onAnyRoad(f.x, f.z, 0.5)) layoutClean = false;
            }
            for (const re::FixtureSpot& r : re::villageRocks()) {
                if (re::onAnyRoad(r.x, r.z, 0.4)) layoutClean = false;
            }
            ck.check(layoutClean,
                     "structured town layout keeps buildings, foliage, and rocks clear of roads");
        }
        ck.check(!sim.debugNavBlocked(0.0, 0.0), "navigation leaves the training ground open");
        ck.check(sim.debugNavReachable({0.0, 0.0}, {-16.0, 12.0}),
                 "villagers can path from the field to the market");
        ck.check(sim.debugNavBlocked(20.0, 112.5), "the village wall is solid");
        ck.check(!sim.debugNavBlocked(149.8, 0.2), "the east gate is an opening");
        ck.check(sim.debugGroundHeight(0.0, -45.0) > 3.0f,
                 "the ground climbs toward the north mountain");
        ck.check(std::fabs(sim.debugGroundHeight(0.0, 0.0)) < 0.01f,
                 "the village sits on the middle terrace");
        ck.check(sim.debugGroundHeight(14.0, -38.0) > 6.0f &&
                     sim.debugGroundHeight(14.0, -36.0) < 1.0f,
                 "the terrace edge is a cliff away from the stairway");
        ck.check(sim.debugNavReachable({0.0, -20.0}, {0.0, -45.0}),
                 "the grand stairway connects the terraces");
        ck.check(sim.debugNavBlocked(40.0, -37.6),
                 "the cliff blocks movement away from the stairway");

        // --- resource loop --------------------------------------------------
        sim.debugSetWellStones(5);
        sim.debugSetTreasuryStones(0);
        sim.debugSetClock(9.0f);
        sim.debugFastForwardVillage(300.0f);
        ck.check(sim.debugTreasuryStones() >= 3,
                 "the spring keeper carries stones to the clan treasury (treasury " +
                     std::to_string(sim.debugTreasuryStones()) + ")");

        sim.debugSetTreasuryStones(5);
        sim.debugSetClock(9.0f);
        sim.debugFastForwardVillage(1.0f);
        ck.check(!sim.debugAcademyHalted(),
                 "the academy pays for its lessons when the treasury is full");

        sim.debugSetTreasuryStones(0);
        sim.debugSetClock(10.0f);
        sim.debugFastForwardVillage(1.0f);
        ck.check(sim.debugAcademyHalted(), "an empty treasury halts the academy");

        sim.debugSetClock(18.0f);
        sim.debugFastForwardVillage(1.0f);
        ck.check(sim.debugUnpaidGuards() >= 1,
                 "unpaid guards are recorded when the treasury is empty");

        sim.debugSetClock(9.0f);
        sim.debugFastForwardVillage(2.0f);
        ck.check(sim.debugGuardsOnDuty() == 0, "unpaid guards abandon their towers");

        sim.debugSetTreasuryStones(12);
        sim.debugSetClock(18.0f);
        sim.debugFastForwardVillage(1.0f);
        sim.debugSetClock(9.0f);
        sim.debugFastForwardVillage(2.0f);
        ck.check(sim.debugGuardsOnDuty() >= 3, "paid guards return to their towers");

        // --- economy --------------------------------------------------------
        sim.debugSetWellStones(5);
        ck.check(sim.debugMerchantPrice() == 1, "the draught is cheap when the spring is full");
        sim.debugSetWellStones(0);
        ck.check(sim.debugMerchantPrice() == 2, "the draught is dear when the spring runs dry");
        sim.debugSetWellStones(2);

        const D2 pdoor = sim.debugPavilionDoor();
        sim.debugTeleportPlayer(pdoor.x + 1.0, pdoor.z + 1.0);
        sim.debugSetTreasuryStones(3);
        sim.debugSetStones(2);
        s.idle(2);
        const int treasury0 = sim.debugTreasuryStones();
        SimCommand donate;
        donate.interactPressed = true;
        s.step(donate);
        ck.check(sim.debugStones() == 1 && sim.debugTreasuryStones() >= treasury0 + 1,
                 "E donates a Primeval Stone to the clan treasury");

        const D2 mp2 = sim.debugMerchantPos();
        sim.debugTeleportPlayer(mp2.x + 1.0, mp2.z + 0.8);
        sim.debugSetWellStones(5);
        sim.debugPlayer().hp = 30.0f;
        sim.debugSetStones(2);
        s.idle(2);
        const int earn0 = sim.debugMerchantEarnings();
        SimCommand buy2;
        buy2.interactPressed = true;
        s.step(buy2);
        ck.check(sim.debugMerchantEarnings() == earn0 + 1, "the merchant banks what he is paid");
        sim.debugSetTreasuryStones(0);
        sim.debugSetClock(18.0f);
        sim.debugFastForwardVillage(1.0f);
        ck.check(sim.debugTreasuryStones() >= 1,
                 "the peddler's takings are taxed into the treasury at dusk");

        // --- security -------------------------------------------------------
        sim.debugSetTreasuryStones(12);
        sim.debugSetClock(18.0f);
        sim.debugFastForwardVillage(1.0f);
        sim.debugSetClock(9.0f);
        sim.debugFastForwardVillage(1.0f);
        sim.debugClearEnemies();

        sim.debugTeleportPlayer(30.0, 30.0);
        const D2 shop3 = sim.debugMerchantPos();
        sim.debugSpawnEnemyAt(shop3.x + 1.2, shop3.z + 0.6, 1);
        sim.debugFastForwardCombat(1.6f);
        ck.check(sim.debugVillagersFleeing() >= 1, "villagers flee home when a beast gets near");

        sim.debugClearEnemies();
        const D2 post = sim.debugGuardOnDutyPost();
        sim.debugSpawnEnemyAt(post.x + 1.5, post.z + 1.0, 1);
        const float fodderHp0 = sim.debugLastEnemy()->hp;
        sim.debugFastForwardCombat(1.5f);
        ck.check(sim.debugLastEnemy()->hp < fodderHp0,
                 "guards strike beasts that come near their post");

        sim.debugSetTreasuryStones(0);
        sim.debugSetClock(18.0f);
        sim.debugFastForwardVillage(1.0f);
        sim.debugSetClock(9.0f);
        sim.debugFastForwardVillage(1.0f);
        sim.debugClearEnemies();
        sim.debugSpawnEnemyAt(post.x + 1.5, post.z + 1.0, 1);
        const float unpHp0 = sim.debugLastEnemy()->hp;
        sim.debugFastForwardCombat(1.5f);
        ck.check(sim.debugLastEnemy()->hp >= unpHp0, "unpaid guards leave the posts undefended");

        sim.debugClearEnemies();
        sim.debugTeleportPlayer(30.0, 30.0);
        const D2 shop4 = sim.debugMerchantPos();
        for (int i = 0; i < 3; ++i) sim.debugSpawnEnemyAt(shop4.x + 0.9 + 0.4 * i, shop4.z, 1);
        sim.debugFastForwardCombat(30.0f);
        ck.check(sim.debugWoundedVillagers() >= 1,
                 "a mauled villager is wounded and leaves the trades");

        // --- wolf tide ------------------------------------------------------
        sim.debugClearEnemies();
        sim.debugSetDay(2);
        sim.debugSetClock(22.0f);
        sim.debugFastForwardVillage(1.0f);
        ck.check(sim.debugWolfTideActive(), "a wolf tide begins on the second night");
        ck.check(sim.debugTideWolves() >= 6,
                 "the tide brings a wolf pack (" + std::to_string(sim.debugTideWolves()) + ")");
        sim.debugFastForwardCombat(4.0f);
        ck.check(sim.debugTideWolves() > 0, "the pack presses the village");
        sim.debugSetClock(5.0f);
        sim.debugFastForwardVillage(1.0f);
        ck.check(!sim.debugWolfTideActive(), "dawn breaks the wolf tide");
        ck.check(sim.debugTideWolves() == 0, "surviving wolves scatter at dawn");

        // --- relationships --------------------------------------------------
        sim.debugSetClock(9.0f);
        sim.debugFastForwardVillage(210.0f);
        sim.debugSetLoyalty(0.0f);
        const float loyalty0 = sim.debugAverageLoyalty();
        sim.debugSetTreasuryStones(0);
        sim.debugSetClock(18.0f);
        sim.debugFastForwardVillage(1.0f);
        ck.check(sim.debugAverageLoyalty() < loyalty0 - 0.01f,
                 "unpaid guards lose faith in the clan");

        sim.debugSetLoyalty(0.8f);
        sim.debugSetClock(9.0f);
        sim.debugFastForwardVillage(2.0f);
        ck.check(sim.debugGuardsOnDuty() >= 3, "loyal guards stand their posts even when unpaid");

        sim.debugSetWellStones(0);
        sim.debugSetMerchantOpinion(0.5f);
        ck.check(sim.debugMerchantPrice() == 1, "a merchant who likes you lowers his price");
        sim.debugSetMerchantOpinion(0.0f);

        const D2 shop5 = sim.debugMerchantPos();
        sim.debugTeleportPlayer(shop5.x + 1.0, shop5.z + 0.8);
        sim.debugSetWellStones(5);
        sim.debugPlayer().hp = 20.0f;
        sim.debugSetStones(3);
        s.idle(2);
        const float op0 = sim.debugMerchantOpinion();
        SimCommand buy3;
        buy3.interactPressed = true;
        s.step(buy3);
        ck.check(sim.debugMerchantOpinion() > op0, "buying from the peddler warms him to you");

        // --- grain & hunger -------------------------------------------------
        sim.debugSetClock(9.0f);
        sim.debugFastForwardVillage(1.0f);
        sim.debugSetGranaryGrain(10);
        sim.debugSetClock(5.0f);
        sim.debugFastForwardVillage(1.0f);
        ck.check(sim.debugGranaryGrain() > 10,
                 "the dawn harvest fills the granary (" + std::to_string(sim.debugGranaryGrain()) +
                     ")");

        sim.debugSetGranaryGrain(0);
        sim.debugSetClock(18.0f);
        sim.debugFastForwardVillage(1.0f);
        ck.check(sim.debugHungryVillagers() == sim.debugVillagerCount(),
                 "an empty granary leaves the village hungry");

        sim.debugSetGranaryGrain(60);
        sim.debugSetClock(19.0f);
        sim.debugFastForwardVillage(1.0f);
        ck.check(sim.debugHungryVillagers() == 0, "a stocked granary feeds the village");

        // --- pairwise bonds -------------------------------------------------
        sim.debugSetClock(17.5f);
        sim.debugFastForwardVillage(90.0f);
        ck.check(sim.debugMaxBond() > 0.03f,
                 "villagers who share the tavern warm to each other (" +
                     std::to_string(sim.debugMaxBond()) + ")");

        // --- dialogue -------------------------------------------------------
        sim.debugSetClock(12.0f);
        sim.debugFastForwardVillage(2.0f);
        int talkTarget = -1;
        for (int i = 0; i < sim.debugVillagerCount(); ++i) {
            const D2 vp = sim.debugVillagerPos(i);
            if (ddist(vp, sim.debugMerchantPos()) > 4.0 &&
                ddist(vp, D2{ALTAR_X, ALTAR_Z}) > 6.0 &&
                ddist(vp, sim.debugPavilionDoor()) > 6.0) {
                talkTarget = i;
                break;
            }
        }
        ck.check(talkTarget >= 0, "a villager stands clear of the shop, altar and pavilion");
        if (talkTarget >= 0) {
            const D2 vp = sim.debugVillagerPos(talkTarget);
            sim.debugTeleportPlayer(vp.x + 0.6, vp.z + 0.4);
            s.idle(2);
            SimCommand talk;
            talk.interactPressed = true;
            s.step(talk);
            ck.check(!sim.debugLastSpeech().empty(), "E talks to a nearby villager");
        }

        // --- market day -----------------------------------------------------
        sim.debugSetDay(3);
        sim.debugSetClock(9.0f);
        sim.debugFastForwardVillage(1.0f);
        ck.check(sim.debugMarketDay(), "market day gathers the village");
        sim.debugSetWellStones(0);
        ck.check(sim.debugMerchantPrice() == 1, "market day discounts the peddler's wares");
        sim.debugSetClock(18.0f);
        sim.debugFastForwardVillage(1.0f);
        ck.check(!sim.debugMarketDay(), "the market closes at dusk");

        // --- gate policy ----------------------------------------------------
        sim.debugSetDay(1);
        sim.debugSetTreasuryStones(12);
        sim.debugSetClock(18.0f);
        sim.debugFastForwardVillage(1.0f);
        sim.debugSetClock(22.0f);
        sim.debugFastForwardVillage(1.0f);
        ck.check(sim.debugGatesClosed(), "paid guards bar the gates at nightfall");

        sim.debugSetTreasuryStones(0);
        sim.debugSetClock(18.0f);
        sim.debugFastForwardVillage(1.0f);
        sim.debugSetClock(22.0f);
        sim.debugFastForwardVillage(1.0f);
        ck.check(!sim.debugGatesClosed(), "unpaid guards leave the gates open");
        sim.debugSetClock(5.0f);
        sim.debugFastForwardVillage(1.0f);
        ck.check(!sim.debugGatesClosed(), "dawn reopens the gates");

        sim.debugClearEnemies();
        sim.debugRestorePlayer();
        sim.debugSetClock(9.0f);
    }

    // --- Lumberjack -> Timber -> Barricade Repair -> Wolf Tide chain --------
    {
        s.beginRun();
        ck.check(sim.debugLumberjackAlive() && sim.debugTimberStock() == 18 &&
                     sim.debugBarricadeIntegrity() == 100,
                 "lumberjack starts alive with 18 timber and 100% barricades");

        // Healthy chain: tide damages barricades 100 -> 65, Dawn harvest + Dusk
        // repair restore them to >= 90.
        sim.debugSetTreasuryStones(12);
        sim.debugSetDay(2);
        sim.debugSetClock(22.0f);
        sim.debugFastForwardVillage(1.0f);
        const int postTideBarricade = sim.debugBarricadeIntegrity();
        sim.debugSetClock(5.0f);
        sim.debugFastForwardVillage(1.0f);
        sim.debugSetClock(18.0f);
        sim.debugFastForwardVillage(1.0f);
        ck.check(postTideBarricade == 65 && sim.debugBarricadeIntegrity() >= 90,
                 "living lumberjack supplies timber to repair barricades (" +
                     std::to_string(postTideBarricade) + "% -> " +
                     std::to_string(sim.debugBarricadeIntegrity()) + "%)");

        // Player kills the lumberjack with the Crescent Sabre (zero wanted meter).
        sim.debugClearEnemies();
        sim.debugRestorePlayer();
        sim.debugSetGranaryGrain(60);
        sim.debugSetTreasuryStones(12);
        sim.debugSetClock(12.0f);
        sim.debugFastForwardVillage(2.0f);
        const D2 lpInit = sim.debugLumberjackPos();
        sim.debugTeleportPlayer(lpInit.x - 1.1, lpInit.z);
        const int enemiesBeforeKill = sim.debugEnemyCount();
        for (int attempt = 0; attempt < 5 && sim.debugLumberjackAlive(); ++attempt) {
            const D2 lp = sim.debugLumberjackPos();
            sim.debugTeleportPlayer(lp.x - 1.1, lp.z);
            sim.debugRestorePlayer();
            SimCommand slash;
            slash.hasAim = true;
            slash.aimPoint = lp;
            slash.attackPressed = true;
            s.step(slash);
            s.idle(24);
        }
        ck.check(!sim.debugLumberjackAlive() && sim.debugEnemyCount() == enemiesBeforeKill,
                 "player can kill the lumberjack with no artificial wanted spawn (enemies " +
                     std::to_string(enemiesBeforeKill) + " -> " +
                     std::to_string(sim.debugEnemyCount()) + ")");

        // Broken chain: dead lumberjack produces 0 timber at Dawn, Dusk drains
        // remaining firewood to 0, leaving splintered barricades unrepaired.
        sim.debugSetTimberStock(2);
        sim.debugSetBarricadeIntegrity(45);
        sim.debugSetClock(5.0f);
        sim.debugFastForwardVillage(1.0f);
        const int dawnTimber = sim.debugTimberStock();
        sim.debugSetClock(18.0f);
        sim.debugFastForwardVillage(1.0f);
        ck.check(dawnTimber == 2 && sim.debugTimberStock() == 0 &&
                     sim.debugBarricadeIntegrity() == 45,
                 "dead lumberjack halts harvest and leaves barricades unrepaired (dawn=" +
                     std::to_string(dawnTimber) + ", dusk=" +
                     std::to_string(sim.debugTimberStock()) + ", barr=" +
                     std::to_string(sim.debugBarricadeIntegrity()) + "%)");

        // Downstream breach: even with paid guards, broken barricades let the
        // next wolf tide force gates open, spawn 12+ wolves, and drop morale.
        sim.debugSetTreasuryStones(12);
        const float loyaltyBefore = sim.debugAverageLoyalty();
        sim.debugSetDay(4);
        sim.debugSetClock(22.0f);
        sim.debugFastForwardVillage(1.0f);
        const bool breached =
            sim.debugWolfTideActive() && !sim.debugGatesClosed() && sim.debugTideWolves() >= 12;
        sim.debugSetClock(5.0f);
        sim.debugFastForwardVillage(1.0f);
        ck.check(breached && sim.debugAverageLoyalty() < loyaltyBefore,
                 "broken barricades cause wolf tide breach and morale drop (loyalty " +
                     std::to_string(loyaltyBefore) + " -> " +
                     std::to_string(sim.debugAverageLoyalty()) + ")");

        // Legible causal dialogue reflects the missing lumberjack & empty sheds.
        sim.debugSetGranaryGrain(60);
        sim.debugSetTreasuryStones(12);
        sim.debugSetClock(12.0f);
        sim.debugFastForwardVillage(2.0f);
        int witnessIdx = -1;
        const auto& vs = sim.debugVillagers();
        for (int i = 0; i < static_cast<int>(vs.size()); ++i) {
            const re::Villager& v = vs[static_cast<size_t>(i)];
            if (!v.alive || v.inside || v.wounded || v.hungry || v.unpaid) continue;
            if (ddist(v.pos, sim.debugMerchantPos()) > 4.0 &&
                ddist(v.pos, D2{ALTAR_X, ALTAR_Z}) > 6.0 &&
                ddist(v.pos, sim.debugPavilionDoor()) > 6.0) {
                witnessIdx = i;
                break;
            }
        }
        bool speechMentionsCause = false;
        if (witnessIdx >= 0) {
            const D2 vp = vs[static_cast<size_t>(witnessIdx)].pos;
            sim.debugTeleportPlayer(vp.x + 0.6, vp.z + 0.4);
            s.idle(2);
            SimCommand talk;
            talk.interactPressed = true;
            s.step(talk);
            const std::string& sp = sim.debugLastSpeech();
            speechMentionsCause = sp.find("woodcutter") != std::string::npos ||
                                  sp.find("timber") != std::string::npos ||
                                  sp.find("barricade") != std::string::npos;
        }
        ck.check(witnessIdx >= 0 && speechMentionsCause,
                 "villager dialogue reflects missing lumberjack/timber cause");

        // Clean reset before Witness TPP checks.
        s.beginRun();
    }

    // --- True 3D Witness TPP camera & canonical move order ------------------
    {
        cam.setWorld(&sim.debugWorld());
        cam.setViewport(1280, 720);
        sim.debugTeleportPlayer(0.0, 108.0);
        const Vector3 pFeet{0.0f, sim.debugGroundHeight(0.0, 108.0), 108.0f};
        cam.reset(pFeet, 38.0f);
        const float yaw0 = cam.yawDeg();
        float maxYawRate = 0.0f;
        for (int i = 0; i < 30; ++i) {
            cam.update(kStep, pFeet, 1.0f);
            maxYawRate = std::max(maxYawRate, cam.metrics().yawSpeedDeg);
        }
        const float yawDelta = std::fabs(cam.yawDeg() - yaw0);
        ck.check(yawDelta > 4.0f && maxYawRate < 20.0f,
                 "Witness Z/X yaw rotates smoothly under 20 deg/s (" + std::to_string(yawDelta) +
                     " deg, max " + std::to_string(maxYawRate) + "/s)");

        // Interactive 360° mouse-look, pitch, and scroll-wheel zoom camera check.
        {
            cam.reset(pFeet, 30.0f);
            const float iYaw0 = cam.yawDeg();
            const float iPitch0 = cam.pitchDeg();
            const float iBoom0 = cam.boomDist();
            for (int i = 0; i < 20; ++i) {
                re::witness::InteractiveCameraInput cin;
                cin.enabled = true;
                if (i == 0) {
                    cin.mouseYawDeltaDeg = 45.0f;
                    cin.mousePitchDeltaDeg = 12.0f;
                    cin.zoomDelta = 3.0f;
                }
                cam.updateInteractive(kStep, pFeet, cin);
            }
            const float dYaw = std::fabs(cam.yawDeg() - iYaw0);
            const float dPitch = cam.pitchDeg() - iPitch0;
            const WitnessMetrics im = cam.metrics();
            ck.check(dYaw > 35.0f && dPitch > 8.0f && cam.pitchDeg() >= 10.0f &&
                         cam.pitchDeg() <= 52.0f && cam.boomDist() < iBoom0 - 1.5f &&
                         cam.boomDist() >= 4.5f && cam.boomDist() <= 18.0f &&
                         !im.insideSolid && im.finiteOk,
                     "interactive mouse orbit/pitch/zoom responds smoothly (dYaw=" +
                         std::to_string(dYaw) + " dPitch=" + std::to_string(dPitch) +
                         " boom=" + std::to_string(cam.boomDist()) + ")");
        }

        const WitnessMetrics fm = cam.evaluateFramingAt(pFeet, 1280, 720);
        ck.check(fm.inFramingBand,
                 "Witness TPP framing keeps hero in 8-16% band (H=" +
                     std::to_string(fm.charHeightFrac * 100.0f) + "%, anchor=" +
                     std::to_string(fm.feetAnchorYFrac) + ")");
        ck.check(!fm.insideSolid && !fm.nearPlaneClip && !fm.outsideAirVolume,
                 "Witness TPP camera stays clear of solids, near-clip, and ground");

        // Compound-wide collision + cutout occlusion (Mid Market Square & Upper Clan Pavilion).
        {
            const D2 mpos = sim.debugMerchantPos();
            const Vector3 mFeet{static_cast<float>(mpos.x + 1.4),
                                sim.debugGroundHeight(mpos.x + 1.4, mpos.z + 1.2),
                                static_cast<float>(mpos.z + 1.2)};
            cam.reset(mFeet, 28.0f);
            for (int i = 0; i < 24; ++i) cam.update(kStep, mFeet, 0.0f);
            const WitnessMetrics mm = cam.metrics();
            ck.check(!mm.insideSolid && !mm.nearPlaneClip && mm.visibleRays >= 5,
                     "Market Square camera clears roofs via collision/cutout (vis=" +
                         std::to_string(mm.visibleRays) + "/9)");

            const Vector3 pFeetUpper{-10.0f, sim.debugGroundHeight(-10.0, -56.0), -56.0f};
            cam.reset(pFeetUpper, 10.0f);
            for (int i = 0; i < 24; ++i) cam.update(kStep, pFeetUpper, 0.0f);
            const WitnessMetrics pm = cam.metrics();
            ck.check(!pm.insideSolid && !pm.nearPlaneClip && pm.visibleRays >= 5,
                     "Clan Pavilion camera clears roofs via collision/cutout (vis=" +
                         std::to_string(pm.visibleRays) + "/9)");
        }

        sim.debugRestorePlayer();
        sim.debugTeleportPlayer(-0.6, 2.6);
        s.idle(4);
        const D2 p0 = sim.debugPlayer().pos;
        SimCommand order;
        order.issueMoveOrder = true;
        order.moveOrderTarget = {1.4, 2.6};
        s.step(order);
        s.idle(44);
        const float walked = re::ddist(p0, sim.debugPlayer().pos);
        ck.check(walked > 1.0f, "canonical world-space move order walks the player (" +
                                    std::to_string(walked) + " units)");
    }

    // --- Spirit Gu Altar ----------------------------------------------------
    {
        sim.debugRestorePlayer();
        sim.debugTeleportPlayer(ALTAR_X, ALTAR_Z + 3.25);
        s.idle(46);
        ck.check(sim.debugAltarNearby(), "Spirit Gu Altar is detected within interaction range");
        sim.debugSetStones(2);
        s.idle(1);
        SimCommand offer;
        offer.interactPressed = true;
        s.step(offer);
        ck.check(sim.state() == ScreenState::Playing,
                 "the altar refuses an offering with fewer than 5 stones");
        s.idle(6);
        sim.debugSetStones(5);
        s.idle(2);
        syncAndRender();
        SimCommand offer5;
        offer5.interactPressed = true;
        s.step(offer5);
        ck.check(sim.state() == ScreenState::Victory,
                 "offering 5 stones at the altar triggers Victory");
        s.idle(20);
        syncAndRender();
    }

    // --- Restart & Pause ----------------------------------------------------
    {
        s.beginRun();
        ck.check(sim.state() == ScreenState::Playing, "restarting from Victory enters Playing");
        ck.check(sim.debugStones() == 0 && sim.debugKills() == 0,
                 "restart clears stones and kills");
        s.idle(24);
        syncAndRender();

        sim.pauseGame();
        ck.check(sim.state() == ScreenState::Paused, "pauseGame pauses the run");
        syncAndRender();
        sim.resumeGame();
        ck.check(sim.state() == ScreenState::Playing, "resumeGame resumes from pause");
    }

    // --- Defeat -------------------------------------------------------------
    {
        sim.debugRestorePlayer();
        sim.debugTeleportPlayer(-0.6, 2.6);
        s.idle(4);
        sim.debugPlayer().hp = 10.0f;
        sim.debugSpawnEnemyAt(1.45, 2.6, 2);
        int guard = 0;
        while (sim.state() == ScreenState::Playing && guard++ < 180) s.idle(1);
        ck.check(sim.state() == ScreenState::Defeat, "a killing blow ends the run in Defeat");
        s.idle(12);
        syncAndRender();

        s.beginRun();
        ck.check(sim.state() == ScreenState::Playing, "restarting from Defeat enters Playing");
        s.idle(24);
    }

    // --- Far teleport + chunk streaming ------------------------------------
    {
        int maxChunks = 0;
        sim.debugTeleportPlayer(6000.0, -6000.0);
        for (int i = 0; i < 30; ++i) {
            s.idle(1);
            maxChunks = std::max(maxChunks, sim.debugChunkCount());
        }
        ck.check(maxChunks > 0 && maxChunks <= 121,
                 "far teleport (6000, -6000) streams chunks within budget (max " +
                     std::to_string(maxChunks) + ")");
        ck.check(sim.debugPropCount() > 0,
                 "wilderness around (6000, -6000) generates props (" +
                     std::to_string(sim.debugPropCount()) + ")");
        syncAndRender();

        sim.debugTeleportPlayer(-7200.0, 4800.0);
        for (int i = 0; i < 30; ++i) {
            s.idle(1);
            maxChunks = std::max(maxChunks, sim.debugChunkCount());
        }
        ck.check(maxChunks <= 121,
                 "second far teleport keeps every loaded frame within budget (max " +
                     std::to_string(maxChunks) + ")");
        ck.check(std::isfinite(sim.debugPlayer().pos.x) && std::isfinite(sim.debugPlayer().pos.z),
                 "player coordinates stay finite at the far edge of the world");
    }

    // --- Determinism --------------------------------------------------------
    {
        re::World a(1234567U);
        re::World b(1234567U);
        a.update(0.0, 0.0, 0.0);
        b.update(0.0, 0.0, 0.0);

        bool sameTiles = true;
        for (int i = 0; i < 64 && sameTiles; ++i) {
            const int ix = -37 + i * 5;
            const int iz = 21 - i * 3;
            const re::TileInfo ta = a.computeTile(ix, iz);
            const re::TileInfo tb = b.computeTile(ix, iz);
            sameTiles = ta.type == tb.type && ta.color.r == tb.color.r && ta.color.g == tb.color.g &&
                        ta.color.b == tb.color.b && ta.color.a == tb.color.a;
        }
        bool sameProps = a.loadedChunks() == b.loadedChunks() && a.propCount() == b.propCount();
        if (sameProps) {
            for (const auto& entry : a.chunks()) {
                const auto it = b.chunks().find(entry.first);
                if (it == b.chunks().end() || it->second.props.size() != entry.second.props.size()) {
                    sameProps = false;
                    break;
                }
                for (size_t i = 0; i < entry.second.props.size(); ++i) {
                    const re::Prop& pa = entry.second.props[i];
                    const re::Prop& pb = it->second.props[i];
                    if (pa.kind != pb.kind || pa.x != pb.x || pa.z != pb.z || pa.seed != pb.seed) {
                        sameProps = false;
                        break;
                    }
                }
                if (!sameProps) break;
            }
        }
        ck.check(sameTiles && sameProps,
                 "the world is a pure function of its seed: two instances reproduce identical tiles and props");

        re::World c(7654321U);
        c.update(0.0, 0.0, 0.0);
        bool differs = false;
        for (int i = 0; i < 64 && !differs; ++i) {
            const int ix = -37 + i * 5;
            const int iz = 21 - i * 3;
            const re::TileInfo ta = a.computeTile(ix, iz);
            const re::TileInfo tc = c.computeTile(ix, iz);
            differs = ta.type != tc.type || ta.color.r != tc.color.r || ta.color.g != tc.color.g;
        }
        ck.check(differs, "a different seed produces a different world");
    }

    scene.shutdown();
    std::printf("\nSMOKE RESULT: %d passed, %d failed\n", ck.pass, ck.fail);
    std::fflush(stdout);
    return ck.fail == 0 ? 0 : 1;
}
