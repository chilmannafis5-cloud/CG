#pragma once
// Deterministic world simulation core. No graphics, no I/O.
// See GrandPlan.md pillar 1: the sim is the product; shells observe it.

#include <cstdint>
#include <string>
#include <vector>

#include "types.hpp"
#include "fixed.hpp"
#include "rng.hpp"

namespace ins {

struct Npc {
    NpcId id = kInvalidId;
    std::string name;
    RegionId region = 0;
    Job job = JobNone;
    int x = 0;
    int y = 0;
    bool alive = true;
    int knowledge = 0;   // knowledge of the player's crimes, per-mille 0..1000
    bool directWitness = false; // saw the crime personally → slower memory decay
    int64_t gold = 0;
};

struct Building {
    BuildingId id = kInvalidId;
    std::string name;
    RegionId region = 0;
    int reqWood = 0;        // units per day
    int reqStone = 0;       // units per day
    int baseProgress = 200; // per-mille of completion per day at full supply
    int progress = 0;       // 0..10000 per-mille
    int lastDelta = 0;      // progress gained on last tick (reporting)
};

struct Region {
    RegionId id = 0;
    std::string name;
    std::vector<RegionId> adjacent;
    int64_t res[ResCount] = {0, 0, 0, 0};      // wood, food, stone, gold
    int64_t basePrice[ResCount] = {8, 5, 6, 1};
    int notoriety = 0;                          // per-mille 0..1000
};

struct TradeRoute {
    RegionId from = 0;
    RegionId to = 0;
    int res = ResWood;
    int qty = 0;          // max units per day
    int reserve = 0;      // from-region keeps at least this much
    int64_t price = 0;    // gold per unit
};

struct Player {
    std::string name = "You";
    RegionId region = 0;
    int x = 0;
    int y = 0;
    int64_t gold = 500;
    int64_t inv[ResCount] = {0, 0, 0, 0};
    bool alive = true;
};

struct World {
    // --- identity & clock ---
    uint64_t seed = 0;
    int64_t day = 0;

    // --- state (stable ID order; never reordered) ---
    std::vector<Region> regions;
    std::vector<Npc> npcs;            // id == index; dead NPCs stay
    std::vector<Building> buildings;  // id == index
    std::vector<TradeRoute> routes;
    Player player;

    // --- presentation (never hashed) ---
    std::vector<std::string> eventLog;

    // --- loading ---
    bool loadFromJsonFile(const std::string& path, std::string* err);

    // --- simulation ---
    void tick();  // advances exactly one day; fixed system order (see .cpp)

    // --- player actions (between ticks) ---
    bool movePlayer(int x, int y, std::string* err);
    bool killNpc(NpcId id, std::string* err);
    bool tradeBuy(int res, int64_t qty, std::string* err);
    bool tradeSell(int res, int64_t qty, std::string* err);
    bool travel(RegionId to, std::string* err);

    // --- queries ---
    const Npc* findNpc(NpcId id) const;
    const Region* findRegion(const std::string& name) const;
    bool merchantPresent(RegionId r) const;
    bool isWanted(RegionId r) const;  // a guard of r knows the player (knowledge >= 600)
    int64_t price(int res, RegionId r) const;       // buy price per unit
    int64_t sellPrice(int res, RegionId r) const;   // 60% of buy price
    const char* notorietyTier(int perMille) const;
    int livingNpcCount(RegionId r) const;

    // --- determinism ---
    uint64_t stateHash() const;  // FNV-1a over simulation state only

private:
    void tickProduction();
    void tickTradeRoutes();
    void tickConstruction();
    void tickConsumption();
    void tickReputation();
    void tickRumors();   // Phase 2: inter-region rumor spread
    void tickGuards();   // Phase 2: wanted shakedowns / expulsions
    void log(const std::string& line);
};

} // namespace ins
