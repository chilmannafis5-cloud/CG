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

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "game/game.hpp"
#include "raylib.h"
#include "rlgl.h"

namespace {

using re::D2;
using re::Enemy;
using re::EnemyState;
using re::InputFrame;
using re::ScreenState;
using re::V2;
using re::pal::Ink;

constexpr float kStep = 1.0f / 60.0f;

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
// Shared helper used by smoke + capture scripts
// ---------------------------------------------------------------------------

struct Script {
    re::Game& game;
    void step(const InputFrame& f) { game.update(kStep, f); }
    void idle(int frames, V2 mouse = {640.0f, 360.0f}) {
        InputFrame f;
        f.mouse = mouse;
        for (int i = 0; i < frames; ++i) game.update(kStep, f);
    }
    void beginRun(V2 mouse = {820.0f, 360.0f}) {
        InputFrame f;
        f.mouse = mouse;
        f.confirmPressed = true;
        step(f);
    }
};

// ---------------------------------------------------------------------------
// Smoke test: deterministic, audio-free, renders every major state
// ---------------------------------------------------------------------------

struct Checker {
    int pass = 0;
    int fail = 0;
    void check(bool ok, const std::string& what) {
        std::printf("[%s] %s\n", ok ? "PASS" : "FAIL", what.c_str());
        std::fflush(stdout);
        if (ok) ++pass;
        else ++fail;
    }
};

void renderSmokeFrame(re::Game& game) {
    game.setViewport(1280.0f, 720.0f);
    BeginDrawing();
    game.render();
    EndDrawing();
}

int runSmoke(re::Game& game) {
    Checker ck;
    Script s{game};
    game.setViewport(1280.0f, 720.0f);

    // --- Title --------------------------------------------------------------
    s.idle(46, {300.0f, 454.0f});
    ck.check(game.state() == ScreenState::Title, "boots to Title screen");
    ck.check(game.debugChunkCount() > 0 && game.debugChunkCount() <= 121,
             "title loads chunks inside the 121-chunk budget (" + std::to_string(game.debugChunkCount()) + ")");
    ck.check(game.debugPropCount() > 20, "title generates village props (" + std::to_string(game.debugPropCount()) + ")");
    renderSmokeFrame(game);

    // --- Begin run ----------------------------------------------------------
    s.beginRun({840.0f, 340.0f});
    s.idle(42, {840.0f, 340.0f});
    ck.check(game.state() == ScreenState::Playing, "Enter starts a run");
    ck.check(game.debugPickupCount() >= 4, "village spawns at least 4 Primeval Stone pickups (" +
                                               std::to_string(game.debugPickupCount()) + ")");
    ck.check(game.debugPropCount() > 0, "village props exist after reset (" + std::to_string(game.debugPropCount()) + ")");
    ck.check(game.debugChunkCount() > 0 && game.debugChunkCount() <= 121,
             "run chunks inside budget (" + std::to_string(game.debugChunkCount()) + ")");
    renderSmokeFrame(game);

    // --- WASD movement ------------------------------------------------------
    {
        const D2 p0 = game.debugPlayer().pos;
        InputFrame mv;
        mv.mouse = {840.0f, 340.0f};
        mv.moveX = 1.0f;
        mv.moveY = 0.0f;
        for (int i = 0; i < 24; ++i) s.step(mv);
        const float moved = re::ddist(p0, game.debugPlayer().pos);
        ck.check(moved > 0.6f, "WASD moves Fang Yuan with damped acceleration (" + std::to_string(moved) + " units)");
    }

    // --- Pickup magnetism ---------------------------------------------------
    {
        const int before = game.debugStones();
        game.debugSetPlayer(5.0, 4.1);
        s.idle(46);
        ck.check(game.debugStones() > before, "walking near the village stone at (5.4, 4.1) collects it (" +
                                                  std::to_string(game.debugStones()) + " stones)");
    }

    // --- Slash combat -------------------------------------------------------
    {
        game.debugSetPlayer(-0.6, 2.6);
        game.debugRestorePlayer();
        s.idle(4);
        const int killsBefore = game.debugKills();
        const int enemiesBefore = game.debugEnemyCount();
        game.debugSpawnEnemyAt(1.55, 2.6, 1);
        ck.check(game.debugEnemyCount() == enemiesBefore + 1 && game.debugLastEnemy() != nullptr,
                 "debug spawn adds a Bloodfang Hound");
        for (int swing = 0; swing < 6 && game.debugLastEnemy() != nullptr && game.debugLastEnemy()->alive; ++swing) {
            Enemy* hound = game.debugLastEnemy();
            InputFrame af;
            af.mouse = game.debugProject(hound->pos.x, hound->pos.z, 0.8);
            af.attackPressed = true;
            s.step(af);
            InputFrame hold;
            hold.mouse = af.mouse;
            for (int i = 0; i < 24; ++i) s.step(hold);
        }
        ck.check(game.debugKills() == killsBefore + 1, "Crescent Sabre slashes kill a Bloodfang Hound (kills " +
                                                           std::to_string(game.debugKills()) + ")");
    }

    // --- Moonlight Gu along a Bezier ---------------------------------------
    {
        game.debugSetPlayer(-0.6, 2.6);
        game.debugRestorePlayer();
        s.idle(4);
        // A pickup dropped by the slain hound may have been drawn in; clear it from the
        // immediate area naturally by walking away, then return to an empty stage.
        game.debugSetPlayer(-0.6, 2.6);
        s.idle(2);
        const int killsBefore = game.debugKills();
        game.debugSpawnEnemyAt(1.75, 2.6, 1);
        Enemy* hound = game.debugLastEnemy();
        {
            InputFrame af;
            af.mouse = game.debugProject(hound->pos.x, hound->pos.z, 0.8);
            af.attackPressed = true;
            s.step(af);
        }
        s.idle(24, {750.0f, 360.0f});
        const float essBefore = game.debugPlayer().essence;
        InputFrame cast;
        cast.mouse = game.debugProject(7.0, 2.6, 0.8);
        cast.castPressed = true;
        s.step(cast);
        ck.check(game.debugProjectileCount() > 0, "Q launches a Moonlight Gu projectile");
        ck.check(game.debugPlayer().essence < essBefore - 10.0f,
                 "Moonlight Gu spends 15 primeval essence (essence now " +
                     std::to_string(game.debugPlayer().essence) + ")");
        InputFrame hold;
        hold.mouse = cast.mouse;
        for (int i = 0; i < 85 && game.debugKills() == killsBefore; ++i) s.step(hold);
        ck.check(game.debugKills() == killsBefore + 1, "Moonlight Gu hits and finishes the wounded hound");
    }

    // --- Dodge roll ---------------------------------------------------------
    {
        game.debugRestorePlayer();
        game.debugSetPlayer(-0.6, 2.6);
        s.idle(2);
        const D2 p0 = game.debugPlayer().pos;
        const float stamina0 = game.debugPlayer().stamina;
        InputFrame df;
        df.mouse = {840.0f, 340.0f};
        df.moveX = 1.0f;
        df.dodgePressed = true;
        s.step(df);
        ck.check(game.debugPlayer().rolling, "Shift/Space starts a dodge roll");
        ck.check(game.debugPlayer().stamina <= stamina0 - 29.0f,
                 "dodge spends 30 stamina (stamina now " + std::to_string(game.debugPlayer().stamina) + ")");
        s.idle(27, {840.0f, 340.0f});
        const float rolled = re::ddist(p0, game.debugPlayer().pos);
        ck.check(rolled > 2.0f, "dodge follows its Bezier path away from danger (" + std::to_string(rolled) + " units)");
        ck.check(!game.debugPlayer().rolling, "dodge completes within its roll duration");
        ck.check(game.debugPlayer().stamina < stamina0 - 15.0f, "stamina stays spent during its regeneration delay");
    }

    // --- Guard: hold RMB ----------------------------------------------------
    {
        game.debugRestorePlayer();
        game.debugSetPlayer(-0.6, 2.6);
        s.idle(2);
        InputFrame guard;
        guard.mouse = {840.0f, 340.0f};
        guard.blockHeld = true;
        s.step(guard);
        ck.check(game.debugPlayer().blocking, "holding RMB raises Fang Yuan's guard");

        game.debugSpawnEnemyAt(1.35, 2.6, 1);
        const float hp0 = game.debugPlayer().hp;
        const float st0 = game.debugPlayer().stamina;
        for (int i = 0; i < 74; ++i) s.step(guard);
        ck.check(game.debugPlayer().hp > hp0 - 16.0f, "a guarded hit deals only chip damage (" +
                                                        std::to_string(hp0 - game.debugPlayer().hp) + ")");
        ck.check(game.debugPlayer().stamina < st0 - 5.0f, "guarding a hit drains stamina");

        game.debugPlayer().stamina = 4.0f;
        bool broke = false;
        for (int i = 0; i < 240 && !broke; ++i) {
            s.step(guard);
            broke = game.debugPlayer().guardBreakT > 0.0f;
        }
        ck.check(broke, "a hit beyond the guard's stamina breaks it");

        // Perfect guard: raise the guard only in the last beat of the windup.
        game.debugPlayer().hp = 100.0f;
        game.debugPlayer().stamina = 100.0f;
        InputFrame relax;
        relax.mouse = {840.0f, 340.0f};
        bool parried = false;
        for (int i = 0; i < 260 && !parried; ++i) {
            const Enemy* hound = game.debugLastEnemy();
            const bool lateWindup = hound != nullptr && hound->alive && hound->state == EnemyState::Windup &&
                                    hound->stateT > hound->windupDur - 0.10f;
            InputFrame f = relax;
            f.blockHeld = lateWindup;
            s.step(f);
            hound = game.debugLastEnemy();
            parried = hound != nullptr && hound->state == EnemyState::Recover && hound->stateT < 0.0f;
        }
        ck.check(parried, "guarding within the parry window staggers the attacker");
    }

    // --- Villagers + market merchant ----------------------------------------
    {
        ck.check(game.debugVillagerCount() >= 15, "Gu Yue Village is populated (" +
                                                      std::to_string(game.debugVillagerCount()) + " villagers)");
        game.debugRestorePlayer();
        const D2 mp = game.debugMerchantPos();
        game.debugSetPlayer(mp.x + 1.2, mp.z + 0.8);
        s.idle(3);
        ck.check(game.debugMerchantNearby(), "the market merchant is detected nearby");
        game.debugSetWellStones(5);  // plentiful spring: the draught costs one stone
        game.debugPlayer().hp = 40.0f;
        game.debugSetStones(1);
        InputFrame buy;
        buy.mouse = {840.0f, 340.0f};
        buy.interactPressed = true;
        s.step(buy);
        ck.check(game.debugPlayer().hp > 60.0f && game.debugStones() == 0,
                 "E buys a spirit draught for one Primeval Stone");
        game.debugSetStones(0);
        game.debugPlayer().hp = game.debugPlayer().maxHp;

        // --- village life: buildings, trades, schedules, navigation --------
        ck.check(game.debugVillageBuildingCount() >= 25, "the village has semantic buildings (" +
                                                             std::to_string(game.debugVillageBuildingCount()) + ")");
        game.debugClearEnemies();  // isolate schedules from beast pressure
        game.debugSetClock(2.0f);  // 2 AM
        game.debugFastForwardVillage(180.0f);
        ck.check(game.debugVillagersInside() >= (game.debugVillagerCount() * 3) / 4,
                 "night sends the village home (" + std::to_string(game.debugVillagersInside()) + "/" +
                     std::to_string(game.debugVillagerCount()) + " indoors)");
        game.debugSetClock(5.0f);  // dawn: the wounded recover
        game.debugFastForwardVillage(1.0f);
        game.debugSetClock(12.0f);  // noon
        game.debugFastForwardVillage(90.0f);
        ck.check(game.debugVillagersInside() == 0, "daytime empties the houses into the trades");
        ck.check(game.debugNavBlocked(-14.5, -62.0), "navigation treats the clan pavilion as solid");
        ck.check(!game.debugNavBlocked(0.0, 0.0), "navigation leaves the training ground open");
        ck.check(game.debugNavReachable({0.0, 0.0}, {-16.0, 12.0}),
                 "villagers can path from the field to the market");
        ck.check(game.debugNavBlocked(20.0, 112.5), "the village wall is solid");
        ck.check(!game.debugNavBlocked(149.8, 0.2), "the east gate is an opening");
        ck.check(game.debugGroundHeight(0.0, -45.0) > 3.0f, "the ground climbs toward the north mountain");
        ck.check(std::fabs(game.debugGroundHeight(0.0, 0.0)) < 0.01f,
                 "the village sits on the middle terrace");
        ck.check(game.debugGroundHeight(14.0, -38.0) > 6.0f &&
                     game.debugGroundHeight(14.0, -36.0) < 1.0f,
                 "the terrace edge is a cliff away from the stairway");
        ck.check(game.debugNavReachable({0.0, -20.0}, {0.0, -45.0}),
                 "the grand stairway connects the terraces");
        ck.check(game.debugNavBlocked(40.0, -37.6),
                 "the cliff blocks movement away from the stairway");

        // --- resource loop: spring -> keeper -> treasury -> upkeep ----------
        game.debugSetWellStones(5);
        game.debugSetTreasuryStones(0);
        game.debugSetClock(9.0f);  // daytime: the keeper works the route
        game.debugFastForwardVillage(300.0f);
        ck.check(game.debugTreasuryStones() >= 3,
                 "the spring keeper carries stones to the clan treasury (treasury " +
                     std::to_string(game.debugTreasuryStones()) + ")");

        game.debugSetTreasuryStones(5);
        game.debugSetClock(9.0f);  // entering Day: the academy pays for lessons
        game.debugFastForwardVillage(1.0f);
        ck.check(!game.debugAcademyHalted(),
                 "the academy pays for its lessons when the treasury is full");

        game.debugSetTreasuryStones(0);
        game.debugSetClock(10.0f);  // re-enter Day with an empty treasury
        game.debugFastForwardVillage(1.0f);
        ck.check(game.debugAcademyHalted(), "an empty treasury halts the academy");

        game.debugSetClock(18.0f);  // dusk: guards draw their wages
        game.debugFastForwardVillage(1.0f);
        ck.check(game.debugUnpaidGuards() >= 1,
                 "unpaid guards are recorded when the treasury is empty");

        game.debugSetClock(9.0f);  // next morning: unpaid guards abandon the towers
        game.debugFastForwardVillage(2.0f);
        ck.check(game.debugGuardsOnDuty() == 0, "unpaid guards abandon their towers");

        game.debugSetTreasuryStones(12);
        game.debugSetClock(18.0f);  // pay the wages at dusk
        game.debugFastForwardVillage(1.0f);
        game.debugSetClock(9.0f);
        game.debugFastForwardVillage(2.0f);
        ck.check(game.debugGuardsOnDuty() >= 3, "paid guards return to their towers");

        // --- economy: scarcity prices and circulation ----------------------
        game.debugSetWellStones(5);
        ck.check(game.debugMerchantPrice() == 1, "the draught is cheap when the spring is full");
        game.debugSetWellStones(0);
        ck.check(game.debugMerchantPrice() == 2, "the draught is dear when the spring runs dry");
        game.debugSetWellStones(2);

        const D2 pdoor = game.debugPavilionDoor();
        game.debugSetPlayer(pdoor.x + 1.0, pdoor.z + 1.0);
        game.debugSetTreasuryStones(3);
        game.debugSetStones(2);
        s.idle(2);
        const int treasury0 = game.debugTreasuryStones();
        InputFrame donate;
        donate.mouse = {840.0f, 340.0f};
        donate.interactPressed = true;
        s.step(donate);
        ck.check(game.debugStones() == 1 && game.debugTreasuryStones() >= treasury0 + 1,
                 "E donates a Primeval Stone to the clan treasury");

        const D2 mp2 = game.debugMerchantPos();
        game.debugSetPlayer(mp2.x + 1.0, mp2.z + 0.8);
        game.debugSetWellStones(5);
        game.debugPlayer().hp = 30.0f;
        game.debugSetStones(2);
        s.idle(2);
        const int earn0 = game.debugMerchantEarnings();
        InputFrame buy2;
        buy2.mouse = {840.0f, 340.0f};
        buy2.interactPressed = true;
        s.step(buy2);
        ck.check(game.debugMerchantEarnings() == earn0 + 1, "the merchant banks what he is paid");
        game.debugSetTreasuryStones(0);
        game.debugSetClock(18.0f);
        game.debugFastForwardVillage(1.0f);
        ck.check(game.debugTreasuryStones() >= 1,
                 "the peddler's takings are taxed into the treasury at dusk");

        // --- security: beasts threaten, guards answer ----------------------
        game.debugSetTreasuryStones(12);
        game.debugSetClock(18.0f);
        game.debugFastForwardVillage(1.0f);  // pay the wages
        game.debugSetClock(9.0f);           // morning: guards take their posts
        game.debugFastForwardVillage(1.0f);
        game.debugClearEnemies();

        // Villagers flee home when a beast appears in the open.
        game.debugSetPlayer(30.0, 30.0);  // out of the beast's target choice
        const D2 shop3 = game.debugMerchantPos();
        game.debugSpawnEnemyAt(shop3.x + 1.2, shop3.z + 0.6, 1);
        game.debugFastForwardCombat(1.6f);
        ck.check(game.debugVillagersFleeing() >= 1, "villagers flee home when a beast gets near");

        // Paid guards strike from their posts.
        game.debugClearEnemies();
        const D2 post = game.debugGuardOnDutyPost();
        game.debugSpawnEnemyAt(post.x + 1.5, post.z + 1.0, 1);
        const float fodderHp0 = game.debugLastEnemy()->hp;
        game.debugFastForwardCombat(1.5f);
        ck.check(game.debugLastEnemy()->hp < fodderHp0, "guards strike beasts that come near their post");

        // Unpaid guards leave the posts undefended.
        game.debugSetTreasuryStones(0);
        game.debugSetClock(18.0f);
        game.debugFastForwardVillage(1.0f);
        game.debugSetClock(9.0f);
        game.debugFastForwardVillage(1.0f);
        game.debugClearEnemies();
        game.debugSpawnEnemyAt(post.x + 1.5, post.z + 1.0, 1);
        const float unpHp0 = game.debugLastEnemy()->hp;
        game.debugFastForwardCombat(1.5f);
        ck.check(game.debugLastEnemy()->hp >= unpHp0, "unpaid guards leave the posts undefended");

        // Beasts maul villagers: they are wounded and leave the trades.
        game.debugClearEnemies();
        game.debugSetPlayer(30.0, 30.0);
        const D2 shop4 = game.debugMerchantPos();
        for (int i = 0; i < 3; ++i) game.debugSpawnEnemyAt(shop4.x + 0.9 + 0.4 * i, shop4.z, 1);
        game.debugFastForwardCombat(30.0f);
        ck.check(game.debugWoundedVillagers() >= 1,
                 "a mauled villager is wounded and leaves the trades");

        // --- wolf tide: the first emergent event ----------------------------
        game.debugClearEnemies();
        game.debugSetDay(2);
        game.debugSetClock(22.0f);  // Night entry -> the tide begins
        game.debugFastForwardVillage(1.0f);
        ck.check(game.debugWolfTideActive(), "a wolf tide begins on the second night");
        ck.check(game.debugTideWolves() >= 6, "the tide brings a wolf pack (" +
                                                  std::to_string(game.debugTideWolves()) + ")");
        game.debugFastForwardCombat(4.0f);
        ck.check(game.debugTideWolves() > 0, "the pack presses the village");
        game.debugSetClock(5.0f);  // Dawn entry -> the tide breaks
        game.debugFastForwardVillage(1.0f);
        ck.check(!game.debugWolfTideActive(), "dawn breaks the wolf tide");
        ck.check(game.debugTideWolves() == 0, "surviving wolves scatter at dawn");

        // --- relationships: the village remembers --------------------------
        game.debugSetClock(9.0f);
        game.debugFastForwardVillage(210.0f);  // wounds heal, routines settle
        game.debugSetLoyalty(0.0f);
        const float loyalty0 = game.debugAverageLoyalty();
        game.debugSetTreasuryStones(0);
        game.debugSetClock(18.0f);
        game.debugFastForwardVillage(1.0f);  // guards go unpaid
        ck.check(game.debugAverageLoyalty() < loyalty0 - 0.01f, "unpaid guards lose faith in the clan");

        game.debugSetLoyalty(0.8f);  // devoted guards
        game.debugSetClock(9.0f);
        game.debugFastForwardVillage(2.0f);
        ck.check(game.debugGuardsOnDuty() >= 3, "loyal guards stand their posts even when unpaid");

        game.debugSetWellStones(0);         // scarce spring: base price 2
        game.debugSetMerchantOpinion(0.5f);  // ...but the peddler likes you
        ck.check(game.debugMerchantPrice() == 1, "a merchant who likes you lowers his price");
        game.debugSetMerchantOpinion(0.0f);

        const D2 shop5 = game.debugMerchantPos();
        game.debugSetPlayer(shop5.x + 1.0, shop5.z + 0.8);
        game.debugSetWellStones(5);
        game.debugPlayer().hp = 20.0f;
        game.debugSetStones(3);
        s.idle(2);
        const float op0 = game.debugMerchantOpinion();
        InputFrame buy3;
        buy3.mouse = {840.0f, 340.0f};
        buy3.interactPressed = true;
        s.step(buy3);
        ck.check(game.debugMerchantOpinion() > op0, "buying from the peddler warms him to you");

        // --- grain and hunger ----------------------------------------------
        game.debugSetClock(9.0f);
        game.debugFastForwardVillage(1.0f);
        game.debugSetGranaryGrain(10);
        game.debugSetClock(5.0f);  // dawn harvest
        game.debugFastForwardVillage(1.0f);
        ck.check(game.debugGranaryGrain() > 10, "the dawn harvest fills the granary (" +
                                                    std::to_string(game.debugGranaryGrain()) + ")");

        game.debugSetGranaryGrain(0);
        game.debugSetClock(18.0f);  // evening meal
        game.debugFastForwardVillage(1.0f);
        ck.check(game.debugHungryVillagers() == game.debugVillagerCount(),
                 "an empty granary leaves the village hungry");

        game.debugSetGranaryGrain(60);
        game.debugSetClock(19.0f);  // re-enter dusk
        game.debugFastForwardVillage(1.0f);
        ck.check(game.debugHungryVillagers() == 0, "a stocked granary feeds the village");

        // --- pairwise bonds: an evening at the tavern ----------------------
        game.debugSetClock(17.5f);  // dusk
        game.debugFastForwardVillage(90.0f);
        ck.check(game.debugMaxBond() > 0.03f, "villagers who share the tavern warm to each other (" +
                                                  std::to_string(game.debugMaxBond()) + ")");

        // --- dialogue: villagers answer ------------------------------------
        game.debugSetClock(12.0f);
        game.debugFastForwardVillage(2.0f);
        int talkTarget = -1;
        for (int i = 0; i < game.debugVillagerCount(); ++i) {
            const D2 vp = game.debugVillagerPos(i);
            if (ddist(vp, game.debugMerchantPos()) > 4.0 &&
                ddist(vp, D2{re::ALTAR_X, re::ALTAR_Z}) > 6.0 &&
                ddist(vp, game.debugPavilionDoor()) > 6.0) {
                talkTarget = i;
                break;
            }
        }
        ck.check(talkTarget >= 0, "a villager stands clear of the shop, altar and pavilion");
        if (talkTarget >= 0) {
            const D2 vp = game.debugVillagerPos(talkTarget);
            game.debugSetPlayer(vp.x + 0.6, vp.z + 0.4);
            s.idle(2);
            InputFrame talk;
            talk.mouse = {840.0f, 340.0f};
            talk.interactPressed = true;
            s.step(talk);
            ck.check(!game.debugLastSpeech().empty(), "E talks to a nearby villager");
        }

        // --- market day -----------------------------------------------------
        game.debugSetDay(3);
        game.debugSetClock(9.0f);  // Day entry
        game.debugFastForwardVillage(1.0f);
        ck.check(game.debugMarketDay(), "market day gathers the village");
        game.debugSetWellStones(0);
        ck.check(game.debugMerchantPrice() == 1, "market day discounts the peddler's wares");
        game.debugSetClock(18.0f);  // dusk closes the market
        game.debugFastForwardVillage(1.0f);
        ck.check(!game.debugMarketDay(), "the market closes at dusk");

        // --- gate policy ----------------------------------------------------
        game.debugSetDay(1);
        game.debugSetTreasuryStones(12);
        game.debugSetClock(18.0f);
        game.debugFastForwardVillage(1.0f);  // pay wages
        game.debugSetClock(22.0f);
        game.debugFastForwardVillage(1.0f);  // nightfall
        ck.check(game.debugGatesClosed(), "paid guards bar the gates at nightfall");

        game.debugSetTreasuryStones(0);
        game.debugSetClock(18.0f);
        game.debugFastForwardVillage(1.0f);  // no wages
        game.debugSetClock(22.0f);
        game.debugFastForwardVillage(1.0f);
        ck.check(!game.debugGatesClosed(), "unpaid guards leave the gates open");
        game.debugSetClock(5.0f);
        game.debugFastForwardVillage(1.0f);  // dawn reopens them
        ck.check(!game.debugGatesClosed(), "dawn reopens the gates");

        game.debugClearEnemies();
        game.debugRestorePlayer();
        game.debugSetClock(9.0f);
    }

    // --- Smooth rotation + close-up zoom ------------------------------------
    {
        InputFrame rot;
        rot.mouse = {640.0f, 360.0f};
        rot.rotateAxis = 1.0f;
        const float yaw0 = game.debugCameraYaw();
        for (int i = 0; i < 30; ++i) s.step(rot);
        ck.check(std::fabs(game.debugCameraYaw() - yaw0) > 0.2f,
                 "Z/X rotates the view smoothly (" + std::to_string(game.debugCameraYaw() - yaw0) +
                     " rad)");
        game.debugResetCameraYaw();

        InputFrame zin;
        zin.mouse = {640.0f, 360.0f};
        zin.wheel = 5.0f;
        s.step(zin);
        ck.check(game.debugZoom() > 1.6f, "wheel zoom reaches a close-up lens (" +
                                             std::to_string(game.debugZoom()) + "x)");
        InputFrame zout;
        zout.mouse = {640.0f, 360.0f};
        zout.wheel = -5.0f;
        s.step(zout);
    }

    // --- Camera toggle + RTS move order ------------------------------------
    {
        InputFrame tf;
        tf.mouse = {640.0f, 360.0f};
        tf.toggleCameraPressed = true;
        s.step(tf);
        ck.check(game.debugCameraMode() == re::CameraMode::Rts, "C/Tab switches to the RTS camera");
        s.idle(20);
        game.debugRestorePlayer();
        game.debugSetPlayer(-0.6, 2.6);
        s.idle(10);
        const D2 p0 = game.debugPlayer().pos;
        InputFrame order;
        order.mouse = game.debugProject(1.4, 2.6, 0.0);
        order.rmbPressed = true;
        s.step(order);
        InputFrame hold;
        hold.mouse = order.mouse;
        for (int i = 0; i < 44; ++i) s.step(hold);
        const float walked = re::ddist(p0, game.debugPlayer().pos);
        ck.check(walked > 1.0f, "RTS right-click issues a move order (" + std::to_string(walked) + " units walked)");

        InputFrame back;
        back.mouse = {640.0f, 360.0f};
        back.toggleCameraPressed = true;
        s.step(back);
        ck.check(game.debugCameraMode() == re::CameraMode::Locked, "C/Tab returns to the Locked camera");
    }

    // --- Spirit Gu Altar ----------------------------------------------------
    {
        game.debugRestorePlayer();
        game.debugSetPlayer(re::ALTAR_X, re::ALTAR_Z + 3.25);
        const V2 altarAim = game.debugProject(re::ALTAR_X, re::ALTAR_Z, 0.8);
        s.idle(46, altarAim);
        ck.check(game.debugAltarNearby(), "Spirit Gu Altar is detected within interaction range");
        game.debugSetStones(2);
        s.idle(1, altarAim);
        InputFrame offer;
        offer.mouse = altarAim;
        offer.interactPressed = true;
        s.step(offer);
        ck.check(game.state() == ScreenState::Playing, "the altar refuses an offering with fewer than 5 stones");
        s.idle(6, altarAim);
        game.debugSetStones(5);
        s.idle(2, altarAim);
        renderSmokeFrame(game);
        InputFrame offer5;
        offer5.mouse = altarAim;
        offer5.interactPressed = true;
        s.step(offer5);
        ck.check(game.state() == ScreenState::Victory, "offering 5 stones at the altar triggers Victory");
        s.idle(20, altarAim);
        renderSmokeFrame(game);
    }

    // --- Restart, pause, help ----------------------------------------------
    {
        InputFrame rf;
        rf.mouse = {640.0f, 360.0f};
        rf.confirmPressed = true;
        s.step(rf);
        ck.check(game.state() == ScreenState::Playing, "Enter restarts from the Victory screen");
        ck.check(game.debugStones() == 0 && game.debugKills() == 0, "restart clears stones and kills");
        s.idle(40, {840.0f, 340.0f});
        renderSmokeFrame(game);

        InputFrame pf;
        pf.mouse = {640.0f, 360.0f};
        pf.pausePressed = true;
        s.step(pf);
        ck.check(game.state() == ScreenState::Paused, "P pauses the run");
        renderSmokeFrame(game);
        InputFrame pr;
        pr.mouse = {640.0f, 360.0f};
        pr.escapePressed = true;
        s.step(pr);
        ck.check(game.state() == ScreenState::Playing, "Esc resumes from pause");

        InputFrame hf;
        hf.mouse = {640.0f, 360.0f};
        hf.helpPressed = true;
        s.step(hf);
        ck.check(game.debugHelpVisible(), "H opens the Field Manual");
        InputFrame hx;
        hx.mouse = {640.0f, 360.0f};
        hx.escapePressed = true;
        s.step(hx);
        ck.check(!game.debugHelpVisible() && game.state() == ScreenState::Playing, "Esc closes the Field Manual without pausing");
    }

    // --- Defeat -------------------------------------------------------------
    {
        game.debugRestorePlayer();
        game.debugSetPlayer(-0.6, 2.6);
        s.idle(4);
        game.debugPlayer().hp = 10.0f;
        game.debugSpawnEnemyAt(1.45, 2.6, 2);
        int guard = 0;
        while (game.state() == ScreenState::Playing && guard++ < 180) s.idle(1);
        ck.check(game.state() == ScreenState::Defeat, "a killing blow ends the run in Defeat");
        s.idle(24, {640.0f, 360.0f});
        renderSmokeFrame(game);

        InputFrame rr;
        rr.mouse = {840.0f, 340.0f};
        rr.restartPressed = true;
        s.step(rr);
        ck.check(game.state() == ScreenState::Playing, "R restarts from the Defeat screen");
        s.idle(42, {840.0f, 340.0f});
    }

    // --- Far teleport + chunk streaming ------------------------------------
    {
        int maxChunks = 0;
        game.debugSetPlayer(6000.0, -6000.0);
        for (int i = 0; i < 30; ++i) {
            s.idle(1);
            maxChunks = std::max(maxChunks, game.debugChunkCount());
        }
        ck.check(maxChunks > 0 && maxChunks <= 121, "far teleport (6000, -6000) streams chunks within budget (max " +
                                                        std::to_string(maxChunks) + ")");
        ck.check(game.debugPropCount() > 0, "wilderness around (6000, -6000) generates props (" +
                                                std::to_string(game.debugPropCount()) + ")");
        renderSmokeFrame(game);

        game.debugSetPlayer(-7200.0, 4800.0);
        for (int i = 0; i < 30; ++i) {
            s.idle(1);
            maxChunks = std::max(maxChunks, game.debugChunkCount());
        }
        ck.check(maxChunks <= 121, "second far teleport keeps every loaded frame within budget (max " +
                                       std::to_string(maxChunks) + ")");
        ck.check(std::isfinite(game.debugPlayer().pos.x) && std::isfinite(game.debugPlayer().pos.z),
                 "player coordinates stay finite at the far edge of the world");
    }

    // --- Determinism: the world is a pure function of (seed, x, z) ---------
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

    std::printf("\nSMOKE RESULT: %d passed, %d failed\n", ck.pass, ck.fail);
    std::fflush(stdout);
    return ck.fail == 0 ? 0 : 1;
}

// ---------------------------------------------------------------------------
// Capture mode: scripted verification screenshots
// ---------------------------------------------------------------------------

bool saveScreenshot(const std::filesystem::path& dir, const std::string& name) {
    // The capture happens mid-frame, before EndDrawing() would normally flush
    // raylib's render batch. Push pending vertices to the framebuffer first.
    rlDrawRenderBatchActive();
    Image img = LoadImageFromScreen();
    if (img.data == nullptr) {
        std::printf("[capture] FAILED to read screen for %s\n", name.c_str());
        return false;
    }
    const std::filesystem::path path = dir / (name + ".png");
    ExportImage(img, path.string().c_str());
    UnloadImage(img);
    const bool ok = std::filesystem::exists(path) && std::filesystem::file_size(path) > 1024;
    std::printf("[capture] %s %s\n", ok ? "saved" : "FAILED", path.string().c_str());
    std::fflush(stdout);
    return ok;
}

int runCapture(re::Game& game, const std::string& dirArg) {
    const std::filesystem::path dir = std::filesystem::path(dirArg);
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    if (ec) {
        std::printf("[capture] cannot create directory %s\n", dir.string().c_str());
        return 1;
    }
    Script s{game};
    int okCount = 0;
    int failCount = 0;
    auto shot = [&](const std::string& name) {
        game.setViewport(1280.0f, 720.0f);
        BeginDrawing();
        game.render();
        const bool ok = saveScreenshot(dir, name);
        EndDrawing();
        if (ok) ++okCount;
        else ++failCount;
    };

    // 1. Title screen ---------------------------------------------------------
    s.idle(64, {300.0f, 454.0f});
    shot("title");

    // 2. Locked-view gameplay (opening guidance toast still visible) ----------
    s.beginRun({840.0f, 360.0f});
    s.idle(46, {840.0f, 360.0f});
    shot("gameplay_locked");

    // 2a. Close-up: vector detail at maximum zoom, view rotated -----------------
    {
        game.debugSetLockedZoom(4.2f);
        InputFrame rot;
        rot.mouse = {840.0f, 360.0f};
        rot.rotateAxis = 1.0f;
        for (int i = 0; i < 24; ++i) s.step(rot);
        s.idle(40, {840.0f, 360.0f});
        shot("closeup");
        game.debugSetLockedZoom(1.28f);
        game.debugResetCameraYaw();
        s.idle(34, {840.0f, 360.0f});
    }

    // 2b. Market square: stalls, well, villagers and the peddler's price -------
    {
        const D2 shop = game.debugMerchantPos();
        game.debugSetPlayer(shop.x + 1.0, shop.z + 0.9);
        s.idle(58, {840.0f, 360.0f});
        shot("market");
        game.debugSetPlayer(-0.6, 2.6);
        s.idle(50, {840.0f, 360.0f});
    }

    // 3. RTS-view gameplay (zoomed out; camera toast visible) -----------------
    {
        InputFrame tf;
        tf.mouse = {840.0f, 360.0f};
        tf.toggleCameraPressed = true;
        s.step(tf);
        s.idle(36, {840.0f, 360.0f});
        shot("gameplay_rts");
    }

    // 3b. Rotated view: the same village seen from the far side --------------
    {
        InputFrame rot;
        rot.mouse = {840.0f, 360.0f};
        rot.rotateAxis = 1.0f;
        for (int i = 0; i < 72; ++i) s.step(rot);
        s.idle(24, {840.0f, 360.0f});
        shot("rotated");
        game.debugResetCameraYaw();
        s.idle(20, {840.0f, 360.0f});
    }

    // 3c. Town overview: the whole walled compound at eagle-eye zoom --------
    {
        InputFrame zout;
        zout.mouse = {840.0f, 360.0f};
        zout.wheel = -10.0f;
        s.step(zout);
        s.step(zout);
        s.idle(40, {840.0f, 360.0f});
        shot("town");
        InputFrame zin;
        zin.mouse = {840.0f, 360.0f};
        zin.wheel = 10.0f;
        s.step(zin);
        s.step(zin);
        s.idle(20, {840.0f, 360.0f});
    }

    // 4. Combat: slash arc, Moonlight Gu in flight, enemy telegraphs ----------
    {
        InputFrame tb;
        tb.mouse = {840.0f, 360.0f};
        tb.toggleCameraPressed = true;
        s.step(tb);
        s.idle(18, {840.0f, 360.0f});
        game.debugRestorePlayer();
        game.debugSetPlayer(-0.6, 2.6);
        s.idle(12, {820.0f, 360.0f});
        game.debugSpawnEnemyAt(1.75, 2.32, 1);
        game.debugSpawnEnemyAt(-2.15, 1.25, 2);
        const V2 aim = game.debugProject(1.75, 2.32, 0.8);
        s.idle(25, aim);
        InputFrame cast;
        cast.mouse = game.debugProject(7.5, 2.35, 0.8);
        cast.castPressed = true;
        s.step(cast);
        InputFrame hold;
        hold.mouse = aim;
        for (int i = 0; i < 4; ++i) s.step(hold);
        InputFrame slash;
        slash.mouse = aim;
        slash.attackPressed = true;
        s.step(slash);
        for (int i = 0; i < 3; ++i) s.step(hold);
        InputFrame guard;
        guard.mouse = aim;
        guard.blockHeld = true;
        s.step(guard);
        s.step(guard);
        shot("combat");
    }

    // 5. Altar ready (five stones, prompt visible, marker pulsing) ------------
    {
        game.debugRestorePlayer();
        game.debugSetStones(5);
        game.debugSetPlayer(re::ALTAR_X, re::ALTAR_Z + 3.2);
        const V2 altarAim = game.debugProject(re::ALTAR_X, re::ALTAR_Z, 0.8);
        s.idle(48, altarAim);
        shot("altar_ready");

        // 6. Field manual overlaying the frozen game -------------------------
        InputFrame hf;
        hf.mouse = altarAim;
        hf.helpPressed = true;
        s.step(hf);
        shot("help");
        InputFrame hc;
        hc.mouse = altarAim;
        hc.helpPressed = true;
        s.step(hc);

        // 7. Pause menu -------------------------------------------------------
        InputFrame pf;
        pf.mouse = {640.0f, 360.0f};
        pf.pausePressed = true;
        s.step(pf);
        shot("pause");

        InputFrame pr;
        pr.mouse = altarAim;
        pr.escapePressed = true;
        s.step(pr);

        // 8. Victory ----------------------------------------------------------
        InputFrame offer;
        offer.mouse = altarAim;
        offer.interactPressed = true;
        s.step(offer);
        s.idle(28, altarAim);
        shot("victory");
    }

    // 9. Defeat ---------------------------------------------------------------
    {
        InputFrame rf;
        rf.mouse = {820.0f, 360.0f};
        rf.restartPressed = true;
        s.step(rf);
        s.idle(10, {820.0f, 360.0f});
        game.debugRestorePlayer();
        game.debugSetPlayer(-0.6, 2.6);
        s.idle(6, {820.0f, 360.0f});
        game.debugRestorePlayer();
        game.debugPlayer().hp = 12.0f;
        game.debugSpawnEnemyAt(1.5, 2.6, 2);
        int guard = 0;
        while (game.state() == ScreenState::Playing && guard++ < 200) s.idle(1, {820.0f, 360.0f});
        s.idle(24, {640.0f, 360.0f});
        shot("defeat");
    }

    std::printf("\nCAPTURE RESULT: %d saved, %d failed -> %s\n", okCount, failCount, dir.string().c_str());
    std::fflush(stdout);
    return failCount == 0 ? 0 : 1;
}

// ---------------------------------------------------------------------------
// Soak mode: long headless multi-day runs with passive input. After confirming
// into Playing, each run performs one setup-only debugSetPlayer relocation to
// park the player at the Spirit Gu Altar (identical in both runs); thereafter
// input is passive, with no further debug mutations and no rendering. Every
// simulated day boundary records a snapshot of public state; two fresh runs
// must replay identically and every day must satisfy the simulation's resource,
// population and finiteness invariants.
// ---------------------------------------------------------------------------

// One simulated day at DAY_LENGTH_SECONDS, expressed in fixed 1/60 s steps.
constexpr int kSoakStepsPerDay = static_cast<int>(re::DAY_LENGTH_SECONDS) * 60;

// Parked player coordinates for soak setup (Spirit Gu Altar).
constexpr double kSoakParkX = 15.5;
constexpr double kSoakParkZ = -7.0;

// Resource ceilings mirrored from the village tuning (granary cap lives in
// game_village.cpp, the well cap next to it, so the numbers are restated here).
constexpr int kSoakWellCap = 5;
constexpr int kSoakGranaryCap = 60;
constexpr int kSoakMaxChunks = 121;         // matches the streaming budget
constexpr int kSoakMaxEnemies = 256;
constexpr int kSoakMaxPickups = 1024;
constexpr int kSoakMaxProjectiles = 256;
constexpr float kSoakEps = 1e-3f;           // tiny tolerance for vital ranges

// Everything the harness watches at a simulated day boundary.
struct SoakDay {
    int day = 0;
    ScreenState state = ScreenState::Title;
    uint64_t hash = 0;
    double px = 0.0, pz = 0.0;
    float hp = 0.0f, maxHp = 0.0f;
    float stamina = 0.0f, maxStamina = 0.0f;
    float essence = 0.0f, maxEssence = 0.0f;
    float loyalty = 0.0f, bond = 0.0f, opinion = 0.0f;
    int well = 0, treasury = 0, granary = 0;
    int unpaid = 0, guards = 0, price = 0, earnings = 0;
    int market = 0, tide = 0, tideWolves = 0, gates = 0;
    int wounded = 0, hungry = 0, inside = 0, fleeing = 0;
    int villagers = 0, buildings = 0, chunks = 0, props = 0;
    int enemies = 0, pickups = 0, projectiles = 0;
    bool positionsFinite = true;  // player + every sampled villager position
};

struct SoakRun {
    std::vector<SoakDay> days;
    int steps = 0;
    bool playedThrough = true;  // never left ScreenState::Playing
    ScreenState endState = ScreenState::Title;
    uint64_t finalHash = 0;
    int marketStarts = 0, marketEnds = 0;
    int tideStarts = 0, tideEnds = 0;
};

SoakDay soakSnapshot(const re::Game& game, int day) {
    SoakDay d;
    d.day = day;
    d.state = game.state();
    d.hash = game.stateHash();
    const re::Player& pl = game.debugPlayer();
    d.px = pl.pos.x;
    d.pz = pl.pos.z;
    d.hp = pl.hp;
    d.maxHp = pl.maxHp;
    d.stamina = pl.stamina;
    d.maxStamina = pl.maxStamina;
    d.essence = pl.essence;
    d.maxEssence = pl.maxEssence;
    d.positionsFinite = std::isfinite(d.px) && std::isfinite(d.pz);
    for (int i = 0; i < game.debugVillagerCount(); ++i) {
        const D2 vp = game.debugVillagerPos(i);
        if (!std::isfinite(vp.x) || !std::isfinite(vp.z)) d.positionsFinite = false;
    }
    d.loyalty = game.debugAverageLoyalty();
    d.bond = game.debugMaxBond();
    d.opinion = game.debugMerchantOpinion();
    d.well = game.debugWellStones();
    d.treasury = game.debugTreasuryStones();
    d.granary = game.debugGranaryGrain();
    d.unpaid = game.debugUnpaidGuards();
    d.guards = game.debugGuardsOnDuty();
    d.price = game.debugMerchantPrice();
    d.earnings = game.debugMerchantEarnings();
    d.market = game.debugMarketDay() ? 1 : 0;
    d.tide = game.debugWolfTideActive() ? 1 : 0;
    d.tideWolves = game.debugTideWolves();
    d.gates = game.debugGatesClosed() ? 1 : 0;
    d.wounded = game.debugWoundedVillagers();
    d.hungry = game.debugHungryVillagers();
    d.inside = game.debugVillagersInside();
    d.fleeing = game.debugVillagersFleeing();
    d.villagers = game.debugVillagerCount();
    d.buildings = game.debugVillageBuildingCount();
    d.chunks = game.debugChunkCount();
    d.props = game.debugPropCount();
    d.enemies = game.debugEnemyCount();
    d.pickups = game.debugPickupCount();
    d.projectiles = game.debugProjectileCount();
    return d;
}

// All sampled values finite?
bool soakAllFinite(const SoakDay& d) {
    const double floats[] = {d.px, d.pz, d.hp, d.maxHp, d.stamina, d.maxStamina, d.essence,
                             d.maxEssence, d.loyalty, d.bond, d.opinion};
    for (const double v : floats) {
        if (!std::isfinite(v)) return false;
    }
    return true;
}

// Empty string = the day satisfies every invariant; otherwise the reason.
std::string soakDayViolation(const SoakDay& d, const SoakDay& base) {
    if (!soakAllFinite(d)) return "a sampled value is not finite";
    if (!d.positionsFinite) return "a player or villager position is not finite";
    if (d.hp < -kSoakEps || d.hp > d.maxHp + kSoakEps) return "player hp outside [0, max]";
    if (d.stamina < -kSoakEps || d.stamina > d.maxStamina + kSoakEps) return "player stamina outside [0, max]";
    if (d.essence < -kSoakEps || d.essence > d.maxEssence + kSoakEps) return "player essence outside [0, max]";
    if (d.loyalty < -1.0f - kSoakEps || d.loyalty > 1.0f + kSoakEps) return "average loyalty outside [-1, 1]";
    if (d.bond < -1.0f - kSoakEps || d.bond > 1.0f + kSoakEps) return "max bond outside [-1, 1]";
    if (d.opinion < -1.0f - kSoakEps || d.opinion > 1.0f + kSoakEps) return "merchant opinion outside [-1, 1]";
    if (d.price < 1 || d.price > 3) return "merchant price outside [1, 3]";
    if (d.villagers <= 0 || d.villagers != base.villagers) return "villager count changed or empty";
    if (d.buildings <= 0 || d.buildings != base.buildings) return "building count changed or empty";
    if (d.chunks <= 0 || d.chunks > kSoakMaxChunks) return "chunk count outside (0, 121]";
    if (d.props <= 0) return "no props loaded";
    if (d.well < 0 || d.well > kSoakWellCap) return "well stones outside [0, 5]";
    if (d.treasury < 0 || d.treasury > re::TREASURY_STONE_CAP) return "treasury stones outside [0, 18]";
    if (d.granary < 0 || d.granary > kSoakGranaryCap) return "granary grain outside [0, 60]";
    if (d.unpaid < 0) return "unpaid guards negative";
    if (d.enemies < 0 || d.enemies > kSoakMaxEnemies) return "enemy count outside [0, 256]";
    if (d.pickups < 0 || d.pickups > kSoakMaxPickups) return "pickup count outside [0, 1024]";
    if (d.projectiles < 0 || d.projectiles > kSoakMaxProjectiles) return "projectile count outside [0, 256]";
    return "";
}

// nullptr = identical, otherwise the first differing snapshot field.
const char* soakDayMismatch(const SoakDay& a, const SoakDay& b) {
#define SOAK_CMP(field) \
    if (a.field != b.field) return #field;
    SOAK_CMP(state)
    SOAK_CMP(hash)
    SOAK_CMP(px)
    SOAK_CMP(pz)
    SOAK_CMP(hp)
    SOAK_CMP(maxHp)
    SOAK_CMP(stamina)
    SOAK_CMP(maxStamina)
    SOAK_CMP(essence)
    SOAK_CMP(maxEssence)
    SOAK_CMP(loyalty)
    SOAK_CMP(bond)
    SOAK_CMP(opinion)
    SOAK_CMP(well)
    SOAK_CMP(treasury)
    SOAK_CMP(granary)
    SOAK_CMP(unpaid)
    SOAK_CMP(guards)
    SOAK_CMP(price)
    SOAK_CMP(earnings)
    SOAK_CMP(market)
    SOAK_CMP(tide)
    SOAK_CMP(tideWolves)
    SOAK_CMP(gates)
    SOAK_CMP(wounded)
    SOAK_CMP(hungry)
    SOAK_CMP(inside)
    SOAK_CMP(fleeing)
    SOAK_CMP(villagers)
    SOAK_CMP(buildings)
    SOAK_CMP(chunks)
    SOAK_CMP(props)
    SOAK_CMP(enemies)
    SOAK_CMP(pickups)
    SOAK_CMP(projectiles)
    SOAK_CMP(positionsFinite)
#undef SOAK_CMP
    return nullptr;
}

// One headless run: confirm from Title, then `days` of passive fixed steps.
SoakRun soakRunGame(re::Game& game, int days) {
    Script s{game};
    game.setViewport(1280.0f, 720.0f);

    InputFrame begin;
    begin.mouse = {640.0f, 360.0f};
    begin.confirmPressed = true;
    s.step(begin);

    // Safe relocation: park the player at the Spirit Gu Altar so enemies
    // spawn in outer chunks and target villagers before reaching us.
    game.debugSetPlayer(kSoakParkX, kSoakParkZ);

    // Passive input only: centre-cross mouse, no movement, no edges.
    InputFrame passive;
    passive.mouse = {640.0f, 360.0f};

    SoakRun run;
    bool prevMarket = game.debugMarketDay();
    bool prevTide = game.debugWolfTideActive();
    const int total = days * kSoakStepsPerDay;
    for (int step = 1; step <= total; ++step) {
        game.update(kStep, passive);
        ++run.steps;
        if (game.debugMarketDay() != prevMarket) {
            if (game.debugMarketDay()) ++run.marketStarts;
            else ++run.marketEnds;
            prevMarket = game.debugMarketDay();
        }
        if (game.debugWolfTideActive() != prevTide) {
            if (game.debugWolfTideActive()) ++run.tideStarts;
            else ++run.tideEnds;
            prevTide = game.debugWolfTideActive();
        }
        if (game.state() != ScreenState::Playing) {
            run.playedThrough = false;
            const int day = (step + kSoakStepsPerDay - 1) / kSoakStepsPerDay;
            std::printf("[soak] run left Playing at step %d/%d (day %d, %.1f%% through, hp %.1f, tide %d, enemies %d)\n",
                        step, total, day, 100.0 * step / kSoakStepsPerDay, game.debugPlayer().hp,
                        game.debugWolfTideActive() ? 1 : 0, game.debugEnemyCount());
            std::fflush(stdout);
            break;
        }
        if (step % kSoakStepsPerDay == 0) {
            run.days.push_back(soakSnapshot(game, step / kSoakStepsPerDay));
        }
    }
    run.endState = game.state();
    run.finalHash = game.stateHash();
    return run;
}

int runSoak(int days) {
    const double t0 = GetTime();
    const int totalSteps = days * kSoakStepsPerDay;
    Checker ck;
    std::printf("[soak] %d in-game days, %d fixed 1/60 s steps per run, passive input\n", days, totalSteps);
    std::printf("[soak] setup: both runs park the player at (%.2f, %.2f) with one setup-only relocation; passive input thereafter\n",
                kSoakParkX, kSoakParkZ);
    std::fflush(stdout);

    SoakRun runA;
    SoakRun runB;
    {
        re::Game game;
        game.init(false);
        runA = soakRunGame(game, days);
        game.shutdown();
    }
    {
        re::Game game;
        game.init(false);
        runB = soakRunGame(game, days);
        game.shutdown();
    }

    // --- stayed in Playing for the whole soak --------------------------------
    ck.check(runA.playedThrough, "run A stays in Playing for the whole soak (ends in state " +
                                     std::to_string(static_cast<int>(runA.endState)) + ")");
    ck.check(runB.playedThrough, "run B stays in Playing for the whole soak (ends in state " +
                                     std::to_string(static_cast<int>(runB.endState)) + ")");

    // --- determinism: identical per-day traces and final hashes ---------------
    const bool sameLength = runA.days.size() == runB.days.size();
    int firstDiffDay = -1;
    const char* firstDiffField = nullptr;
    for (size_t i = 0; i < std::min(runA.days.size(), runB.days.size()); ++i) {
        const char* field = soakDayMismatch(runA.days[i], runB.days[i]);
        if (field != nullptr) {
            firstDiffDay = runA.days[i].day;
            firstDiffField = field;
            break;
        }
    }
    const bool tracesMatch = sameLength && firstDiffField == nullptr;
    ck.check(tracesMatch, "run A and run B replay identical per-day hashes and metrics" +
                              std::string(tracesMatch ? "" : " (first difference: day " +
                                                              std::to_string(firstDiffDay) + ", field " +
                                                              (firstDiffField ? firstDiffField : "trace length") +
                                                              ")"));
    ck.check(runA.finalHash == runB.finalHash, "run A and run B end on the same state hash (0x" +
                                                   [](uint64_t v) {
                                                       char buf[24];
                                                       std::snprintf(buf, sizeof(buf), "%016llx",
                                                                     static_cast<unsigned long long>(v));
                                                       return std::string(buf);
                                                   }(runA.finalHash) +
                                                   ")");

    // --- per-day invariants ----------------------------------------------------
    int invariantDays = 0;
    std::string invariantBreach;
    if (sameLength && !runA.days.empty()) {
        const SoakDay& base = runA.days.front();
        for (const SoakDay& d : runA.days) {
            const std::string why = soakDayViolation(d, base);
            if (why.empty()) {
                ++invariantDays;
            } else {
                invariantBreach = "day " + std::to_string(d.day) + ": " + why;
                break;
            }
        }
    }
    ck.check(sameLength && !runA.days.empty() && invariantBreach.empty(),
             "every sampled day satisfies the resource, population and finiteness invariants (" +
                 std::to_string(invariantDays) + "/" + std::to_string(runA.days.size()) + " days clean)" +
                 std::string(invariantBreach.empty() ? "" : " (first breach " + invariantBreach + ")"));

    // --- emergent-event coverage ----------------------------------------------
    if (days >= 3) {
        ck.check(runA.marketStarts >= 1, "at least one market day begins (" + std::to_string(runA.marketStarts) + ")");
        ck.check(runA.tideStarts >= 1, "at least one wolf tide begins (" + std::to_string(runA.tideStarts) + ")");
        ck.check(runA.tideEnds >= 1, "at least one wolf tide ends (" + std::to_string(runA.tideEnds) + ")");
    }

    // --- concise summary -------------------------------------------------------
    if (!runA.days.empty()) {
        std::printf("\n[soak] run A per-day trace (hash | hp | well/treasury/granary | guards/unpaid | tide market gates | enemies)\n");
        for (const SoakDay& d : runA.days) {
            std::printf("  day %2d  %016llx  hp %5.1f/%3.0f  %d/%2d/%2d  %d/%d  %d %d %d  enemies %3d\n",
                        d.day, static_cast<unsigned long long>(d.hash), d.hp, d.maxHp, d.well, d.treasury,
                        d.granary, d.guards, d.unpaid, d.tide, d.market, d.gates, d.enemies);
        }
    }
    if (!runA.days.empty()) {
        const auto maxOf = [&](int SoakDay::*field) {
            int m = 0;
            for (const SoakDay& d : runA.days) m = std::max(m, d.*field);
            return m;
        };
        const SoakDay& lastA = runA.days.back();
        std::printf("[soak] run A final: hash %016llx, pos (%.2f, %.2f), hp %.1f, stamina %.1f, essence %.1f\n",
                    static_cast<unsigned long long>(runA.finalHash), lastA.px, lastA.pz, lastA.hp, lastA.stamina,
                    lastA.essence);
        std::printf("[soak] resources: well %d/%d, treasury %d/%d, granary %d/%d, merchant earned %d stones\n",
                    lastA.well, kSoakWellCap, lastA.treasury, re::TREASURY_STONE_CAP, lastA.granary, kSoakGranaryCap,
                    lastA.earnings);
        std::printf("[soak] village: %d villagers, %d buildings, loyalty %.3f, max bond %.3f, merchant opinion %.3f\n",
                    lastA.villagers, lastA.buildings, lastA.loyalty, lastA.bond, lastA.opinion);
        std::printf("[soak] coverage: market %d starts / %d ends, wolf tides %d starts / %d ends\n",
                    runA.marketStarts, runA.marketEnds, runA.tideStarts, runA.tideEnds);
        std::printf("[soak] maxima: enemies %d, pickups %d, projectiles %d, tide wolves %d, wounded %d, hungry %d\n",
                    maxOf(&SoakDay::enemies), maxOf(&SoakDay::pickups), maxOf(&SoakDay::projectiles),
                    maxOf(&SoakDay::tideWolves), maxOf(&SoakDay::wounded), maxOf(&SoakDay::hungry));
        std::printf("[soak] world: chunks %d, props %d, elapsed %.1f s\n", lastA.chunks, lastA.props,
                    GetTime() - t0);
    }
    std::fflush(stdout);

    std::printf("\nSOAK RESULT: %d passed, %d failed\n", ck.pass, ck.fail);
    std::fflush(stdout);
    return ck.fail == 0 ? 0 : 1;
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
    std::printf("  reverend_engine                    play\n");
    std::printf("  reverend_engine --smoke            headless deterministic verification\n");
    std::printf("  reverend_engine --capture <dir>    render verification screenshots\n");
    std::printf("  reverend_engine --soak [days]      headless multi-day soak, 1-60 (default 15)\n");
}

}  // namespace

int main(int argc, char** argv) {
    bool smoke = false;
    bool capture = false;
    bool soak = false;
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
    unsigned int flags =
        FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT | FLAG_WINDOW_HIGHDPI;
    if (smoke || soak) flags |= FLAG_WINDOW_HIDDEN;
    SetConfigFlags(flags);
    InitWindow(1280, 720, "Reverend Engine");
    if (!IsWindowReady()) {
        std::printf("error: could not create a window / OpenGL context\n");
        return 1;
    }
    SetWindowMinSize(960, 540);
    SetExitKey(KEY_NULL);
    if (!smoke && !capture && !soak) SetTargetFPS(60);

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

    {
        re::Game game;
        exitCode = runInteractive(game);
    }
    CloseWindow();
    return exitCode;
}
