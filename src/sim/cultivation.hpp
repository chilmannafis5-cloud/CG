#pragma once
// Headless cultivation loadout & qualitative rank perception (pure C++17).
// Adapted from Ve-eng's ability_system.hpp into Reverend Engine's simulation layer:
//   - Zero rigid classes: combat verbs emerge from equipped gear & Gu apparatus.
//   - Unbounded apparatus slots, strictly bounded by weight, upkeep, and strain.
//   - Qualitative Rank 1-5 perception gulf: telegraph clarity, aura pressure,
//     non-linear mitigation, and situational upset chance.
// Zero raylib, window, camera, or UI dependencies (BOUNDARY_AUDIT_HITS = 0).

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "core/math.hpp"
#include "core/prng.hpp"
#include "core/simhash.hpp"

namespace re {

// --- Character Identity & Innate Cultivation Aptitude (DESIGN.md §12) -------

enum class AptitudeGrade : uint8_t { D = 0, C = 1, B = 2, A = 3 };

inline const char* aptitudeGradeName(AptitudeGrade g) {
    switch (g) {
        case AptitudeGrade::A: return "A";
        case AptitudeGrade::B: return "B";
        case AptitudeGrade::C: return "C";
        default: return "D";
    }
}

struct CharacterIdentity {
    std::string name = "Lin Shen";
    AptitudeGrade aptitude = AptitudeGrade::C;
    int aperturePct = 50;
    uint32_t originSeed = 0u;
};

// Deterministic character roll (weighted A 8%, B 22%, C 45%, D 25%; zero wall-clock RNG).
inline CharacterIdentity rollCharacterIdentity(uint32_t seed, const std::string& customName = "") {
    static constexpr const char* kNames[] = {
        "Lin Shen", "Gu Chen", "Bai Mo", "Shen Yue",
        "Mo Han",   "Su Qing", "Yan Qiu", "Zhou Ming",
    };
    const uint32_t h1 = hashU32(seed ^ 0xA1B2C3D4u);
    const uint32_t h2 = hashU32(seed ^ 0x55AA1234u);
    const uint32_t h3 = hashU32(seed ^ 0x9E3779B9u);

    CharacterIdentity id;
    id.originSeed = seed;
    id.name = customName.empty() ? std::string(kNames[h1 % 8u]) : customName;

    const float roll = unitFloat(h2);
    if (roll < 0.25f) {
        id.aptitude = AptitudeGrade::D;
        id.aperturePct = 20 + static_cast<int>(h3 % 20u);  // 20..39%
    } else if (roll < 0.70f) {
        id.aptitude = AptitudeGrade::C;
        id.aperturePct = 40 + static_cast<int>(h3 % 20u);  // 40..59%
    } else if (roll < 0.92f) {
        id.aptitude = AptitudeGrade::B;
        id.aperturePct = 60 + static_cast<int>(h3 % 20u);  // 60..79%
    } else {
        id.aptitude = AptitudeGrade::A;
        id.aperturePct = 80 + static_cast<int>(h3 % 20u);  // 80..99%
    }
    return id;
}

// Calibrated so default Grade C (50%) keeps exact 1.00x baseline capacity/regen.
inline float aptitudeEssenceCapacityScale(int aperturePct) {
    const float pct = clampf(static_cast<float>(aperturePct) / 100.0f, 0.20f, 0.99f);
    return 0.60f + 0.80f * pct;
}

inline float aptitudeEssenceRegenScale(int aperturePct) {
    const float pct = clampf(static_cast<float>(aperturePct) / 100.0f, 0.20f, 0.99f);
    return 0.65f + 0.70f * pct;
}

// Deterministic FNV-1a 32-bit tag for cultivation paths & attributes.
constexpr uint32_t pathTag(const char* s) {
    uint32_t h = 2166136261u;
    if (!s) return h;
    while (*s != '\0') {
        h ^= static_cast<uint8_t>(*s++);
        h *= 16777619u;
    }
    return h;
}

enum class CapabilityFlag : uint32_t {
    None           = 0u,
    Melee          = 1u << 0,
    Ranged         = 1u << 1,
    Arcane         = 1u << 2,
    Summon         = 1u << 3,
    Flight         = 1u << 4,
    Teleport       = 1u << 5,
    Stealth        = 1u << 6,
    Track          = 1u << 7,
    Conceal        = 1u << 8,
    SpatialStorage = 1u << 9,
};

constexpr uint32_t operator|(CapabilityFlag a, CapabilityFlag b) {
    return static_cast<uint32_t>(a) | static_cast<uint32_t>(b);
}
constexpr uint32_t operator|(uint32_t a, CapabilityFlag b) {
    return a | static_cast<uint32_t>(b);
}

enum class ModuleSlot : uint8_t {
    Weapon,
    Armor,
    Apparatus,
    Utility,
};

struct EquipmentModule {
    uint32_t id = 0;
    ModuleSlot slot = ModuleSlot::Apparatus;
    uint32_t pathTagId = 0;
    std::string name;
    int rank = 1;
    float weight = 0.0f;
    float noise = 0.0f;
    float essenceUpkeep = 0.0f;
    float strainCost = 0.0f;
    float powerBonus = 0.0f;
    uint32_t capabilities = 0u;
    bool active = true;
};

struct LoadoutLimits {
    float maxWeight = 35.0f;
    float maxEssenceUpkeep = 100.0f;
    float maxStrain = 100.0f;
    float baseAgility = 1.0f;
    int ownerRank = 1;
};

struct LoadoutSummary {
    float totalWeight = 0.0f;
    float totalNoise = 0.0f;
    float totalEssenceUpkeep = 0.0f;
    float totalStrain = 0.0f;
    float effectiveAgility = 1.0f;
    float combatScale = 1.0f;
    uint32_t capabilities = 0u;
    bool overburdened = false;
    bool overstrained = false;
    bool essenceStarved = false;
};

class LoadoutProfile {
public:
    void setLimits(const LoadoutLimits& limits) { limits_ = limits; }
    const LoadoutLimits& limits() const { return limits_; }
    void clear() { modules_.clear(); }

