#include "world.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <string>

namespace ins {
namespace {

// ---- Balance constants (Phase 1). Changing these changes every simulation
// ---- result and invalidates the golden hash (see HANDOVER.md).

struct JobYield { int wood; int food; int stone; };

constexpr JobYield kJobYield[JobCount] = {
    /* None       */ {0, 0, 0},
    /* Woodcutter */ {4, 0, 0},
    /* Farmer     */ {0, 3, 0},
    /* Quarryman  */ {0, 0, 3},
    /* Carpenter  */ {0, 0, 0}, // no raw yield: converts labor into building progress
    /* Merchant   */ {0, 0, 0},
    /* Guard      */ {0, 0, 0},
    /* Elder      */ {0, 0, 0},
    /* Villager   */ {0, 0, 0},
};

constexpr int kFoodPerNpcPerDay = 1;
constexpr int kCarpenterBuildingBonus = 100; // progress per-mille/day

constexpr int kWitnessKnowledge = 800; // per-mille granted to witnesses
constexpr int kWitnessRadius = 8;      // Chebyshev radius around the kill site
constexpr int kKillRange = 3;          // Chebyshev range the player may strike at

constexpr int kGossipTransferPermille = 950; // fraction of knowledge transferred
constexpr int kGossipFloor = 100;            // min knowledge to attempt spreading
constexpr int kGossipChancePermille = 500;   // max daily spread chance at 1000 knowledge

// Memory curves (Phase 2, T12): direct witnesses remember longer than
// rumor-hearers. This keeps notoriety persistent over long campaigns.
// Tuned so a witnessed murder keeps a village VILLAIN (>=600) past day 100
// and keeps at least one guard "knowing" (>=600) that long — verified by the
// 100-day check (see CHANGELOG v0.3.0).
constexpr int kWitnessDecayPermille = 997;   // direct witnesses retain per day
constexpr int kHearsayDecayPermille = 985;   // rumor-hearers retain per day

constexpr int kNotorietyDivisor = 8;   // notoriety = min(1000, sum(knowledge)/8)
constexpr int kBanNotoriety = 600;     // per-mille at which merchants refuse trade

// Inter-region rumors (Phase 2, T13). Distant regions slowly learn of a
// region whose notoriety is high enough to be talked about.
constexpr int kRumorSpreadThreshold = 300;    // min source notoriety to spread
constexpr int kRumorChancePermille = 30;      // chance per 1000 of source notoriety
constexpr int kRumorKnowledgePermille = 250;  // knowledge granted per 1000 of source

// Guard reactions (Phase 2, T14). A guard whose knowledge >= threshold makes
// the player WANTED in that region; wanted players risk daily shakedowns.
constexpr int kGuardKnowledgeThreshold = 600;
constexpr int kShakedownChancePermille = 200; // 20%/day while wanted
constexpr int64_t kShakedownFine = 50;        // gold demanded per shakedown

constexpr int64_t kSellPermille = 600; // sell price = buy price * 60%

constexpr int64_t kSupplyLowThreshold = 20;  // below this: supply factor x2
constexpr int64_t kSupplyMidThreshold = 40;  // below this: supply factor x1.5

int chebyshev(int ax, int ay, int bx, int by) {
    const int dx = ax > bx ? ax - bx : bx - ax;
    const int dy = ay > by ? ay - by : by - ay;
    return dx > dy ? dx : dy;
}

// FNV-1a over simulation state fields.
struct Hasher {
    uint64_t h = 1469598103934665603ULL;
    void bytes(const void* p, size_t n) {
        const auto* b = static_cast<const unsigned char*>(p);
        for (size_t i = 0; i < n; ++i) { h ^= b[i]; h *= 1099511628211ULL; }
    }
    template <typename T> void val(const T& v) { bytes(&v, sizeof(v)); }
    void str(const std::string& s) {
        val(static_cast<uint32_t>(s.size()));
        bytes(s.data(), s.size());
    }
};

Job parseJob(const std::string& s) {
    if (s == "woodcutter") return JobWoodcutter;
    if (s == "farmer") return JobFarmer;
    if (s == "quarryman") return JobQuarryman;
    if (s == "carpenter") return JobCarpenter;
    if (s == "merchant") return JobMerchant;
    if (s == "guard") return JobGuard;
    if (s == "elder") return JobElder;
    if (s == "villager") return JobVillager;
    return JobNone;
}

} // namespace

// ---------------------------------------------------------------------------
// Loading
// ---------------------------------------------------------------------------

bool World::loadFromJsonFile(const std::string& path, std::string* err) {
    std::ifstream f(path);
    if (!f) { if (err) *err = "cannot open " + path; return false; }
    nlohmann::json j;
    try {
        f >> j;
    } catch (const std::exception& e) {
        if (err) *err = std::string("JSON parse error: ") + e.what();
        return false;
    }

    regions.clear();
    npcs.clear();
    buildings.clear();
    routes.clear();
    eventLog.clear();
    day = 0;
    seed = j.value("seed", 20261224ULL);

    const auto& jRegions = j.at("regions");
    std::vector<std::string> names;
    for (const auto& jr : jRegions) {
        Region r;
        r.id = static_cast<RegionId>(regions.size());
        r.name = jr.at("name").get<std::string>();
        names.push_back(r.name);
        const auto& init = jr.at("initial");
        r.res[ResWood] = init.value("wood", 0);
        r.res[ResFood] = init.value("food", 0);
        r.res[ResStone] = init.value("stone", 0);
        r.res[ResGold] = init.value("gold", 0);
        if (jr.contains("prices")) {
            const auto& p = jr.at("prices");
            r.basePrice[ResWood] = p.value("wood", 8);
            r.basePrice[ResFood] = p.value("food", 5);
            r.basePrice[ResStone] = p.value("stone", 6);
            r.basePrice[ResGold] = p.value("gold", 1);
        }
        regions.push_back(r);
    }

    // Adjacency: one-directional in data, made symmetric here.
    for (size_t ri = 0; ri < jRegions.size(); ++ri) {
        if (!jRegions[ri].contains("adjacent")) continue;
        for (const auto& a : jRegions[ri].at("adjacent")) {
            const std::string aname = a.get<std::string>();
            auto it = std::find(names.begin(), names.end(), aname);
            if (it == names.end()) {
                if (err) *err = "unknown region '" + aname + "' in adjacency";
                return false;
            }
            const RegionId aid = static_cast<RegionId>(std::distance(names.begin(), it));
            const RegionId rid = static_cast<RegionId>(ri);
            if (std::find(regions[ri].adjacent.begin(), regions[ri].adjacent.end(), aid)
                == regions[ri].adjacent.end()) {
                regions[ri].adjacent.push_back(aid);
            }
            if (std::find(regions[aid].adjacent.begin(), regions[aid].adjacent.end(), rid)
                == regions[aid].adjacent.end()) {
                regions[aid].adjacent.push_back(rid);
            }
        }
    }

    for (size_t ri = 0; ri < jRegions.size(); ++ri) {
        if (!jRegions[ri].contains("npcs")) continue;
        for (const auto& jn : jRegions[ri].at("npcs")) {
            Npc n;
            n.id = static_cast<NpcId>(npcs.size());
            n.name = jn.at("name").get<std::string>();
            n.region = static_cast<RegionId>(ri);
            n.job = parseJob(jn.value("job", std::string("villager")));
            n.x = jn.value("x", 0);
            n.y = jn.value("y", 0);
            n.gold = jn.value("gold", 0);
            npcs.push_back(n);
        }
    }

    for (size_t ri = 0; ri < jRegions.size(); ++ri) {
        if (!jRegions[ri].contains("buildings")) continue;
        for (const auto& jb : jRegions[ri].at("buildings")) {
            Building b;
            b.id = static_cast<BuildingId>(buildings.size());
            b.name = jb.at("name").get<std::string>();
            b.region = static_cast<RegionId>(ri);
            b.reqWood = jb.value("reqWood", 0);
            b.reqStone = jb.value("reqStone", 0);
            b.baseProgress = jb.value("baseProgress", 200);
            b.progress = jb.value("progress", 0);
            buildings.push_back(b);
        }
    }

    if (j.contains("tradeRoutes")) {
        for (const auto& jr : j.at("tradeRoutes")) {
            TradeRoute t;
            const std::string fn = jr.at("from").get<std::string>();
            const std::string tn = jr.at("to").get<std::string>();
            auto fit = std::find(names.begin(), names.end(), fn);
            auto tit = std::find(names.begin(), names.end(), tn);
            if (fit == names.end() || tit == names.end()) {
                if (err) *err = "trade route references an unknown region";
                return false;
            }
            t.from = static_cast<RegionId>(std::distance(names.begin(), fit));
            t.to = static_cast<RegionId>(std::distance(names.begin(), tit));
            t.res = resourceFromName(jr.at("res").get<std::string>());
            if (t.res < 0 || t.res >= ResGold) {
                if (err) *err = "trade route references an unknown resource";
                return false;
            }
            t.qty = jr.value("qty", 0);
            t.reserve = jr.value("reserve", 0);
            t.price = jr.value("price", 0);
            routes.push_back(t);
        }
    }

    if (j.contains("player")) {
        const auto& jp = j.at("player");
        player.name = jp.value("name", std::string("You"));
        const std::string rn = jp.value("region", std::string());
        if (!rn.empty()) {
            auto it = std::find(names.begin(), names.end(), rn);
            if (it == names.end()) {
                if (err) *err = "player region is unknown";
                return false;
            }
            player.region = static_cast<RegionId>(std::distance(names.begin(), it));
        }
        player.x = jp.value("x", 0);
        player.y = jp.value("y", 0);
        player.gold = jp.value("gold", 500);
        for (int i = 0; i < ResCount; ++i) player.inv[i] = 0;
    }

    log("world loaded: seed " + std::to_string(seed) + ", " +
        std::to_string(regions.size()) + " regions, " +
        std::to_string(npcs.size()) + " NPCs");
    return true;
}

// ---------------------------------------------------------------------------
// Simulation — FIXED system order per tick. Sacred (HANDOVER.md decision 1).
// ---------------------------------------------------------------------------

void World::tick() {
    ++day;
    tickProduction();
    tickTradeRoutes();
    tickConstruction();
    tickConsumption();
    tickReputation();
    tickRumors();
    tickGuards();
}

void World::tickProduction() {
    for (Npc& n : npcs) {
        if (!n.alive) continue;
        const JobYield& y = kJobYield[n.job];
        Region& r = regions[n.region];
        r.res[ResWood] += y.wood;
        r.res[ResFood] += y.food;
        r.res[ResStone] += y.stone;
        if (n.job == JobCarpenter) {
            // Skilled labor: +bonus progress to this region's least-progressed
            // unfinished building (tie -> lowest id, i.e. first found).
            Building* target = nullptr;
            for (Building& b : buildings) {
                if (b.region != n.region || b.progress >= 10000) continue;
                if (!target || b.progress < target->progress) target = &b;
            }
            if (target) {
                target->progress = std::min(10000, target->progress + kCarpenterBuildingBonus);
            }
        }
    }
}

void World::tickTradeRoutes() {
    for (TradeRoute& t : routes) {
        Region& from = regions[t.from];
        Region& to = regions[t.to];
        const int64_t available = from.res[t.res] - t.reserve;
        if (available <= 0) continue;
        const int64_t qty = std::min<int64_t>(t.qty, available);
        from.res[t.res] -= qty;
        to.res[t.res] += qty;
        from.res[ResGold] += t.price * qty;
        to.res[ResGold] -= t.price * qty;
        log("caravan: " + std::to_string(qty) + " " + resourceName(t.res) + " " +
            from.name + " -> " + to.name);
    }
}

void World::tickConstruction() {
    for (Building& b : buildings) {
        b.lastDelta = 0;
        if (b.progress >= 10000) continue;
        Region& r = regions[b.region];
        const int64_t woodAvail = std::min<int64_t>(b.reqWood, r.res[ResWood]);
        const int64_t stoneAvail = std::min<int64_t>(b.reqStone, r.res[ResStone]);
        r.res[ResWood] -= woodAvail;
        r.res[ResStone] -= stoneAvail;
        // Satisfaction = min over required inputs (per-mille of full rate).
        int sat = 1000;
        if (b.reqWood > 0) {
            sat = std::min(sat, static_cast<int>(woodAvail * 1000 / b.reqWood));
        }
        if (b.reqStone > 0) {
            sat = std::min(sat, static_cast<int>(stoneAvail * 1000 / b.reqStone));
        }
        if (sat <= 0) continue;
        const int gain = b.baseProgress * sat / 1000;
        if (gain <= 0) continue;
        const int before = b.progress;
        b.progress = std::min(10000, b.progress + gain);
        b.lastDelta = b.progress - before;
        if (b.progress >= 10000 && before < 10000) {
            log("construction complete: " + b.name + " (" + r.name + ")");
        }
    }
}

void World::tickConsumption() {
    for (Npc& n : npcs) {
        if (!n.alive) continue;
        Region& r = regions[n.region];
        if (r.res[ResFood] > 0) r.res[ResFood] -= kFoodPerNpcPerDay;
        // Phase 1: no starvation consequence (HANDOVER known limitation).
    }
}

void World::tickReputation() {
    // 1) Gossip spread. Each knowing NPC gets one seeded draw per day
    //    (stream id = day<<32 | npcId) — order-independent, PRNG-state-free.
    for (size_t i = 0; i < npcs.size(); ++i) {
        Npc& n = npcs[i];
        if (!n.alive || n.knowledge < kGossipFloor) continue;
        const uint64_t streamTick = (static_cast<uint64_t>(day) << 32) | n.id;
        Xoshiro256pp g = Xoshiro256pp::fromSeed(deriveSeed(seed, SysGossip, streamTick));
        const int chance = n.knowledge * kGossipChancePermille / 1000; // max 40%/day
        if (chance <= 0) continue;
        if (static_cast<int>(g.perMill()) >= chance) continue;
        // Target: living NPC in the same region with the least knowledge
        // (tie -> lowest id). Deterministic target selection.
        size_t ti = static_cast<size_t>(-1);
        for (size_t k = 0; k < npcs.size(); ++k) {
            const Npc& o = npcs[k];
            if (!o.alive || k == i || o.region != n.region) continue;
            if (ti == static_cast<size_t>(-1) || o.knowledge < npcs[ti].knowledge) ti = k;
        }
        if (ti == static_cast<size_t>(-1)) continue;
        const int transferred = n.knowledge * kGossipTransferPermille / 1000;
        if (transferred > npcs[ti].knowledge) {
            npcs[ti].knowledge = transferred;
            log("rumor spreads: " + npcs[ti].name + " hears of the killings");
        }
    }

    // 2) Daily decay of all knowledge. Direct witnesses remember longer
    //    than rumor-hearers (Phase 2 memory curves, T12).
    for (Npc& n : npcs) {
        if (!n.alive || n.knowledge <= 0) continue;
        const int retain = n.directWitness ? kWitnessDecayPermille : kHearsayDecayPermille;
        n.knowledge = n.knowledge * retain / 1000;
    }

    // 3) Region notoriety = min(1000, sum of living knowledge / divisor).
    for (Region& r : regions) {
        int64_t sum = 0;
        for (const Npc& n : npcs) {
            if (n.alive && n.region == r.id) sum += n.knowledge;
        }
        r.notoriety = static_cast<int>(std::min<int64_t>(1000, sum / kNotorietyDivisor));
    }
}

void World::tickRumors() {
    // Distant rumors (Phase 2, T13): adjacent regions slowly learn of a
    // source region whose notoriety is high enough to be talked about.
    // Seeded per (day, A, B, npc) — order-independent, PRNG-state-free.
    for (const Region& a : regions) {
        if (a.notoriety < kRumorSpreadThreshold) continue;
        for (RegionId bid : a.adjacent) {
            const Region& b = regions[bid];
            for (Npc& n : npcs) {
                if (!n.alive || n.region != bid) continue;
                const uint64_t streamTick =
                    (static_cast<uint64_t>(day) << 32) |
                    (static_cast<uint64_t>(a.id) << 24) |
                    (static_cast<uint64_t>(bid) << 16) |
                    n.id;
                Xoshiro256pp g =
                    Xoshiro256pp::fromSeed(deriveSeed(seed, SysRumor, streamTick));
                const int chance = a.notoriety * kRumorChancePermille / 1000; // per-mille
                const int gain = a.notoriety * kRumorKnowledgePermille / 1000;
                if (static_cast<int>(g.perMill()) >= chance) continue;
                if (gain > n.knowledge) {
                    n.knowledge = gain;
                    log("whispers of your deeds reach " + n.name + " (" + b.name + ")");
                }
            }
        }
    }
}

void World::tickGuards() {
    // Guard reactions (Phase 2, T14): while the player is WANTED in their
    // region (a guard knows them), guards may shake them down daily. Pay the
    // fine or be expelled to a seeded adjacent region. Guards do NOT block
    // trade — the merchant ban remains the trade blocker (demo beat intact).
    const RegionId R = player.region;
    if (!isWanted(R)) return;
    Xoshiro256pp g = Xoshiro256pp::fromSeed(
        deriveSeed(seed, SysGuard, (static_cast<uint64_t>(day) << 32) | R));
    if (static_cast<int>(g.perMill()) >= kShakedownChancePermille) return;
    Region& r = regions[R];
    if (player.gold >= kShakedownFine) {
        player.gold -= kShakedownFine;
        r.res[ResGold] += kShakedownFine;
        log("guards shake you down: " + std::to_string(kShakedownFine) +
            "g fine in " + r.name);
    } else if (r.adjacent.empty()) {
        // No detention system in Phase 2; the player is simply held.
        log("guards run you out of " + r.name + " — no road out, you are held");
    } else {
        const RegionId dest = r.adjacent[g.below(static_cast<uint32_t>(r.adjacent.size()))];
        player.region = dest;
        player.x = 50;
        player.y = 50;
        log("guards expel you to " + regions[dest].name +
            " (you could not pay the fine)");
    }
}

// ---------------------------------------------------------------------------
// Player actions
// ---------------------------------------------------------------------------

bool World::movePlayer(int x, int y, std::string* err) {
    if (x < 0 || x > 99 || y < 0 || y > 99) {
        if (err) *err = "coordinates must be within 0..99";
        return false;
    }
    player.x = x;
    player.y = y;
    return true;
}

bool World::killNpc(NpcId id, std::string* err) {
    const Npc* n = findNpc(id);
    if (!n) { if (err) *err = "no such npc"; return false; }
    if (!n->alive) { if (err) *err = "already dead"; return false; }
    if (n->region != player.region) {
        if (err) *err = "target is in another region";
        return false;
    }
    if (chebyshev(player.x, player.y, n->x, n->y) > kKillRange) {
        if (err) *err = "too far away (range " + std::to_string(kKillRange) + ")";
        return false;
    }
    Npc& victim = npcs[id];
    victim.alive = false;
    log("you killed " + victim.name + " (" + jobName(victim.job) + ") in " +
        regions[victim.region].name);
    int witnesses = 0;
    for (Npc& w : npcs) {
        if (!w.alive || w.region != victim.region) continue;
        if (chebyshev(player.x, player.y, w.x, w.y) <= kWitnessRadius) {
            if (w.knowledge < kWitnessKnowledge) w.knowledge = kWitnessKnowledge;
            w.directWitness = true; // saw it personally → slow decay (T12)
            ++witnesses;
            log("witnessed: " + w.name);
        }
    }
    if (witnesses == 0) log("no witnesses");
    return true;
}

bool World::tradeBuy(int res, int64_t qty, std::string* err) {
    if (res < ResWood || res >= ResGold) {
        if (err) *err = "cannot trade that";
        return false;
    }
    Region& r = regions[player.region];
    if (!merchantPresent(player.region)) {
        if (err) *err = "no merchant in " + r.name;
        return false;
    }
    if (r.notoriety >= kBanNotoriety) {
        if (err) *err = "merchants of " + r.name + " refuse to trade with you (notoriety " +
                        std::to_string(r.notoriety) + "/1000)";
        return false;
    }
    if (qty <= 0) { if (err) *err = "qty must be positive"; return false; }
    const int64_t unit = price(res, player.region);
    const int64_t total = unit * qty;
    if (r.res[res] < qty) {
        if (err) *err = "not enough " + std::string(resourceName(res)) + " in " + r.name;
        return false;
    }
    if (player.gold < total) {
        if (err) *err = "not enough gold (need " + std::to_string(total) + ")";
        return false;
    }
    r.res[res] -= qty;
    player.inv[res] += qty;
    player.gold -= total;
    log("bought " + std::to_string(qty) + " " + resourceName(res) + " for " +
        std::to_string(total) + "g (" + std::to_string(unit) + "g/unit)");
    return true;
}

bool World::tradeSell(int res, int64_t qty, std::string* err) {
    if (res < ResWood || res >= ResGold) {
        if (err) *err = "cannot trade that";
        return false;
    }
    Region& r = regions[player.region];
    if (!merchantPresent(player.region)) {
        if (err) *err = "no merchant in " + r.name;
        return false;
    }
    if (r.notoriety >= kBanNotoriety) {
        if (err) *err = "merchants of " + r.name + " refuse to trade with you";
        return false;
    }
    if (qty <= 0) { if (err) *err = "qty must be positive"; return false; }
    if (player.inv[res] < qty) {
        if (err) *err = "you do not have that much " + std::string(resourceName(res));
        return false;
    }
    const int64_t unit = sellPrice(res, player.region);
    const int64_t total = unit * qty;
    player.inv[res] -= qty;
    r.res[res] += qty;
    player.gold += total;
    log("sold " + std::to_string(qty) + " " + resourceName(res) + " for " +
        std::to_string(total) + "g (" + std::to_string(unit) + "g/unit)");
    return true;
}

bool World::travel(RegionId to, std::string* err) {
    if (to >= regions.size()) { if (err) *err = "no such region"; return false; }
    const Region& cur = regions[player.region];
    if (std::find(cur.adjacent.begin(), cur.adjacent.end(), to) == cur.adjacent.end()) {
        if (err) *err = regions[to].name + " is not adjacent to " + cur.name;
        return false;
    }
    player.region = to;
    player.x = 50;
    player.y = 50;
    log("you traveled to " + regions[to].name);
    return true;
}

// ---------------------------------------------------------------------------
// Queries
// ---------------------------------------------------------------------------

const Npc* World::findNpc(NpcId id) const {
    if (id >= npcs.size()) return nullptr;
    return &npcs[id];
}

const Region* World::findRegion(const std::string& name) const {
    for (const Region& r : regions) {
        if (r.name == name) return &r;
    }
    return nullptr;
}

bool World::merchantPresent(RegionId r) const {
    for (const Npc& n : npcs) {
        if (n.alive && n.region == r && n.job == JobMerchant) return true;
    }
    return false;
}

bool World::isWanted(RegionId r) const {
    for (const Npc& n : npcs) {
        if (n.alive && n.region == r && n.job == JobGuard &&
            n.knowledge >= kGuardKnowledgeThreshold) {
            return true;
        }
    }
    return false;
}

int64_t World::price(int res, RegionId r) const {
    const Region& reg = regions[r];
    const int64_t supply = reg.res[res];
    const int64_t supplyFactor =
        supply < kSupplyLowThreshold ? 2000 : (supply < kSupplyMidThreshold ? 1500 : 1000);
    const int64_t repFactor = 1000 + reg.notoriety * 2; // max 3000 (3x)
    return reg.basePrice[res] * supplyFactor * repFactor / (1000 * 1000);
}

int64_t World::sellPrice(int res, RegionId r) const {
    return std::max<int64_t>(1, price(res, r) * kSellPermille / 1000);
}

const char* World::notorietyTier(int perMille) const {
    if (perMille >= 600) return "VILLAIN";
    if (perMille >= 300) return "Outlaw";
    if (perMille >= 100) return "Suspected";
    return "Innocent";
}

int World::livingNpcCount(RegionId r) const {
    int c = 0;
    for (const Npc& n : npcs) {
        if (n.alive && n.region == r) ++c;
    }
    return c;
}

// ---------------------------------------------------------------------------
// Determinism
// ---------------------------------------------------------------------------

uint64_t World::stateHash() const {
    Hasher h;
    h.val(seed);
    h.val(day);
    h.val(static_cast<uint32_t>(regions.size()));
    for (const Region& r : regions) {
        h.val(r.id);
        h.str(r.name);
        h.val(static_cast<uint32_t>(r.adjacent.size()));
        for (RegionId a : r.adjacent) h.val(a);
        for (int i = 0; i < ResCount; ++i) {
            h.val(r.res[i]);
            h.val(r.basePrice[i]);
        }
        h.val(r.notoriety);
    }
    h.val(static_cast<uint32_t>(npcs.size()));
    for (const Npc& n : npcs) {
        h.val(n.id);
        h.str(n.name);
        h.val(n.region);
        h.val(static_cast<int>(n.job));
        h.val(n.x);
        h.val(n.y);
        h.val(n.alive ? 1 : 0);
        h.val(n.knowledge);
        h.val(n.directWitness ? 1 : 0);
        h.val(n.gold);
    }
    h.val(static_cast<uint32_t>(buildings.size()));
    for (const Building& b : buildings) {
        h.val(b.id);
        h.str(b.name);
        h.val(b.region);
        h.val(b.reqWood);
        h.val(b.reqStone);
        h.val(b.baseProgress);
        h.val(b.progress);
        h.val(b.lastDelta);
    }
    h.val(static_cast<uint32_t>(routes.size()));
    for (const TradeRoute& t : routes) {
        h.val(t.from);
        h.val(t.to);
        h.val(t.res);
        h.val(t.qty);
        h.val(t.reserve);
        h.val(t.price);
    }
    h.str(player.name);
    h.val(player.region);
    h.val(player.x);
    h.val(player.y);
    h.val(player.gold);
    h.val(player.alive ? 1 : 0);
    for (int i = 0; i < ResCount; ++i) h.val(player.inv[i]);
    return h.h;
}

void World::log(const std::string& line) {
    eventLog.push_back("day " + std::to_string(day) + ": " + line);
}

} // namespace ins
