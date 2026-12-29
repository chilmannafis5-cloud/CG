#include "sim/simulation.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>

// The village of Gu Yue: inhabitants, their daily schedules, the grain and
// primeval-stone economies, and the wolf-tide security loop. Split from
// game.cpp so the simulation slice has a home of its own.
namespace re {
namespace {

constexpr D2 kMerchantSpot{-19.2, 11.2};

// --- grain and hunger -------------------------------------------------------
constexpr int GRANARY_CAP = 60;
constexpr int GRANARY_START = 30;
constexpr int HARVEST_PER_FARMER = 5;
constexpr int MEAL_GRAIN = 1;

// --- primeval-stone cycle ---------------------------------------------------
// Origin -> stock -> carrier -> treasury -> consumers -> consequence.
constexpr int WELL_STONE_CAP = 5;        // the spirit-spring outlet fills to this
constexpr float STONE_REGEN_SECONDS = 90.0f;  // one stone per 1.5 in-game hours
constexpr int KEEPER_CARRY = 3;          // stones per well -> pavilion trip
constexpr int ACADEMY_COST = 1;          // per day, to run lessons
constexpr int GUARD_WAGE = 1;            // per guard, per day
constexpr int WELL_START_STONES = 2;
constexpr int TREASURY_START_STONES = 4;

// --- timber and barricade upkeep --------------------------------------------
constexpr int TIMBER_CAP = 40;
constexpr int TIMBER_START = 18;
constexpr int TIMBER_PER_LUMBERJACK = 6;
constexpr int TIMBER_DAILY_UPKEEP = 3;
constexpr int REPAIR_TIMBER_COST = 3;
constexpr int REPAIR_INTEGRITY_PER_TIMBER = 10;
constexpr int TIDE_BARRICADE_DAMAGE = 35;
constexpr int BARRICADE_BREACH_THRESHOLD = 60;

// --- security ---------------------------------------------------------------
constexpr float VILLAGER_MAX_HP = 36.0f;  // a hound mauls in three bites
constexpr float GUARD_DAMAGE = 12.0f;
constexpr float GUARD_COOLDOWN = 1.1f;
constexpr float GUARD_RANGE = 10.0f;  // from the tower door
constexpr float FLEE_RADIUS = 7.0f;   // villagers run home when a beast is this close

}  // namespace

// ============================================================================
// Villagers - the people of Gu Yue Village
// ============================================================================

D2 Simulation::debugMerchantPos() const {
    for (const Villager& v : villagers_) {
        if (v.alive && v.merchant) return v.pos;
    }
    return kMerchantSpot;
}

int Simulation::merchantPrice() const {
    // Stones are the commodity: a full spring makes the draught cheap, a dry
    // one makes it expensive. The peddler's opinion of you is the second lever.
    int price = (wellIdx_ >= 0 && villageBuildings_[static_cast<size_t>(wellIdx_)].stock >= 3) ? 1 : 2;
    if (marketDay_) --price;  // a crowded square is a cheap square
    for (const Villager& v : villagers_) {
        if (!v.alive || !v.merchant) continue;
        if (v.playerOpinion >= 0.30f) --price;
        else if (v.playerOpinion <= -0.30f) ++price;
        break;
    }
    return std::clamp(price, 1, 3);
}

D2 Simulation::debugPavilionDoor() const {
    return treasuryIdx_ >= 0 ? villageBuildings_[static_cast<size_t>(treasuryIdx_)].door
                            : D2{-14.5, -13.5};
}

void Simulation::buildVillageRegistry() {
    villageBuildings_.clear();
    // The settlement layout is authoritative even where chunks are streamed
    // out, so the authored village props are passed in explicitly. Cell 0.75 m
    // with a 0.45 m agent radius can never slip between the 0.55 m-thick walls.
    nav_.build(world_, -166.0, -126.5, 166.0, 126.5, 0.75f, 0.45f, &villageProps());
    nav_.clearDynamicObstacles();

    auto doorRadius = [](const Prop& p) {
        switch (p.kind) {
            case PropKind::Hall:
            case PropKind::House:
            case PropKind::Tower:
            case PropKind::Ruin:
                return std::max(p.w, p.d) * 0.5f + 0.45f;
            case PropKind::Altar: return 2.6f;
            case PropKind::Stall: return 1.4f;
            case PropKind::Well: return 1.2f;
            default: return 0.9f;
        }
    };
    for (const Prop& p : villageProps()) {
        if (p.role == 0) continue;
        VillageBuilding b;
        b.role = p.role;
        b.pos = {p.x, p.z};
        b.radius = doorRadius(p);
        b.seed = p.seed;
        b.hasInterior = (p.kind == PropKind::ProofHall);
        if (b.hasInterior) {
            // Walkable physical interior anchor: villagers path through the doorway.
            b.door = nav_.nearestWalkable(kProofHall.interiorIdle, 0.5f);
        } else {
            // Gate guards stand just inside the wall, not outside it.
            const D2 doorAnchor = (p.kind == PropKind::Gate) ? D2{p.x * 0.90, p.z * 0.90} : b.pos;
            b.door = nav_.nearestWalkable(doorAnchor, p.kind == PropKind::Gate ? 0.8f : b.radius);
        }
        villageBuildings_.push_back(b);
    }

    // Worked crop plots: places rather than buildings, appended to the registry.
    for (int i = 0; i < kCropPlotCount; ++i) {
        VillageBuilding b;
        b.role = static_cast<uint8_t>(BuildingRole::Field);
        b.pos = kCropPlots[i];
        b.door = nav_.nearestWalkable(kCropPlots[i], 0.3f);
        villageBuildings_.push_back(b);
    }

    // Timber yard work site on the lower terrace for the village lumberjack.
    lumberYardIdx_ = -1;
    {
        VillageBuilding yard;
        yard.role = static_cast<uint8_t>(BuildingRole::Field);
        yard.pos = {32.0, 48.0};
        yard.door = nav_.nearestWalkable({32.0, 48.0}, 0.5f);
        lumberYardIdx_ = static_cast<int>(villageBuildings_.size());
        villageBuildings_.push_back(yard);
    }

    // Locate the nodes of the resource loops and seed the stocks.
    wellIdx_ = -1;
    treasuryIdx_ = -1;
    granaryIdx_ = -1;
    for (int i = 0; i < static_cast<int>(villageBuildings_.size()); ++i) {
        if (villageBuildings_[i].role == static_cast<uint8_t>(BuildingRole::Well) && wellIdx_ < 0) {
            wellIdx_ = i;
        }
        if (villageBuildings_[i].role == static_cast<uint8_t>(BuildingRole::Pavilion) &&
            treasuryIdx_ < 0) {
            treasuryIdx_ = i;
        }
        if (villageBuildings_[i].role == static_cast<uint8_t>(BuildingRole::Granary) &&
            granaryIdx_ < 0) {
            granaryIdx_ = i;
        }
    }
    if (wellIdx_ >= 0) villageBuildings_[wellIdx_].stock = WELL_START_STONES;
    if (treasuryIdx_ >= 0) villageBuildings_[treasuryIdx_].stock = TREASURY_START_STONES;
    if (granaryIdx_ >= 0) villageBuildings_[granaryIdx_].stock = GRANARY_START;
    timberStock_ = TIMBER_START;
    barricadeIntegrity_ = 100;
    villageDesperate_ = false;
    stoneAccum_ = 0.0f;
    lastVillagePhase_ = -1;
    academyHalted_ = false;
    unpaidGuards_ = 0;
    merchantEarnings_ = 0;
    marketDay_ = false;
    nearestVillager_ = -1;
    lastSpeech_.clear();
}

void Simulation::spawnVillagers() {
    villagers_.clear();

    std::vector<int> homes;
    std::vector<int> posts;
    std::vector<int> stalls;
    std::vector<int> fields;
    int academy = -1;
    int pavilion = -1;
    int well = -1;
    for (int i = 0; i < static_cast<int>(villageBuildings_.size()); ++i) {
        switch (static_cast<BuildingRole>(villageBuildings_[i].role)) {
            case BuildingRole::Home: homes.push_back(i); break;
            case BuildingRole::GuardPost: posts.push_back(i); break;
            case BuildingRole::MarketStall: stalls.push_back(i); break;
            case BuildingRole::Field: fields.push_back(i); break;
            case BuildingRole::Academy:
                if (academy < 0) academy = i;
                break;
            case BuildingRole::Pavilion:
                if (pavilion < 0) pavilion = i;
                break;
            case BuildingRole::Well:
                if (well < 0) well = i;
                break;
            default: break;
        }
    }

    // Deterministic population: same seed, same people, same lives.
    Rng rng(mix64(BASE_WORLD_SEED + runIndex_ * 7919U, 0xA11CE5ULL));
    for (int i = 0; i < 21; ++i) {
        Villager v;
        v.seed = rng.nextU32();
        v.rng = v.seed | 1U;
        v.role = static_cast<uint8_t>(i % 5);
        v.home = homes.empty() ? -1 : homes[static_cast<size_t>(i) % homes.size()];
        switch (static_cast<VillagerRole>(v.role)) {
            case VillagerRole::Guard:
                v.work = posts.empty() ? -1 : posts[static_cast<size_t>(i) % posts.size()];
                break;
            case VillagerRole::Student: v.work = academy; break;
            case VillagerRole::Elder: v.work = pavilion; break;
            case VillagerRole::Merchant:
                v.work = stalls.empty() ? -1 : stalls[static_cast<size_t>(i) % stalls.size()];
                break;
            case VillagerRole::Farmer:
                v.work = fields.empty() ? -1 : fields[static_cast<size_t>(i) % fields.size()];
                break;
            case VillagerRole::Lumberjack:
                v.work = lumberYardIdx_;
                break;
        }
        v.scale = 0.92f + rng.next() * 0.16f;
        v.speed = 0.85f + rng.next() * 0.50f;
        v.facing = rng.next() * TAU;
        v.phase = rng.next() * TAU;
        v.waitT = rng.next() * 2.0f;
        v.idleT = rng.next() * 10.0f;
        if (v.home >= 0) {
            const D2 door = villageBuildings_[static_cast<size_t>(v.home)].door;
            v.pos = nav_.nearestWalkable(
                {door.x + (static_cast<double>(rng.next()) - 0.5) * 1.4,
                 door.z + (static_cast<double>(rng.next()) - 0.5) * 1.4},
                0.7f);
        }
        v.target = v.pos;
        villagers_.push_back(v);
    }

    // One elder keeps the spirit spring: the carrier of the stone cycle.
    for (Villager& v : villagers_) {
        if (v.role == static_cast<uint8_t>(VillagerRole::Elder)) {
            v.keeper = true;
            break;
        }
    }

    // The market merchant: a real peddler with a stall, a home and a schedule.
    Villager m;
    m.pos = nav_.nearestWalkable(kMerchantSpot, 0.8f);
    m.target = m.pos;
    m.facing = std::atan2(11.8 - kMerchantSpot.z, -16.0 - kMerchantSpot.x);
    m.role = static_cast<uint8_t>(VillagerRole::Merchant);
    m.merchant = true;
    m.home = homes.empty() ? -1 : homes[0];
    m.work = stalls.empty() ? -1 : stalls[0];
    m.scale = 1.06f;
    m.seed = 0x5EED1234U;
    m.rng = m.seed;
    m.idleT = 3.0f;
    villagers_.push_back(m);

    // The village lumberjack: sole timber harvester sustaining barricades.
    Villager lj;
    lj.alive = true;
    lj.role = static_cast<uint8_t>(VillagerRole::Lumberjack);
    lj.home = homes.empty() ? -1 : homes.back();
    lj.work = lumberYardIdx_;
    if (lumberYardIdx_ >= 0) {
        const D2 door = villageBuildings_[static_cast<size_t>(lumberYardIdx_)].door;
        lj.pos = nav_.nearestWalkable(door, 0.5f);
    } else if (lj.home >= 0) {
        const D2 door = villageBuildings_[static_cast<size_t>(lj.home)].door;
        lj.pos = nav_.nearestWalkable(door, 0.5f);
    }
    lj.target = lj.pos;
    lj.facing = 0.0f;
    lj.scale = 1.04f;
    lj.seed = 0x5EED7777U;
    lj.rng = lj.seed;
    lj.idleT = 2.0f;
    villagers_.push_back(lj);

    // Pairwise social ledger: everyone starts neutral toward everyone.
    bonds_.assign(villagers_.size() * villagers_.size(), 0.0f);
}

void Simulation::updateVillage(float dt) {
    updateResources(dt);
    updateVillagers(dt);
    updateSecurity(dt);
}

void Simulation::updateResources(float dt) {
    // --- origin: the spirit spring condenses stones into the village well ---
    if (wellIdx_ >= 0) {
        VillageBuilding& well = villageBuildings_[static_cast<size_t>(wellIdx_)];
        if (well.stock < WELL_STONE_CAP) {
            stoneAccum_ += dt;
            while (stoneAccum_ >= STONE_REGEN_SECONDS && well.stock < WELL_STONE_CAP) {
                stoneAccum_ -= STONE_REGEN_SECONDS;
                ++well.stock;
            }
        } else {
            stoneAccum_ = 0.0f;  // full: condensation stops
        }
    }

    // --- consumers: the academy at daybreak, the guards at dusk -------------
    const DayPhase phase = phaseAt(dayClock_);
    if (static_cast<int>(phase) != lastVillagePhase_) {
        lastVillagePhase_ = static_cast<int>(phase);
        if (phase == DayPhase::Dawn) {
            if (wolfTide_) endWolfTide();
            if (gatesClosed_) setVillageGates(false);
            // Harvest: every able farmer brings grain to the granary.
            if (granaryIdx_ >= 0) {
                int workers = 0;
                for (const Villager& v : villagers_) {
                    if (!v.alive) continue;
                    if (v.role == static_cast<uint8_t>(VillagerRole::Farmer) && !v.wounded) ++workers;
                }
                VillageBuilding& granary = villageBuildings_[static_cast<size_t>(granaryIdx_)];
                granary.stock = std::min(GRANARY_CAP, granary.stock + workers * HARVEST_PER_FARMER);
            }
            // Timber harvest: every living, unwounded lumberjack fells timber.
            {
                int loggers = 0;
                for (const Villager& v : villagers_) {
                    if (!v.alive) continue;
                    if (v.role == static_cast<uint8_t>(VillagerRole::Lumberjack) && !v.wounded) {
                        ++loggers;
                    }
                }
                timberStock_ = std::min(TIMBER_CAP, timberStock_ + loggers * TIMBER_PER_LUMBERJACK);
            }
            villageDesperate_ = (barricadeIntegrity_ == 0 && timberStock_ == 0);
            // Forensics & rumors decay daily; dead villagers or scars draw investigators.
            traceLedger_.decayAll(1.0);
            rumorNet_.decayBeliefs(1.0);
            int deadCount = 0;
            for (const Villager& v : villagers_) {
                if (!v.alive) ++deadCount;
            }
            bool hasMajorTrace = false;
            for (const WorldTrace& t : traceLedger_.traces()) {
                if (t.suppressed) continue;
                const uint32_t major = TraceChannel::Corpse | TraceChannel::Tamper;
                if ((t.channels & major) != 0u) {
                    hasMajorTrace = true;
                    break;
                }
            }
            if (deadCount > 0 || hasMajorTrace) {
                investigator_ = runInvestigatorSweep({0.0, 0.0}, 180.0, deadCount >= 3 ? 3 : 2);
            }
        } else if (phase == DayPhase::Night) {
            // Gate policy first: paid guards bar the gates at nightfall. Unpaid
            // guards leave the village open. If a wolf tide then breaches broken
            // barricades, it forces the gates back open.
            if (unpaidGuards_ == 0) {
                if (!gatesClosed_) setVillageGates(true);
            } else {
                if (gatesClosed_) setVillageGates(false);
                showToast("The gates stand unwatched - the guards are unpaid.", pal::Cinnabar, 3.4f);
            }
            // Every second night the pack gathers outside the gates.
            if (dayNumber_ % 2 == 0 && !wolfTide_) startWolfTide();
        } else if (phase == DayPhase::Day) {
            // Every third day the market takes over the square.
            marketDay_ = (dayNumber_ % 3 == 0);
            if (marketDay_) {
                showToast("Market day - the square fills with stalls and gossip.", pal::GoldBright, 3.6f);
            }
            if (treasuryIdx_ >= 0 &&
                villageBuildings_[static_cast<size_t>(treasuryIdx_)].stock >= ACADEMY_COST) {
                villageBuildings_[static_cast<size_t>(treasuryIdx_)].stock -= ACADEMY_COST;
                academyHalted_ = false;
                for (Villager& v : villagers_) {
                    if (!v.alive) continue;
                    if (v.role == static_cast<uint8_t>(VillagerRole::Student)) {
                        v.loyalty = clampf(v.loyalty + 0.08f, -1.0f, 1.0f);
                    }
                }
            } else {
                academyHalted_ = true;
                for (Villager& v : villagers_) {
                    if (!v.alive) continue;
                    if (v.role == static_cast<uint8_t>(VillagerRole::Student)) {
                        v.loyalty = clampf(v.loyalty - 0.15f, -1.0f, 1.0f);
                    }
                }
                showToast("The academy cannot pay for Gu refinement - lessons halt.", pal::Cinnabar, 3.0f);
            }
        } else if (phase == DayPhase::Dusk) {
            marketDay_ = false;
            unpaidGuards_ = 0;
            for (Villager& v : villagers_) {
                if (!v.alive) continue;
                if (v.role != static_cast<uint8_t>(VillagerRole::Guard)) continue;
                if (treasuryIdx_ >= 0 &&
                    villageBuildings_[static_cast<size_t>(treasuryIdx_)].stock >= GUARD_WAGE) {
                    villageBuildings_[static_cast<size_t>(treasuryIdx_)].stock -= GUARD_WAGE;
                    v.unpaid = false;
                    v.loyalty = clampf(v.loyalty + 0.10f, -1.0f, 1.0f);
                } else {
                    v.unpaid = true;
                    v.loyalty = clampf(v.loyalty - 0.20f, -1.0f, 1.0f);
                    ++unpaidGuards_;
                }
            }
            if (unpaidGuards_ > 0) {
                showToast("The guards go unpaid - the towers will stand empty.", pal::Cinnabar, 3.4f);
            }

            // The peddler's takings are taxed into the clan treasury. A full
            // treasury leaves the coins banked with the merchant.
            if (treasuryIdx_ >= 0 && merchantEarnings_ > 0) {
                VillageBuilding& treasury = villageBuildings_[static_cast<size_t>(treasuryIdx_)];
                const int space = TREASURY_STONE_CAP - treasury.stock;
                const int moved = std::min(space, merchantEarnings_);
                treasury.stock += moved;
                merchantEarnings_ -= moved;
            }

            // Evening meal: everyone needs one grain. Miss it and go hungry -
            // and hunger sours loyalty, which already drives work and duty.
            if (granaryIdx_ >= 0) {
                VillageBuilding& granary = villageBuildings_[static_cast<size_t>(granaryIdx_)];
                int hungry = 0;
                for (Villager& v : villagers_) {
                    if (!v.alive) continue;
                    if (granary.stock >= MEAL_GRAIN) {
                        granary.stock -= MEAL_GRAIN;
                        v.hungry = false;
                    } else {
                        v.hungry = true;
                        v.loyalty = clampf(v.loyalty - 0.08f, -1.0f, 1.0f);
                        ++hungry;
                    }
                }
                if (hungry > 0) {
                    showToast("The granary is empty - " + std::to_string(hungry) + " went hungry.",
                              pal::Cinnabar, 3.0f);
                }
            }

            // Timber upkeep: (1) daily firewood, (2) barricade repairs.
            if (timberStock_ >= TIMBER_DAILY_UPKEEP) {
                timberStock_ -= TIMBER_DAILY_UPKEEP;
            } else {
                timberStock_ = 0;
                for (Villager& v : villagers_) {
                    if (!v.alive) continue;
                    v.loyalty = clampf(v.loyalty - 0.08f, -1.0f, 1.0f);
                }
                showToast("The timber sheds are bare - hearths go cold.", pal::Cinnabar, 3.2f);
            }
            if (barricadeIntegrity_ < 100) {
                const int used = std::min(timberStock_, REPAIR_TIMBER_COST);
                if (used > 0) {
                    timberStock_ -= used;
                    barricadeIntegrity_ =
                        std::min(100, barricadeIntegrity_ + used * REPAIR_INTEGRITY_PER_TIMBER);
                } else {
                    showToast("No timber remains - the splintered barricades stay broken.",
                              pal::Cinnabar, 3.4f);
                }
            }
            villageDesperate_ = (barricadeIntegrity_ == 0 && timberStock_ == 0);
        }
    }
}

void Simulation::updateVillagers(float dt) {
    auto firstOf = [this](BuildingRole role) -> int {
        for (int i = 0; i < static_cast<int>(villageBuildings_.size()); ++i) {
            if (villageBuildings_[i].role == static_cast<uint8_t>(role)) return i;
        }
        return -1;
    };
    const int tavern = firstOf(BuildingRole::Tavern);
    int proofTavern = -1;
    for (int i = 0; i < static_cast<int>(villageBuildings_.size()); ++i) {
        if (villageBuildings_[i].role == static_cast<uint8_t>(BuildingRole::Tavern) &&
            villageBuildings_[i].hasInterior) {
            proofTavern = i;
            break;
        }
    }
    const DayPhase phase = phaseAt(dayClock_);

    auto moveToward = [&](Villager& v, D2 point, float speedScale) {
        const D2 to{point.x - v.pos.x, point.z - v.pos.z};
        const float dist = dlen(to);
        if (dist < 1e-4f) return;
        const D2 dir{to.x / dist, to.z / dist};
        const float hunger = v.hungry ? 0.8f : 1.0f;  // an empty stomach slows the step
        const double step = static_cast<double>(v.speed * speedScale * hunger * dt);
        const double take = std::min(step, static_cast<double>(dist));
        v.pos.x += dir.x * take;
        v.pos.z += dir.z * take;
        v.facing = dampAngle(v.facing, std::atan2(to.z, to.x), 8.0f, dt);
        v.phase += dt * (4.5f + v.speed * 2.0f);
        v.walking = true;
    };

    for (size_t vi = 0; vi < villagers_.size(); ++vi) {
        Villager& v = villagers_[vi];
        if (!v.alive) continue;
        v.idleT += dt;
        v.walking = false;
        if (v.speechT > 0.0f) {
            v.speechT -= dt;
            if (v.speechT <= 0.0f) v.speech.clear();
        }

        // Wounds heal with rest, not instantly at dawn.
        if (v.wounded) {
            v.woundedT -= dt;
            if (v.woundedT <= 0.0f) {
                v.wounded = false;
                v.hp = VILLAGER_MAX_HP;
                v.lastGoal = -2;  // re-plan
            }
        }

        // Beasts in the open make civilians run for their homes. Guards hold
        // their posts - they are the answer, not the panic.
        bool threatened = false;
        if (!v.inside && !v.wounded && v.role != static_cast<uint8_t>(VillagerRole::Guard)) {
            for (const Enemy& en : enemies_) {
                if (!en.alive) continue;
                if (ddist(en.pos, v.pos) < static_cast<double>(FLEE_RADIUS)) {
                    threatened = true;
                    break;
                }
            }
        }

        // --- scheduled destination -------------------------------------------
        int goalIdx = -1;
        bool wantsInside = false;
        switch (phase) {
            case DayPhase::Dawn:
                goalIdx = (v.role == static_cast<uint8_t>(VillagerRole::Guard)) ? v.work : wellIdx_;
                break;
            case DayPhase::Day:
                goalIdx = v.work;
                // Market day pulls the trades into the square (guards stay).
                if (marketDay_ && v.role != static_cast<uint8_t>(VillagerRole::Guard)) goalIdx = wellIdx_;
                // Unpaid guards abandon their posts; a halted academy sends
                // its students home. Both are downstream effects of scarcity.
                // Devoted guards and students serve even when the treasury is
                // empty; the disaffected walk away.
                if (v.unpaid && v.role == static_cast<uint8_t>(VillagerRole::Guard) && v.loyalty <= 0.35f) {
                    goalIdx = v.home;
                }
                if (academyHalted_ && v.role == static_cast<uint8_t>(VillagerRole::Student) &&
                    v.loyalty <= 0.35f) {
                    goalIdx = v.home;
                }
                break;
            case DayPhase::Dusk:
                if (v.merchant) {
                    goalIdx = v.work;
                } else if (proofTavern >= 0 && v.home >= 0 &&
                           villageBuildings_[static_cast<size_t>(v.home)].pos.z > VILLAGE_TIER_EDGE) {
                    // Lower-terrace villagers physically walk inside the ProofHall tavern.
                    goalIdx = proofTavern;
                } else {
                    goalIdx = tavern;
                }
                break;
            case DayPhase::Night:
                goalIdx = v.home;
                wantsInside = true;
                break;
        }

        // The spring keeper runs the stone route regardless of the phase,
        // but sleeps at home like everyone else.
        if (v.keeper) {
            if (phase == DayPhase::Night) {
                goalIdx = v.home;
                wantsInside = true;
            } else if (v.carry > 0) {
                goalIdx = treasuryIdx_;
            } else {
                goalIdx = wellIdx_;
            }
        }

        // Danger and injury override any duty.
        if (v.wounded || threatened) {
            goalIdx = v.home;
            wantsInside = true;
        }
        if (goalIdx < 0) goalIdx = v.home;
        if (goalIdx < 0) continue;
        const D2 goalPoint = villageBuildings_[static_cast<size_t>(goalIdx)].door;

        if (static_cast<int>(phase) != v.lastPhase || goalIdx != v.lastGoal) {
            v.lastPhase = static_cast<int>(phase);
            v.lastGoal = goalIdx;
            v.inside = false;
            v.path = nav_.findPath(v.pos, goalPoint);
            v.pathIdx = 0;
            v.waitT = 0.0f;
            v.target = goalPoint;
        }

        // --- follow the path --------------------------------------------------
        if (v.pathIdx < static_cast<int>(v.path.size())) {
            const D2 wp = v.path[static_cast<size_t>(v.pathIdx)];
            if (dlen(D2{wp.x - v.pos.x, wp.z - v.pos.z}) < 0.24f) {
                ++v.pathIdx;
            } else {
                moveToward(v, wp, threatened ? 1.55f : 1.0f);
            }
        } else if (wantsInside) {
            v.inside = true;
            v.walking = false;
        } else {
            // --- resource transfer for the spring keeper ----------------------
            if (v.keeper) {
                bool acted = false;
                if (v.carry == 0 && goalIdx == wellIdx_ && wellIdx_ >= 0 &&
                    villageBuildings_[static_cast<size_t>(wellIdx_)].stock > 0) {
                    const int take =
                        std::min(KEEPER_CARRY, villageBuildings_[static_cast<size_t>(wellIdx_)].stock);
                    villageBuildings_[static_cast<size_t>(wellIdx_)].stock -= take;
                    v.carry = take;
                    acted = true;
                } else if (v.carry > 0 && goalIdx == treasuryIdx_ && treasuryIdx_ >= 0 &&
                           villageBuildings_[static_cast<size_t>(treasuryIdx_)].stock <
                               TREASURY_STONE_CAP) {
                    const int space = TREASURY_STONE_CAP -
                                      villageBuildings_[static_cast<size_t>(treasuryIdx_)].stock;
                    const int moved = std::min(space, v.carry);
                    villageBuildings_[static_cast<size_t>(treasuryIdx_)].stock += moved;
                    v.carry -= moved;
                    acted = true;
                }
                if (acted) continue;
            }

            if (v.waitT > 0.0f) {
                v.waitT -= dt;
            } else {
                // Loiter: small walkable wander around the destination, biased
                // toward the best-liked neighbour so friends cluster.
                const D2 to{v.target.x - v.pos.x, v.target.z - v.pos.z};
                if (dlen(to) < 0.18f) {
                    v.waitT = 1.4f + unitFloat(v.rng) * 3.2f;
                    v.rng = v.rng * 1664525U + 1013904223U;
                    const size_t n = villagers_.size();
                    int friendIdx = -1;
                    float bestB = 0.05f;
                    for (size_t j = 0; j < n; ++j) {
                        if (j == vi || !villagers_[j].alive || villagers_[j].inside) continue;
                        if (bonds_[vi * n + j] > bestB) {
                            bestB = bonds_[vi * n + j];
                            friendIdx = static_cast<int>(j);
                        }
                    }
                    const bool stayInProofHall =
                        villageBuildings_[static_cast<size_t>(goalIdx)].hasInterior;
                    for (int tries = 0; tries < 6; ++tries) {
                        const float a = unitFloat(v.rng) * TAU;
                        v.rng = v.rng * 1664525U + 1013904223U;
                        const float r = 0.5f + unitFloat(v.rng) * 1.3f;
                        v.rng = v.rng * 1664525U + 1013904223U;
                        const D2 anchorV =
                            (!stayInProofHall && friendIdx >= 0)
                                ? villagers_[static_cast<size_t>(friendIdx)].pos
                                : v.pos;
                        const D2 cand{anchorV.x + static_cast<double>(std::cos(a) * r),
                                      anchorV.z + static_cast<double>(std::sin(a) * r)};
                        if (stayInProofHall && !insideProofHallInterior(cand.x, cand.z, 0.6)) {
                            continue;
                        }
                        if (nav_.walkableAt(cand.x, cand.z)) {
                            v.target = cand;
                            break;
                        }
                    }
                } else {
                    moveToward(v, v.target, 0.55f);
                }
            }
        }
    }

    // Soft separation so a crowd does not collapse into one puppet.
    for (size_t i = 0; i < villagers_.size(); ++i) {
        if (!villagers_[i].alive) continue;
        for (size_t j = i + 1; j < villagers_.size(); ++j) {
            Villager& a = villagers_[i];
            Villager& b = villagers_[j];
            if (!b.alive || a.inside || b.inside) continue;
            const D2 d{b.pos.x - a.pos.x, b.pos.z - a.pos.z};
            const float len = dlen(d);

            // Shared idle time at dusk warms mutual opinion and spreads rumors.
            if (phase == DayPhase::Dusk && len < 3.2f && !a.walking && !b.walking) {
                const size_t n = villagers_.size();
                const float warm = dt * 0.012f;
                bonds_[i * n + j] = clampf(bonds_[i * n + j] + warm, -1.0f, 1.0f);
                bonds_[j * n + i] = clampf(bonds_[j * n + i] + warm, -1.0f, 1.0f);
                if (rumorNet_.beliefCount() > 0u) {
                    const double dayNow = simDayTime();
                    rumorNet_.shareBetween(a.seed, b.seed, dayNow);
                    rumorNet_.shareBetween(b.seed, a.seed, dayNow);
                }
            }

            const float minLen = 0.52f;
            if (len >= minLen || len < 1e-4f) continue;
            const float push = (minLen - len) * 0.5f;
            const D2 n{d.x / len, d.z / len};
            a.pos.x -= n.x * static_cast<double>(push);
            a.pos.z -= n.z * static_cast<double>(push);
            b.pos.x += n.x * static_cast<double>(push);
            b.pos.z += n.z * static_cast<double>(push);
        }
    }
}

void Simulation::updateSecurity(float dt) {
    guardCooldown_ = std::max(0.0f, guardCooldown_ - dt);
    if (guardCooldown_ > 0.0f) return;
    for (const Villager& v : villagers_) {
        if (!v.alive) continue;
        if (v.role != static_cast<uint8_t>(VillagerRole::Guard)) continue;
        if (v.unpaid || v.wounded || v.inside || v.work < 0) continue;
        if (v.lastGoal != v.work) continue;  // must be posted at the tower
        const D2 post = villageBuildings_[static_cast<size_t>(v.work)].door;
        Enemy* best = nullptr;
        float bestD = GUARD_RANGE;
        for (Enemy& e : enemies_) {
            if (!e.alive) continue;
            const float d = static_cast<float>(ddist(e.pos, post));
            if (d < bestD) {
                bestD = d;
                best = &e;
            }
        }
        if (best == nullptr) continue;
        guardCooldown_ = GUARD_COOLDOWN;
        const float ang = std::atan2(best->pos.z - post.z, best->pos.x - post.x);
        addSlash(post, ang, bestD, 0.10f, 0.20f, 0.14f, 1.05f, fade(pal::Jade, 0.85f));
        damageEnemy(*best, GUARD_DAMAGE, post, 1.5f, false);
        break;  // one guard strike per cooldown
    }
}

void Simulation::hurtVillager(Villager& v, float dmg) {
    if (!v.alive || v.inside || v.wounded) return;
    v.hp -= dmg;
    addFloatText(v.pos, 1.9f, "-" + std::to_string(static_cast<int>(std::lround(dmg))),
                 rgba(255, 128, 106, 255), 0.8f, 18.0f);
    addParticles(v.pos, 0.8, 5, pal::Cinnabar, 2.2f, 0.40f, 0.05f, 5.0f, 1.2f);
    if (v.hp <= 0.0f) {
        v.hp = 0.0f;
        v.wounded = true;
        v.woundedT = 120.0f;  // six in-game hours of rest
        v.lastGoal = -2;
        if (wolfTide_) ++tideWounds_;
        showToast("A villager was wounded - a pair of hands leaves the trades.", pal::Cinnabar, 2.6f);
        emitSfx(Sfx::Hurt, 0.6f, 1.2f);
    }
}

void Simulation::killVillager(Villager& v, bool byPlayer) {
    if (!v.alive) return;
    v.alive = false;
    v.hp = 0.0f;
    v.wounded = false;
    v.walking = false;
    v.speech.clear();
    v.speechT = 0.0f;
    if (wolfTide_) ++tideWounds_;

    // Emit physical/scent/corpse traces and record ONLY local witness observations.
    const uint32_t killerId = byPlayer ? kPlayerActorId : 0u;
    const int killerRank = byPlayer ? player_.cultivationRank : 1;
    const double dayNow = simDayTime();
    traceLedger_.emit(killerId, v.pos, dayNow,
                      TraceChannel::Corpse | TraceChannel::Physical | TraceChannel::Scent,
                      killerRank, pathTag("murder"), 1.6f, 0.08f);
    for (const Villager& w : villagers_) {
        if (&w == &v || !w.alive || w.inside) continue;
        if (ddist(w.pos, v.pos) <= 14.0) {
            rumorNet_.recordObservation(w.seed, killerId, pathTag("killed_villager"),
                                        v.pos, 0.92f, dayNow);
        }
    }

    addRing(v.pos, 0.2f, 1.4f, 0.45f, 0.0f, fade(pal::Cinnabar, 0.78f), 0.06f, 0.07);
    addParticles(v.pos, 0.9, 14, pal::Cinnabar, 3.0f, 0.55f, 0.06f, 6.0f, 1.6f);
    emitSfx(Sfx::Hurt, 0.85f, 0.72f);
    if (v.role == static_cast<uint8_t>(VillagerRole::Lumberjack)) {
        showToast(byPlayer ? "The lumberjack falls - the village timber yard stands silent."
                           : "The lumberjack perished - no one remains to fell timber.",
                  pal::Cinnabar, 3.8f, true);
    }
}

void Simulation::startWolfTide() {
    if (wolfTide_) return;
    wolfTide_ = true;
    tideWounds_ = 0;
    tideKills0_ = kills_;
    const bool breached = (barricadeIntegrity_ < BARRICADE_BREACH_THRESHOLD);
    // A pack gathers outside the four gates and presses in.
    for (int g = 0; g < 4; ++g) {
        const double a = static_cast<double>(g) * PI * 0.5;
        for (int k = 0; k < 2; ++k) {
            const double r = 33.5 + 1.8 * static_cast<double>(k);
            const double off = (static_cast<double>(k) - 0.5) * 3.4;
            const D2 pos{std::cos(a) * r - std::sin(a) * off, std::sin(a) * r + std::cos(a) * off};
            spawnEnemyAt(pos, 1, true);
        }
    }
    if (breached) {
        setVillageGates(false);
        for (int g = 0; g < 4; ++g) {
            const double a = static_cast<double>(g) * PI * 0.5;
            const D2 pos{std::cos(a) * 31.0, std::sin(a) * 31.0};
            spawnEnemyAt(pos, 1, true);
        }
        showToast("Wolf tide breaches the broken barricades!", pal::Cinnabar, 4.4f, true);
    } else {
        showToast("Wolf tide! The pack presses the gates.", pal::Cinnabar, 4.0f, true);
    }
    barricadeIntegrity_ = std::max(0, barricadeIntegrity_ - TIDE_BARRICADE_DAMAGE);
    villageDesperate_ = (barricadeIntegrity_ == 0 && timberStock_ == 0);
    emitShake(2.0f);
    emitSfx(Sfx::Defeat, 0.5f, 1.4f);
}

void Simulation::setVillageGates(bool closed) {
    gatesClosed_ = closed;
    world_.setGatesClosed(closed);
    // Toggle dynamic NavGrid obstacle masks directly — zero full rebuild needed.
    for (const Prop& p : villageProps()) {
        if (p.kind != PropKind::Gate) continue;
        nav_.setDynamicBlockedRect(p.x - p.w * 0.5, p.z - p.d * 0.5,
                                   p.x + p.w * 0.5, p.z + p.d * 0.5, closed, 0.45);
    }
}

void Simulation::endWolfTide() {
    if (!wolfTide_) return;
    wolfTide_ = false;
    int scattered = 0;
    for (Enemy& e : enemies_) {
        if (e.tide && e.alive) {
            e.alive = false;
            e.removed = true;
            addRing(e.pos, 0.2f, 1.2f, 0.40f, 0.0f, fade(pal::Muted, 0.55f), 0.05f, 0.06);
            ++scattered;
        }
    }
    // The clan is judged by how the night went.
    const float breachPenalty = (barricadeIntegrity_ < 40) ? 0.12f : 0.0f;
    for (Villager& v : villagers_) {
        if (!v.alive) continue;
        v.loyalty = clampf(v.loyalty + 0.08f - 0.05f * static_cast<float>(tideWounds_) - breachPenalty,
                           -1.0f, 1.0f);
    }
    const int slain = kills_ - tideKills0_;
    showToast("The wolf tide breaks: " + std::to_string(slain) + " slain, " +
                  std::to_string(tideWounds_) + " villagers wounded" +
                  (scattered > 0 ? ", the rest scatter." : "."),
              pal::GoldBright, 4.2f);
}

int Simulation::debugProofHallBuildingIdx() const {
    for (int i = 0; i < static_cast<int>(villageBuildings_.size()); ++i) {
        if (villageBuildings_[i].hasInterior) return i;
    }
    return -1;
}

int Simulation::debugVillagerCount() const {
    int n = 0;
    for (const Villager& v : villagers_) {
        if (v.alive) ++n;
    }
    return n;
}

bool Simulation::debugLumberjackAlive() const {
    for (const Villager& v : villagers_) {
        if (v.role == static_cast<uint8_t>(VillagerRole::Lumberjack)) return v.alive;
    }
    return false;
}

D2 Simulation::debugLumberjackPos() const {
    for (const Villager& v : villagers_) {
        if (v.role == static_cast<uint8_t>(VillagerRole::Lumberjack)) return v.pos;
    }
    return {0.0, 0.0};
}

int Simulation::debugApplyConcealment(D2 center, double radius, uint32_t channels, int rank) {
    return traceLedger_.applyCountermeasure(kPlayerActorId, center, radius, channels,
                                            rank, simDayTime(), pathTag("conceal"));
}

std::vector<TraceHit> Simulation::debugRunTrackerQuery(D2 origin, double range, uint32_t channels,
                                                       int trackerRank) const {
    return traceLedger_.queryTracker(origin, range, channels, trackerRank);
}

int Simulation::debugShareRumors(uint32_t speakerSeed, uint32_t listenerSeed) {
    return rumorNet_.shareBetween(speakerSeed, listenerSeed, simDayTime());
}

InvestigatorReport Simulation::runInvestigatorSweep(D2 origin, double range, int trackerRank) {
    InvestigatorReport rep;
    rep.investigatorRank = std::clamp(trackerRank, 1, 5);
    const uint32_t allChannels = TraceChannel::Physical | TraceChannel::Scent |
                                 TraceChannel::Metaphysical | TraceChannel::Corpse |
                                 TraceChannel::Tamper;
    const std::vector<TraceHit> hits =
        traceLedger_.queryTracker(origin, range, allChannels, rep.investigatorRank);

    float traceSignal = 0.0f;
    float bestActorSignal = 0.0f;
    for (const TraceHit& h : hits) {
        if ((h.matchedChannels & static_cast<uint32_t>(TraceChannel::Tamper)) != 0u) {
            ++rep.tamperHits;
        } else {
            ++rep.traceHits;
        }
        traceSignal += h.signal;
        if (h.actorId != 0u && h.signal > bestActorSignal) {
            bestActorSignal = h.signal;
            rep.suspectedActorId = h.actorId;
            rep.lastTrackedPos = h.pos;
        }
    }

    float maxWitnessConf = 0.0f;
    for (const Villager& v : villagers_) {
        if (!v.alive || ddist(v.pos, origin) > range) continue;
        AgentBelief b;
        if (rumorNet_.strongestBelief(v.seed, kPlayerActorId, b) && b.confidence > maxWitnessConf) {
            maxWitnessConf = b.confidence;
            if (rep.suspectedActorId == 0u) {
                rep.suspectedActorId = kPlayerActorId;
                rep.lastTrackedPos = b.location;
            }
        }
    }

    rep.suspicion = clamp01(traceSignal * 0.25f + static_cast<float>(rep.tamperHits) * 0.22f +
                            maxWitnessConf * 0.45f);
    rep.dispatched = (rep.traceHits > 0 || rep.tamperHits > 0 || maxWitnessConf >= 0.45f);
    return rep;
}

InvestigatorReport Simulation::debugRunInvestigatorSweep(D2 origin, double range, int trackerRank) {
    investigator_ = runInvestigatorSweep(origin, range, trackerRank);
    return investigator_;
}

void Simulation::debugSetTimberStock(int n) {
    timberStock_ = std::clamp(n, 0, TIMBER_CAP);
    villageDesperate_ = (barricadeIntegrity_ == 0 && timberStock_ == 0);
}

void Simulation::debugSetBarricadeIntegrity(int n) {
    barricadeIntegrity_ = std::clamp(n, 0, 100);
    villageDesperate_ = (barricadeIntegrity_ == 0 && timberStock_ == 0);
}

int Simulation::debugVillagersInside() const {
    int n = 0;
    for (const Villager& v : villagers_) {
        if (v.alive && v.inside) ++n;
    }
    return n;
}

void Simulation::debugFastForwardVillage(float seconds) {
    constexpr float kStep = 1.0f / 60.0f;
    for (float t = 0.0f; t < seconds; t += kStep) updateVillage(kStep);
}

void Simulation::debugFastForwardCombat(float seconds) {
    constexpr float kStep = 1.0f / 60.0f;
    for (float t = 0.0f; t < seconds; t += kStep) {
        updateEnemies(kStep);
        if (state_ != ScreenState::Playing) break;
        updateVillage(kStep);
        updateEffects(kStep);
        cleanupEntities();
    }
}

int Simulation::debugWoundedVillagers() const {
    int n = 0;
    for (const Villager& v : villagers_) {
        if (v.alive && v.wounded) ++n;
    }
    return n;
}

int Simulation::debugVillagersFleeing() const {
    int n = 0;
    for (const Villager& v : villagers_) {
        if (v.alive && !v.inside && !v.wounded && v.home >= 0 && v.lastGoal == v.home) ++n;
    }
    return n;
}

D2 Simulation::debugGuardOnDutyPost() const {
    for (const Villager& v : villagers_) {
        if (!v.alive) continue;
        if (v.role != static_cast<uint8_t>(VillagerRole::Guard)) continue;
        if (v.unpaid || v.wounded || v.inside || v.work < 0 || v.lastGoal != v.work) continue;
        return villageBuildings_[static_cast<size_t>(v.work)].door;
    }
    return {0.0, 0.0};
}

D2 Simulation::debugVillagerPos(int i) const {
    if (i < 0 || i >= static_cast<int>(villagers_.size())) return {0.0, 0.0};
    return villagers_[static_cast<size_t>(i)].pos;
}

float Simulation::debugAverageLoyalty() const {
    int living = 0;
    float sum = 0.0f;
    for (const Villager& v : villagers_) {
        if (!v.alive) continue;
        sum += v.loyalty;
        ++living;
    }
    return living > 0 ? sum / static_cast<float>(living) : 0.0f;
}

void Simulation::debugSetLoyalty(float val) {
    for (Villager& v : villagers_) {
        if (v.alive) v.loyalty = clampf(val, -1.0f, 1.0f);
    }
}

float Simulation::debugMerchantOpinion() const {
    for (const Villager& v : villagers_) {
        if (v.alive && v.merchant) return v.playerOpinion;
    }
    return 0.0f;
}

void Simulation::debugSetMerchantOpinion(float val) {
    for (Villager& v : villagers_) {
        if (v.alive && v.merchant) {
            v.playerOpinion = clampf(val, -1.0f, 1.0f);
            break;
        }
    }
}

float Simulation::debugMaxBond() const {
    float m = 0.0f;
    for (float b : bonds_) m = std::max(m, b);
    return m;
}

int Simulation::debugGranaryGrain() const {
    return granaryIdx_ >= 0 ? villageBuildings_[static_cast<size_t>(granaryIdx_)].stock : 0;
}

void Simulation::debugSetGranaryGrain(int n) {
    if (granaryIdx_ >= 0) {
        villageBuildings_[static_cast<size_t>(granaryIdx_)].stock = std::clamp(n, 0, GRANARY_CAP);
    }
}

int Simulation::debugHungryVillagers() const {
    int n = 0;
    for (const Villager& v : villagers_) {
        if (v.alive && v.hungry) ++n;
    }
    return n;
}

int Simulation::debugWellStones() const {
    return wellIdx_ >= 0 ? villageBuildings_[static_cast<size_t>(wellIdx_)].stock : 0;
}

int Simulation::debugTreasuryStones() const {
    return treasuryIdx_ >= 0 ? villageBuildings_[static_cast<size_t>(treasuryIdx_)].stock : 0;
}

void Simulation::debugSetWellStones(int n) {
    if (wellIdx_ >= 0) {
        villageBuildings_[static_cast<size_t>(wellIdx_)].stock = std::clamp(n, 0, WELL_STONE_CAP);
    }
}

void Simulation::debugSetTreasuryStones(int n) {
    if (treasuryIdx_ >= 0) {
        villageBuildings_[static_cast<size_t>(treasuryIdx_)].stock = std::clamp(n, 0, TREASURY_STONE_CAP);
    }
}

int Simulation::debugGuardsOnDuty() const {
    int n = 0;
    for (const Villager& v : villagers_) {
        if (!v.alive) continue;
        if (v.role == static_cast<uint8_t>(VillagerRole::Guard) && v.work >= 0 && v.lastGoal == v.work) {
            ++n;
        }
    }
    return n;
}

}  // namespace re