    // Equip any number of gear or Gu apparatus modules (no class lock or slot cap).
    void equip(const EquipmentModule& mod) {
        for (EquipmentModule& existing : modules_) {
            if (existing.id == mod.id) {
                existing = mod;
                return;
            }
        }
        modules_.push_back(mod);
    }

    bool unequip(uint32_t moduleId) {
        const size_t before = modules_.size();
        modules_.erase(std::remove_if(modules_.begin(), modules_.end(),
                                      [moduleId](const EquipmentModule& m) {
                                          return m.id == moduleId;
                                      }),
                       modules_.end());
        return modules_.size() < before;
    }

    bool setModuleActive(uint32_t moduleId, bool active) {
        for (EquipmentModule& m : modules_) {
            if (m.id == moduleId) {
                m.active = active;
                return true;
            }
        }
        return false;
    }

    const std::vector<EquipmentModule>& modules() const { return modules_; }

    LoadoutSummary evaluate() const {
        LoadoutSummary s;
        float bonusSum = 0.0f;
        for (const EquipmentModule& m : modules_) {
            s.totalWeight += std::max(0.0f, m.weight);
            s.totalNoise += std::max(0.0f, m.noise);
            if (!m.active) continue;

            // Operating modules above ownerRank incurs steeper upkeep & aperture strain.
            const int tierGap = std::max(0, m.rank - limits_.ownerRank);
            const float gapMult = 1.0f + 0.65f * static_cast<float>(tierGap);
            s.totalEssenceUpkeep += std::max(0.0f, m.essenceUpkeep) * gapMult;
            s.totalStrain += std::max(0.0f, m.strainCost) * gapMult;
            s.capabilities |= m.capabilities;
            bonusSum += std::max(0.0f, m.powerBonus) *
                        (1.0f + 0.25f * static_cast<float>(std::max(0, m.rank - 1)));
        }

        s.overburdened = s.totalWeight > limits_.maxWeight;
        s.essenceStarved = s.totalEssenceUpkeep > limits_.maxEssenceUpkeep;
        s.overstrained = s.totalStrain > limits_.maxStrain;

        // Calibrated so starter kit (loadRatio <= 0.30) keeps exact baseline 1.0x speed.
        const float loadRatio = s.totalWeight / std::max(1.0f, limits_.maxWeight);
        float agility = limits_.baseAgility;
        if (loadRatio > 0.30f) {
            agility = limits_.baseAgility * clampf(1.0f - 0.55f * (loadRatio - 0.30f), 0.50f, 1.0f);
        }
        if (s.overburdened) agility *= 0.72f;
        if (s.overstrained) agility *= 0.80f;
        s.effectiveAgility = clampf(agility, 0.35f, 1.50f);

        s.combatScale = 1.0f + bonusSum;
        if (s.essenceStarved || s.overstrained) {
            s.combatScale *= 0.65f;
        }
        return s;
    }

    bool hasCapability(CapabilityFlag flag) const {
        return (evaluate().capabilities & static_cast<uint32_t>(flag)) != 0u;
    }

