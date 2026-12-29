#include "verify/harness.hpp"
#include "verify/verify.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "raylib.h"

using re::D2;
using re::InputFrame;
using re::ScreenState;
using re::V2;
using re::ddist;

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
