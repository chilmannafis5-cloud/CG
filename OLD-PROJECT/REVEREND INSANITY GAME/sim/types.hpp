#pragma once
// Stable identifiers and enums shared across the simulation core.
// Phase 1 keeps these intentionally small.

#include <cstdint>
#include <string>

namespace ins {

using RegionId = uint32_t;
using NpcId = uint32_t;
using BuildingId = uint32_t;

constexpr uint32_t kInvalidId = 0xFFFFFFFFu;

enum ResourceKind : int {
    ResWood = 0,
    ResFood = 1,
    ResStone = 2,
    ResGold = 3,
    ResCount = 4,
};

enum Job : int {
    JobNone = 0,
    JobWoodcutter,
    JobFarmer,
    JobQuarryman,
    JobCarpenter,
    JobMerchant,
    JobGuard,
    JobElder,
    JobVillager,
    JobCount,
};

inline const char* resourceName(int r) {
    switch (r) {
        case ResWood: return "wood";
        case ResFood: return "food";
        case ResStone: return "stone";
        case ResGold: return "gold";
        default: return "?";
    }
}

inline int resourceFromName(const std::string& s) {
    if (s == "wood") return ResWood;
    if (s == "food") return ResFood;
    if (s == "stone") return ResStone;
    if (s == "gold") return ResGold;
    return -1;
}

inline const char* jobName(Job j) {
    switch (j) {
        case JobWoodcutter: return "woodcutter";
        case JobFarmer: return "farmer";
        case JobQuarryman: return "quarryman";
        case JobCarpenter: return "carpenter";
        case JobMerchant: return "merchant";
        case JobGuard: return "guard";
        case JobElder: return "elder";
        case JobVillager: return "villager";
        default: return "none";
    }
}

} // namespace ins
