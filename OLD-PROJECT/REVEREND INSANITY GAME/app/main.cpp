// Console shell: REPL (the playable demo), scripted cascade demo, and
// determinism tests. The simulation core (sim/) has no I/O — everything
// printable lives here.

#include "world.hpp"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using namespace ins;

namespace {

const char* kDefaultData = "data/world.json";

std::vector<std::string> tokenize(const std::string& line) {
    std::vector<std::string> out;
    std::istringstream iss(line);
    std::string t;
    while (iss >> t) out.push_back(t);
    return out;
}

// ---------------------------------------------------------------------------
// Print helpers (presentation only)
// ---------------------------------------------------------------------------

void printStatus(const World& w) {
    const Region& r = w.regions[w.player.region];
    std::printf("day %lld | %s | (%d,%d) | gold %lld\n",
        (long long)w.day, r.name.c_str(), w.player.x, w.player.y, (long long)w.player.gold);
    std::printf("notoriety here: %d/1000 (%s)\n", r.notoriety, w.notorietyTier(r.notoriety));
    if (w.isWanted(w.player.region)) {
        std::printf("*** WANTED in this region — guards may shake you down ***\n");
    }
    std::printf("inventory: wood %lld  food %lld  stone %lld\n",
        (long long)w.player.inv[ResWood], (long long)w.player.inv[ResFood],
        (long long)w.player.inv[ResStone]);
}

void printRegions(const World& w) {
    std::printf("%-16s %-16s %6s %6s %6s %6s  notoriety\n",
        "region", "adjacent", "wood", "food", "stone", "gold");
    for (const Region& r : w.regions) {
        std::string adj;
        for (size_t i = 0; i < r.adjacent.size(); ++i) {
            if (i) adj += ",";
            adj += w.regions[r.adjacent[i]].name;
        }
        std::printf("%-16s %-16s %6lld %6lld %6lld %6lld  %d (%s)\n",
            r.name.c_str(), adj.c_str(),
            (long long)r.res[ResWood], (long long)r.res[ResFood],
            (long long)r.res[ResStone], (long long)r.res[ResGold],
            r.notoriety, w.notorietyTier(r.notoriety));
    }
}

void printNpcs(const World& w, RegionId region) {
    std::printf("%4s %-16s %-12s %5s %5s %6s %10s\n",
        "id", "name", "job", "x", "y", "gold", "knowledge");
    for (const Npc& n : w.npcs) {
        if (n.region != region) continue;
        std::string marks;
        if (!n.alive) marks += "dead";
        if (n.knowledge > 0) {
            if (!marks.empty()) marks += " ";
            marks += n.directWitness ? "witness" : "hearsay";
        }
        std::printf("%4u %-16s %-12s %5d %5d %6lld %10d %s\n",
            n.id, n.name.c_str(), jobName(n.job), n.x, n.y,
            (long long)n.gold, n.knowledge, marks.c_str());
    }
}

void printResources(const World& w, RegionId region) {
    const Region& r = w.regions[region];
    std::printf("%s ledger:\n", r.name.c_str());
    for (int i = 0; i < ResCount; ++i) {
        std::printf("  %-6s %8lld   buy %3lld  sell %3lld\n", resourceName(i),
            (long long)r.res[i], (long long)w.price(i, region),
            (long long)w.sellPrice(i, region));
    }
}

void printBuildings(const World& w, RegionId region) {
    for (const Building& b : w.buildings) {
        if (b.region != region) continue;
        std::printf("  %-20s progress %d.%01d%% (last tick +%d) needs wood %d/day stone %d/day\n",
            b.name.c_str(), b.progress / 1000, (b.progress / 100) % 10,
            b.lastDelta, b.reqWood, b.reqStone);
    }
}

void printReputation(const World& w, RegionId region) {
    const Region& r = w.regions[region];
    std::printf("%s notoriety: %d/1000 — %s\n", r.name.c_str(), r.notoriety,
        w.notorietyTier(r.notoriety));
    std::printf("tiers: Innocent <100, Suspected <300, Outlaw <600, VILLAIN >=600 (trade ban)\n");
    std::printf("wanted: %s\n", w.isWanted(region)
        ? "YES — a guard knows you; shakedowns likely" : "no");
    std::printf("who knows (knowledge per-mille):\n");
    bool any = false;
    for (const Npc& n : w.npcs) {
        if (n.region != region || !n.alive || n.knowledge <= 0) continue;
        std::printf("  %-16s %4d\n", n.name.c_str(), n.knowledge);
        any = true;
    }
    if (!any) std::printf("  (nobody)\n");
}

RegionId resolveRegion(const World& w, const std::string& s, bool* ok) {
    *ok = true;
    if (s.empty()) return w.player.region;
    bool allDigits = true;
    for (char c : s) {
        if (!std::isdigit(static_cast<unsigned char>(c))) { allDigits = false; break; }
    }
    if (allDigits) {
        const RegionId id = static_cast<RegionId>(std::atoi(s.c_str()));
        if (id < w.regions.size()) return id;
        *ok = false;
        return 0;
    }
    const Region* r = w.findRegion(s);
    if (r) return r->id;
    *ok = false;
    return 0;
}

// ---------------------------------------------------------------------------
// REPL — the playable demo
// ---------------------------------------------------------------------------

void repl(World& w) {
    std::printf("=== INSANITY console ===\nType 'help' for commands.\n");
    size_t logMark = 0;
    auto drain = [&]() {
        for (; logMark < w.eventLog.size(); ++logMark) {
            std::printf("  %s\n", w.eventLog[logMark].c_str());
        }
    };
    std::string line;
    while (true) {
        std::printf("\ninsanity> ");
        std::fflush(stdout);
        if (!std::getline(std::cin, line)) break;
        const std::vector<std::string> t = tokenize(line);
        if (t.empty()) continue;
        const std::string cmd = t[0];
        std::string err;
        bool ok = true;

        if (cmd == "quit" || cmd == "exit" || cmd == "q") break;
        else if (cmd == "help") {
            std::printf(
                "commands:\n"
                "  tick [n]            advance n days (default 1)\n"
                "  status              day, location, gold, inventory\n"
                "  regions             all regions: ledgers + notoriety\n"
                "  npcs [region]       list NPCs (default: current region)\n"
                "  npc <id>            one NPC's details\n"
                "  resources [region]  ledger + prices\n"
                "  buildings [region]  construction progress\n"
                "  reputation [region] notoriety, tier, who knows\n"
                "  price <res> [region]\n"
                "  move <x> <y>        move (0..99)\n"
                "  kill <npcId>        strike (same region, range 3)\n"
                "  buy <res> <qty>     buy from local merchant\n"
                "  sell <res> <qty>    sell to local merchant\n"
                "  travel <region>     move to adjacent region (name or id)\n"
                "  log [n]             show last n event lines\n"
                "  hash                state hash (determinism check)\n"
                "  quit\n");
        }
        else if (cmd == "tick") {
            int64_t n = t.size() > 1 ? std::atoll(t[1].c_str()) : 1;
            if (n < 1) n = 1;
            if (n > 10000) n = 10000;
            for (int64_t i = 0; i < n; ++i) w.tick();
            std::printf("day %lld\n", (long long)w.day);
            drain();
        }
        else if (cmd == "status") printStatus(w);
        else if (cmd == "regions") printRegions(w);
        else if (cmd == "npcs") {
            bool rok = true;
            const RegionId r = resolveRegion(w, t.size() > 1 ? t[1] : "", &rok);
            if (!rok) std::printf("unknown region\n");
            else printNpcs(w, r);
        }
        else if (cmd == "npc") {
            if (t.size() < 2) { std::printf("usage: npc <id>\n"); continue; }
            const Npc* n = w.findNpc(static_cast<NpcId>(std::atoi(t[1].c_str())));
            if (!n) { std::printf("no such npc\n"); continue; }
            std::string marks = n->alive ? "" : "[DEAD] ";
            if (n->knowledge > 0) {
                marks += n->directWitness ? "[DIRECT WITNESS]" : "[hearsay]";
            }
            std::printf("%u %s — %s of %s (%d,%d) gold %lld knowledge %d/1000 %s\n",
                n->id, n->name.c_str(), jobName(n->job),
                w.regions[n->region].name.c_str(), n->x, n->y,
                (long long)n->gold, n->knowledge, marks.c_str());
        }
        else if (cmd == "resources") {
            bool rok = true;
            const RegionId r = resolveRegion(w, t.size() > 1 ? t[1] : "", &rok);
            if (!rok) std::printf("unknown region\n");
            else printResources(w, r);
        }
        else if (cmd == "buildings") {
            bool rok = true;
            const RegionId r = resolveRegion(w, t.size() > 1 ? t[1] : "", &rok);
            if (!rok) std::printf("unknown region\n");
            else printBuildings(w, r);
        }
        else if (cmd == "reputation") {
            bool rok = true;
            const RegionId r = resolveRegion(w, t.size() > 1 ? t[1] : "", &rok);
            if (!rok) std::printf("unknown region\n");
            else printReputation(w, r);
        }
        else if (cmd == "price") {
            if (t.size() < 2) { std::printf("usage: price <res> [region]\n"); continue; }
            const int res = resourceFromName(t[1]);
            if (res < 0) { std::printf("unknown resource\n"); continue; }
            bool rok = true;
            const RegionId r = resolveRegion(w, t.size() > 2 ? t[2] : "", &rok);
            if (!rok) { std::printf("unknown region\n"); continue; }
            std::printf("%s in %s: buy %lld  sell %lld\n", t[1].c_str(),
                w.regions[r].name.c_str(), (long long)w.price(res, r),
                (long long)w.sellPrice(res, r));
        }
        else if (cmd == "move") {
            if (t.size() < 3) { std::printf("usage: move <x> <y>\n"); continue; }
            ok = w.movePlayer(std::atoi(t[1].c_str()), std::atoi(t[2].c_str()), &err);
            std::printf("%s\n", ok ? "moved" : err.c_str());
        }
        else if (cmd == "kill") {
            if (t.size() < 2) { std::printf("usage: kill <npcId>\n"); continue; }
            ok = w.killNpc(static_cast<NpcId>(std::atoi(t[1].c_str())), &err);
            std::printf("%s\n", ok ? "done" : err.c_str());
            drain();
        }
        else if (cmd == "buy") {
            if (t.size() < 3) { std::printf("usage: buy <res> <qty>\n"); continue; }
            const int res = resourceFromName(t[1]);
            if (res < 0) { std::printf("unknown resource\n"); continue; }
            ok = w.tradeBuy(res, std::atoll(t[2].c_str()), &err);
            std::printf("%s\n", ok ? "done" : err.c_str());
            drain();
        }
        else if (cmd == "sell") {
            if (t.size() < 3) { std::printf("usage: sell <res> <qty>\n"); continue; }
            const int res = resourceFromName(t[1]);
            if (res < 0) { std::printf("unknown resource\n"); continue; }
            ok = w.tradeSell(res, std::atoll(t[2].c_str()), &err);
            std::printf("%s\n", ok ? "done" : err.c_str());
            drain();
        }
        else if (cmd == "travel") {
            if (t.size() < 2) { std::printf("usage: travel <region>\n"); continue; }
            bool rok = true;
            const RegionId r = resolveRegion(w, t[1], &rok);
            if (!rok) { std::printf("unknown region\n"); continue; }
            ok = w.travel(r, &err);
            std::printf("%s\n", ok ? "done" : err.c_str());
            drain();
        }
        else if (cmd == "log") {
            size_t n = t.size() > 1 ? static_cast<size_t>(std::atoll(t[1].c_str())) : 20;
            const size_t start = w.eventLog.size() >= n ? w.eventLog.size() - n : 0;
            for (size_t i = start; i < w.eventLog.size(); ++i) {
                std::printf("  %s\n", w.eventLog[i].c_str());
            }
            logMark = w.eventLog.size();
        }
        else if (cmd == "hash") {
            std::printf("%016llx\n", (unsigned long long)w.stateHash());
        }
        else {
            std::printf("unknown command — try 'help'\n");
        }
        // Note: every action branch prints its own error; no trailing print
        // here (it used to double-print refusals).
        (void)ok;
    }
    std::printf("farewell\n");
}

// ---------------------------------------------------------------------------
// Scripted cascade demo
// ---------------------------------------------------------------------------

void demo(const std::string& dataPath) {
    World w;
    std::string err;
    if (!w.loadFromJsonFile(dataPath, &err)) {
        std::printf("load failed: %s\n", err.c_str());
        std::exit(1);
    }

    std::printf("=====================================================\n");
    std::printf("  INSANITY — the woodcutter cascade (scripted demo)\n");
    std::printf("  seed %llu — fully deterministic\n", (unsigned long long)w.seed);
    std::printf("=====================================================\n\n");
    printRegions(w);
    std::printf("\n--- day 0: baseline ---\n");
    printBuildings(w, 0);
    printBuildings(w, 1);

    NpcId woodcutter = kInvalidId;
    for (const Npc& n : w.npcs) {
        if (n.region == 0 && n.job == JobWoodcutter && n.alive) { woodcutter = n.id; break; }
    }
    if (woodcutter == kInvalidId) {
        std::printf("data error: no woodcutter found\n");
        std::exit(1);
    }
    const Npc& wc0 = *w.findNpc(woodcutter);
    std::printf("\nwoodcutter: %s (npc %u) at (%d,%d) in %s\n",
        wc0.name.c_str(), woodcutter, wc0.x, wc0.y, w.regions[0].name.c_str());

    size_t logMark = 0;
    auto drain = [&]() {
        for (; logMark < w.eventLog.size(); ++logMark) {
            std::printf("  %s\n", w.eventLog[logMark].c_str());
        }
    };

    // Steady state: days 1..9
    for (int64_t d = 0; d < 9; ++d) { w.tick(); drain(); }

    std::printf("\n--- day %lld: you approach the woodcutter ---\n", (long long)w.day);
    w.movePlayer(wc0.x, wc0.y, &err);

    w.tick(); // day 10
    std::printf("\n--- day %lld: THE KILL ---\n", (long long)w.day);
    if (!w.killNpc(woodcutter, &err)) std::printf("kill failed: %s\n", err.c_str());
    drain();

    // Observe: days 11..45
    const Building* wall = nullptr;
    for (const Building& b : w.buildings) {
        if (b.name == "South Wall Repair") { wall = &b; break; }
    }
    if (!wall) {
        std::printf("data error: no South Wall Repair building\n");
        std::exit(1);
    }

    std::string prevTier = w.notorietyTier(w.regions[0].notoriety);
    std::string prevCityTier = w.notorietyTier(w.regions[1].notoriety);
    bool depleted = false, halted = false;
    const int64_t reserve = w.routes.empty() ? 0 : w.routes[0].reserve;

    for (int64_t d = 0; d < 35; ++d) { // days 11..45
        w.tick();
        drain();

        const std::string tier = w.notorietyTier(w.regions[0].notoriety);
        if (tier != prevTier) {
            std::printf("  ** reputation shift: village is now %s (%d/1000)\n",
                tier.c_str(), w.regions[0].notoriety);
            prevTier = tier;
        }
        const std::string cityTier = w.notorietyTier(w.regions[1].notoriety);
        if (cityTier != prevCityTier) {
            std::printf("  ** rumors reach the city: %s is now %s (%d/1000)\n",
                w.regions[1].name.c_str(), cityTier.c_str(), w.regions[1].notoriety);
            prevCityTier = cityTier;
        }
        if (!depleted && w.regions[0].res[ResWood] <= reserve) {
            std::printf("  ** village wood reserve reached (%lld <= %lld) — caravans stop exporting\n",
                (long long)w.regions[0].res[ResWood], (long long)reserve);
            depleted = true;
        }
        if (!halted && wall->lastDelta == 0 && wall->progress > 0 && wall->progress < 10000) {
            std::printf("  ** SOUTH WALL REPAIR HALTED — last tick progress +0 (no wood)\n");
            halted = true;
        }
        if (w.day % 5 == 0 && w.day >= 15) {
            std::printf("  [day %lld] village wood %lld | city wood %lld | wall %d/10000 | "
                        "village not %d (%s) | wood price v/c %lld/%lld\n",
                (long long)w.day,
                (long long)w.regions[0].res[ResWood], (long long)w.regions[1].res[ResWood],
                wall->progress, w.regions[0].notoriety, tier.c_str(),
                (long long)w.price(ResWood, 0), (long long)w.price(ResWood, 1));
        }
        if (w.day == 30) {
            std::printf("\n--- day 30: try to buy wood in the village ---\n");
            std::string e;
            const bool bought = w.tradeBuy(ResWood, 5, &e);
            std::printf("  buy 5 wood: %s\n", bought ? "success" : ("REFUSED — " + e).c_str());
        }
        if (w.day == 35) {
            std::printf("\n--- day 35: flee to %s ---\n", w.regions[1].name.c_str());
            std::string e;
            const bool went = w.travel(1, &e);
            std::printf("  travel: %s\n", went ? "arrived" : e.c_str());
            drain();
        }
        if (w.day == 38) {
            std::printf("\n--- day 38: trade in the city (city notoriety %d — %s) ---\n",
                w.regions[1].notoriety, w.notorietyTier(w.regions[1].notoriety));
            std::string e;
            const bool bought = w.tradeBuy(ResFood, 5, &e);
            std::printf("  buy 5 food at %lld g/unit: %s\n",
                (long long)w.price(ResFood, 1), bought ? "success" : ("REFUSED — " + e).c_str());
        }
    }

    std::printf("\n=====================================================\n");
    std::printf("  FINAL REPORT — day %lld\n", (long long)w.day);
    std::printf("=====================================================\n");
    printRegions(w);
    std::printf("\n");
    printBuildings(w, 0);
    printBuildings(w, 1);
    std::printf("\nwho knows in the village:\n");
    for (const Npc& n : w.npcs) {
        if (n.region == 0 && n.alive && n.knowledge > 0) {
            std::printf("  %-16s %4d/1000 %s\n", n.name.c_str(), n.knowledge,
                n.directWitness ? "(witness)" : "(hearsay)");
        }
    }
    std::printf("\nwanted status: village %s / city %s\n",
        w.isWanted(0) ? "WANTED" : "clear", w.isWanted(1) ? "WANTED" : "clear");
    std::printf("\nstate hash: %016llx\n", (unsigned long long)w.stateHash());
}

// ---------------------------------------------------------------------------
// Determinism test
// ---------------------------------------------------------------------------

uint64_t runScript(World& w) {
    // Deterministic action script — identical for both runs of the test.
    std::string err;
    w.tick(); // day 1
    NpcId wc = kInvalidId;
    for (const Npc& n : w.npcs) {
        if (n.region == 0 && n.job == JobWoodcutter) { wc = n.id; break; }
    }
    const Npc* wcn = w.findNpc(wc);
    w.movePlayer(wcn->x, wcn->y, &err);
    for (int64_t i = 0; i < 9; ++i) w.tick(); // day 10
    w.killNpc(wc, &err);
    for (int64_t i = 0; i < 20; ++i) w.tick(); // day 30
    w.tradeBuy(ResWood, 5, &err);  // likely refused (villain) — either way deterministic
    w.tradeSell(ResWood, 3, &err); // player owns no wood — refused
    w.travel(1, &err);             // to the city
    w.tradeBuy(ResFood, 10, &err);
    for (int64_t i = 0; i < 15; ++i) w.tick(); // day 45
    return w.stateHash();
}

void testCommand(const std::string& dataPath) {
    World a, b;
    std::string err;
    if (!a.loadFromJsonFile(dataPath, &err) || !b.loadFromJsonFile(dataPath, &err)) {
        std::printf("load failed: %s\n", err.c_str());
        std::exit(1);
    }
    const uint64_t ha = runScript(a);
    const uint64_t hb = runScript(b);
    std::printf("run A hash: %016llx\n", (unsigned long long)ha);
    std::printf("run B hash: %016llx\n", (unsigned long long)hb);
    if (ha != hb) {
        std::printf("FAIL — two runs of the same script diverged\n");
        std::exit(1);
    }
    std::printf("PASS — deterministic (same seed + same script = same state)\n");

    // Golden hash: recorded after the first validated run (HANDOVER.md).
    // Validated 2026-12-24 against seed 20261224 + runScript() in this file.
    // Current value covers Phase 2 (memory curves, inter-region rumors,
    // guard shakedowns). If a deliberate balance/data change invalidates it,
    // re-run once, confirm the divergence is intentional, then update this
    // constant AND the changelog.
    const uint64_t kGolden = 0x6325c30ab70202deULL;
    if (kGolden != 0 && ha != kGolden) {
        std::printf("FAIL — golden hash mismatch (expected %016llx, got %016llx)\n",
            (unsigned long long)kGolden, (unsigned long long)ha);
        std::exit(1);
    }
    if (kGolden == 0) {
        std::printf("golden hash: not yet recorded (run once, then embed in app/main.cpp)\n");
    } else {
        std::printf("golden hash: MATCH\n");
    }
}

// ---------------------------------------------------------------------------
// Self-test (fixed-point + RNG primitives)
// ---------------------------------------------------------------------------

void selftest() {
    int fails = 0;
    auto check = [&](bool ok, const char* what) {
        std::printf("[%s] %s\n", ok ? "PASS" : "FAIL", what);
        if (!ok) ++fails;
    };

    // Fixed-point
    check(Fixed::fromInt(4) * Fixed::fromDouble(0.5) == Fixed::fromInt(2),
        "fixed: 4 * 0.5 == 2");
    check(Fixed::fromInt(-7).toInt() == -7, "fixed: negative round-trip");
    check((Fixed::fromInt(1) / Fixed::fromInt(3)).toString() == "0.333333",
        "fixed: 1/3 == 0.333333");
    check(Fixed::clamp(Fixed::fromInt(9), Fixed::fromInt(0), Fixed::fromInt(5)) == Fixed::fromInt(5),
        "fixed: clamp");
    check(Fixed::fromDouble(-1.25).toString() == "-1.250000", "fixed: negative toString");

    // RNG reproducibility
    Xoshiro256pp r1 = Xoshiro256pp::fromSeed(42);
    Xoshiro256pp r2 = Xoshiro256pp::fromSeed(42);
    bool same = true;
    for (int i = 0; i < 1000; ++i) {
        if (r1.next() != r2.next()) { same = false; break; }
    }
    check(same, "rng: same seed -> same 1000-draw sequence");
    Xoshiro256pp r3 = Xoshiro256pp::fromSeed(43);
    r1 = Xoshiro256pp::fromSeed(42);
    bool diff = false;
    for (int i = 0; i < 10; ++i) {
        if (r1.next() != r3.next()) { diff = true; break; }
    }
    check(diff, "rng: different seed -> different sequence");

    // Stream seed derivation
    const uint64_t s1 = deriveSeed(20261224, SysGossip, 1);
    const uint64_t s2 = deriveSeed(20261224, SysGossip, 2);
    const uint64_t s3 = deriveSeed(20261225, SysGossip, 1);
    const uint64_t s4 = deriveSeed(20261224, SysGossip, 1);
    check(s1 != s2 && s1 != s3 && s1 == s4,
        "rng: deriveSeed unique per (world, system, tick)");

    std::printf(fails == 0 ? "selftest: ALL OK\n" : "selftest: %d FAILURES\n", fails);
    if (fails != 0) std::exit(1);
}

} // namespace

int main(int argc, char** argv) {
    std::string dataPath = kDefaultData;
    std::string mode = "repl";
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--data" && i + 1 < argc) {
            dataPath = argv[++i];
        } else if (a == "repl" || a == "demo" || a == "test" || a == "selftest" || a == "hash") {
            mode = a;
        } else {
            std::printf("usage: insanity [repl|demo|test|selftest|hash] [--data path]\n");
            return 1;
        }
    }

    if (mode == "selftest") {
        selftest();
        return 0;
    }

    World w;
    std::string err;
    if (!w.loadFromJsonFile(dataPath, &err)) {
        std::printf("failed to load world: %s\n", err.c_str());
        return 1;
    }

    if (mode == "repl") repl(w);
    else if (mode == "demo") demo(dataPath);
    else if (mode == "test") testCommand(dataPath);
    else if (mode == "hash") std::printf("%016llx\n", (unsigned long long)w.stateHash());
    return 0;
}