    void hashInto(SimHasher& h) const {
        h.val(limits_.ownerRank);
        h.val(limits_.maxWeight);
        h.val(limits_.maxEssenceUpkeep);
        h.val(limits_.maxStrain);
        h.val(static_cast<uint32_t>(modules_.size()));
        for (const EquipmentModule& m : modules_) {
            h.val(m.id);
            h.val(static_cast<uint32_t>(m.slot));
            h.val(m.pathTagId);
            h.val(m.rank);
            h.val(m.weight);
            h.val(m.essenceUpkeep);
            h.val(m.strainCost);
            h.val(m.powerBonus);
            h.val(m.capabilities);
            h.val(m.active ? 1 : 0);
        }
    }

private:
    LoadoutLimits limits_{};
    std::vector<EquipmentModule> modules_;
};

// Starter kit preserving exact baseline combat & movement (weight=6.0, agi=1.0, scale=1.0).
inline void equipStarterCultivatorLoadout(LoadoutProfile& lp) {
    lp.clear();

    EquipmentModule sabre;
    sabre.id = 1u;
    sabre.slot = ModuleSlot::Weapon;
    sabre.pathTagId = pathTag("blade");
    sabre.name = "Crescent Sabre";
    sabre.rank = 1;
    sabre.weight = 3.5f;
    sabre.noise = 0.4f;
    sabre.essenceUpkeep = 0.0f;
    sabre.strainCost = 0.0f;
    sabre.powerBonus = 0.0f;
    sabre.capabilities = static_cast<uint32_t>(CapabilityFlag::Melee);
    sabre.active = true;
    lp.equip(sabre);

    EquipmentModule robe;
    robe.id = 2u;
    robe.slot = ModuleSlot::Armor;
    robe.pathTagId = pathTag("linen");
    robe.name = "Linen Robe";
    robe.rank = 1;
    robe.weight = 2.5f;
    robe.noise = 0.2f;
    robe.essenceUpkeep = 0.0f;
    robe.strainCost = 0.0f;
    robe.powerBonus = 0.0f;
    robe.capabilities = static_cast<uint32_t>(CapabilityFlag::None);
    robe.active = true;
    lp.equip(robe);

    EquipmentModule moonGu;
    moonGu.id = 3u;
    moonGu.slot = ModuleSlot::Apparatus;
    moonGu.pathTagId = pathTag("moon");
    moonGu.name = "Moonlight Gu";
    moonGu.rank = 1;
    moonGu.weight = 0.0f;
    moonGu.noise = 0.1f;
    moonGu.essenceUpkeep = 18.0f;
    moonGu.strainCost = 15.0f;
    moonGu.powerBonus = 0.0f;
    moonGu.capabilities = static_cast<uint32_t>(CapabilityFlag::Arcane);
    moonGu.active = true;
    lp.equip(moonGu);
}

// --- Qualitative Rank 1-5 Perception Gulf -----------------------------------

struct TierPerception {
    int rankDelta = 0;                 // subjectRank - observerRank
    float telegraphClarity = 1.0f;     // 1.0 = clear; drops toward 0.15 vs far higher rank
    float auraPressure = 0.0f;         // 0..1 oppressive dread pressure felt from below
    float damageToSubjectScale = 1.0f; // mitigation ratio applied when observer strikes subject
    float damageFromSubjectScale = 1.0f; // amplification when higher-rank subject strikes observer
    float upsetChance = 0.5f;          // situational upset potential (prep/ambush/parry/counter)
};

inline TierPerception resolveTierPerception(int observerRank, int subjectRank,
                                            float situationalAdvantage = 0.0f) {
    TierPerception p;
    p.rankDelta = subjectRank - observerRank;
    const float adv = clampf(situationalAdvantage, -1.0f, 1.5f);

    if (p.rankDelta <= 0) {
        p.telegraphClarity = 1.0f;
        p.auraPressure = 0.0f;
        p.damageToSubjectScale = (p.rankDelta == 0)
                                     ? 1.0f
                                     : std::min(2.2f, std::pow(1.35f, static_cast<float>(-p.rankDelta)));
        p.damageFromSubjectScale = 1.0f;
        p.upsetChance =
            clampf(0.65f + 0.18f * static_cast<float>(-p.rankDelta) + 0.20f * adv, 0.15f, 0.98f);
        return p;
    }

    const float gap = static_cast<float>(p.rankDelta);
    p.telegraphClarity = clampf(1.0f - 0.36f * gap + 0.12f * std::max(0.0f, adv), 0.15f, 1.0f);
    p.auraPressure = clamp01(0.38f * gap - 0.10f * std::max(0.0f, adv));
    p.damageToSubjectScale =
        clampf((1.0f + 0.45f * std::max(0.0f, adv)) / std::pow(1.85f, gap), 0.08f, 1.0f);
    p.damageFromSubjectScale = 1.0f + 0.55f * gap;
    p.upsetChance = clampf(std::exp(-1.15f * gap) + 0.24f * adv * std::exp(-0.35f * gap), 0.02f, 0.90f);
    return p;
}

}  // namespace re
