#pragma once
// Structured Gu Yue Village town-layout registries (single source of truth).
// Cleanly separates:
//   1. Roads & Plazas  (MainAvenue, DistrictRoad, Alley, NarrowLane)
//   2. Buildings       (LargeHall, MediumHouse, SmallStructure + semantic roles)
//   3. Foliage         (LargeTree, MediumTree, SmallTree, BambooGrove)
//   4. Fixtures        (Lantern curbs, TrainingPosts, Decorative Rocks)
//
// Pure data header — zero camera, UI, or renderer dependencies.

#include <cmath>
#include <cstdint>
#include <vector>

#include "world/proof_slice.hpp"
#include "world/world.hpp"

namespace re {

enum class RoadTier : uint8_t {
    MainAvenue = 0,
    DistrictRoad,
    Alley,
    NarrowLane,
};

struct RoadSegment {
    RoadTier tier = RoadTier::MainAvenue;
    float minX = 0.0f;
    float maxX = 0.0f;
    float minZ = 0.0f;
    float maxZ = 0.0f;
    float y = 0.0f;
    bool isPlaza = false;
};

enum class BuildingTier : uint8_t {
    LargeHall = 0,
    MediumHouse,
    SmallStructure,
};

struct BuildingLot {
    BuildingTier tier = BuildingTier::MediumHouse;
    PropKind kind = PropKind::House;
    BuildingRole role = BuildingRole::Home;
    double x = 0.0;
    double z = 0.0;
    float w = 4.6f;
    float d = 3.8f;
    float wallH = 2.1f;
    float roofH = 1.6f;
    uint8_t style = 0;
    uint32_t seed = 0;
};

enum class FoliageTier : uint8_t {
    LargeTree = 0,
    MediumTree,
    SmallTree,
    BambooGrove,
};

struct FoliageSpot {
    FoliageTier tier = FoliageTier::MediumTree;
    PropKind kind = PropKind::Broadleaf;
    double x = 0.0;
    double z = 0.0;
    float size = 1.0f;
    uint32_t seed = 0;
};

struct FixtureSpot {
    double x = 0.0;
    double z = 0.0;
    float size = 1.0f;
    uint32_t seed = 0;
};

inline const std::vector<RoadSegment>& villageRoads() {
    static const std::vector<RoadSegment> kRoads = {
        // --- MainAvenue (8 m spine connecting South Gate -> North Gate) -----
        {RoadTier::MainAvenue, -4.0f,  4.0f,   44.5f, 134.0f, -8.0f, false},  // Lower avenue
        {RoadTier::MainAvenue, -4.0f,  4.0f,  -30.5f,  30.5f,  0.0f, false},  // Mid avenue
        {RoadTier::MainAvenue, -4.0f,  4.0f, -112.0f, -44.5f,  8.0f, false},  // Upper avenue

        // --- DistrictRoad (5-6 m cross streets) & public Plazas -------------
        {RoadTier::DistrictRoad, -36.0f,  36.0f, -57.0f, -51.0f,  8.0f, false},  // Upper cross
        {RoadTier::DistrictRoad,  -9.5f,  -4.0f,   9.0f,  14.0f,  0.0f, false},  // Market E approach
        {RoadTier::DistrictRoad, -29.0f, -22.5f,   9.0f,  14.0f,  0.0f, false},  // Market W exit
        {RoadTier::DistrictRoad, -22.5f,  -9.5f,   7.8f,  17.6f,  0.0f, true},   // Market Square Plaza
        {RoadTier::DistrictRoad,   4.0f,  12.0f,  -9.5f,  -4.5f,  0.0f, false},  // Altar W approach
        {RoadTier::DistrictRoad,  19.0f,  26.0f,  -9.5f,  -4.5f,  0.0f, false},  // Altar E tail
        {RoadTier::DistrictRoad,  12.0f,  19.0f, -10.5f,  -3.5f,  0.0f, true},   // Altar Plaza
        {RoadTier::DistrictRoad, -48.0f,  48.0f,  60.0f,  66.0f, -8.0f, false},  // Lower cross

        // --- Alley (3.0-3.2 m residential lanes & ProofHall apron) ----------
        {RoadTier::Alley, -28.0f, -4.0f, -12.0f,  -8.8f,  0.0f, false},  // Academy lane
        {RoadTier::Alley,   4.0f, 28.0f,  12.0f,  15.2f,  0.0f, false},  // East south alley
        {RoadTier::Alley, -26.0f, 26.0f, -19.2f, -16.0f,  0.0f, false},  // Mid north alley
        {RoadTier::Alley, -26.0f, 26.0f,  22.6f,  25.8f,  0.0f, false},  // Mid south alley
        {RoadTier::Alley,  -7.4f, -4.0f,  95.8f, 100.2f, -8.0f, false},  // ProofHall doorway apron

        // --- NarrowLane (1.8 m secondary footpaths & training yard) ---------
        {RoadTier::NarrowLane, -30.0f, -19.0f, -66.9f, -65.1f, 8.0f, false},  // Shrine footpath
        {RoadTier::NarrowLane,   4.0f,  24.0f,   2.8f,   4.6f, 0.0f, false},  // East connector
        {RoadTier::NarrowLane,  -4.0f,   4.0f,  -1.5f,   4.5f, 0.0f, true},   // Training yard plaza
    };
    return kRoads;
}

inline bool rectOverlapsRoad(double minX, double maxX, double minZ, double maxZ,
                             bool majorOnly, double pad = 0.0) {
    for (const RoadSegment& r : villageRoads()) {
        if (r.isPlaza) continue;
        if (majorOnly && r.tier != RoadTier::MainAvenue && r.tier != RoadTier::DistrictRoad) {
            continue;
        }
        if (maxX > static_cast<double>(r.minX) - pad &&
            minX < static_cast<double>(r.maxX) + pad &&
            maxZ > static_cast<double>(r.minZ) - pad &&
            minZ < static_cast<double>(r.maxZ) + pad) {
            return true;
        }
    }
    return false;
}

inline bool onMajorRoad(double x, double z, double pad = 0.0) {
    return rectOverlapsRoad(x, x, z, z, true, pad);
}

inline bool onAnyRoad(double x, double z, double pad = 0.0) {
    return rectOverlapsRoad(x, x, z, z, false, pad);
}

inline const std::vector<BuildingLot>& villageBuildingLots() {
    static const std::vector<BuildingLot> kBuildings = {
        // =====================================================================
        // 1. LARGE HALLS (civic authority, academy, inn, physical proof hall)
        // =====================================================================
        {BuildingTier::LargeHall, PropKind::Hall, BuildingRole::Pavilion,
         -14.5, -62.0, 9.0f, 7.0f, 3.5f, 3.1f, 1, 101},
        {BuildingTier::LargeHall, PropKind::Hall, BuildingRole::Academy,
         -11.0,  -4.8, 7.4f, 5.0f, 2.65f, 2.35f, 1, 102},
        {BuildingTier::LargeHall, PropKind::Hall, BuildingRole::Inn,
          19.5,   8.2, 6.0f, 4.6f, 2.4f, 1.9f, 0, 110},
        {BuildingTier::LargeHall, PropKind::ProofHall, BuildingRole::Tavern,
         kProofHall.center.x, kProofHall.center.z,
         static_cast<float>(kProofHall.outerW), static_cast<float>(kProofHall.outerD),
         kProofHall.ceilingH, kProofHall.ridgeH - kProofHall.ceilingH, 3, 715},

        // =====================================================================
        // 2. MEDIUM HOUSES (aligned orthogonal blocks with clean setbacks)
        // =====================================================================
        // Upper terrace: clan retainers lining South side of Upper Cross Street.
        {BuildingTier::MediumHouse, PropKind::House, BuildingRole::Home,
         -28.0, -46.5, 5.0f, 4.0f, 2.15f, 1.65f, 2, 700},
        {BuildingTier::MediumHouse, PropKind::House, BuildingRole::Home,
          -9.0, -46.5, 4.6f, 3.8f, 2.10f, 1.60f, 0, 701},
        {BuildingTier::MediumHouse, PropKind::House, BuildingRole::Home,
          11.0, -46.5, 5.2f, 4.2f, 2.20f, 1.70f, 2, 702},
        {BuildingTier::MediumHouse, PropKind::House, BuildingRole::Home,
          27.0, -46.5, 4.4f, 3.6f, 2.05f, 1.55f, 0, 703},

        // Mid West quarter (Academy, Market Square, Granary, Housing rows).
        {BuildingTier::MediumHouse, PropKind::House, BuildingRole::Home,
         -19.0,  -4.8, 4.4f, 3.6f, 2.05f, 1.55f, 0, 105},  // academy hostel
        {BuildingTier::MediumHouse, PropKind::House, BuildingRole::TeaHouse,
         -10.5,   4.0, 4.2f, 3.6f, 2.10f, 1.55f, 2, 106},  // tea house
        {BuildingTier::MediumHouse, PropKind::House, BuildingRole::Tavern,
         -26.5,  16.4, 5.0f, 4.0f, 2.20f, 1.75f, 3, 107},  // green bamboo wine
        {BuildingTier::MediumHouse, PropKind::House, BuildingRole::Granary,
         -18.0,  20.1, 4.8f, 3.6f, 2.15f, 1.65f, 0, 108},  // granary
        {BuildingTier::MediumHouse, PropKind::House, BuildingRole::Home,
          -8.5,  20.1, 4.4f, 3.6f, 2.05f, 1.55f, 2, 109},
        {BuildingTier::MediumHouse, PropKind::House, BuildingRole::Home,
          -9.0,  29.0, 5.0f, 4.0f, 2.20f, 1.70f, 2, 114},
        {BuildingTier::MediumHouse, PropKind::House, BuildingRole::Home,
         -18.0, -23.5, 5.4f, 4.4f, 2.25f, 1.75f, 3, 121},
        {BuildingTier::MediumHouse, PropKind::House, BuildingRole::Home,
         -26.5,  -4.8, 4.4f, 3.6f, 2.05f, 1.55f, 0, 124},
        {BuildingTier::MediumHouse, PropKind::House, BuildingRole::Home,
          -8.5, -23.5, 5.0f, 4.0f, 2.15f, 1.65f, 2, 125},

        // Mid East quarter (Altar flanking rows, Inn block, South row).
        {BuildingTier::MediumHouse, PropKind::House, BuildingRole::Home,
           9.5,   8.2, 5.0f, 4.0f, 2.15f, 1.70f, 0, 111},
        {BuildingTier::MediumHouse, PropKind::House, BuildingRole::Home,
           9.5,  19.0, 4.8f, 3.8f, 2.10f, 1.60f, 2, 112},
        {BuildingTier::MediumHouse, PropKind::House, BuildingRole::Tavern,
          19.5,  19.0, 4.6f, 3.7f, 2.10f, 1.60f, 3, 113},
        {BuildingTier::MediumHouse, PropKind::House, BuildingRole::Home,
           9.5, -13.0, 4.6f, 3.6f, 2.10f, 1.65f, 0, 116},
        {BuildingTier::MediumHouse, PropKind::House, BuildingRole::Home,
          15.5,   0.0, 4.4f, 3.4f, 2.05f, 1.55f, 2, 117},
        {BuildingTier::MediumHouse, PropKind::House, BuildingRole::Home,
          22.5,   0.0, 4.2f, 3.2f, 2.00f, 1.50f, 0, 118},
        {BuildingTier::MediumHouse, PropKind::House, BuildingRole::Home,
          19.5, -13.0, 4.8f, 3.6f, 2.10f, 1.60f, 2, 119},
        {BuildingTier::MediumHouse, PropKind::House, BuildingRole::Home,
           9.5, -23.5, 4.4f, 3.6f, 2.05f, 1.55f, 0, 120},
        {BuildingTier::MediumHouse, PropKind::House, BuildingRole::Home,
          19.5, -23.5, 4.6f, 3.8f, 2.10f, 1.65f, 0, 122},
        {BuildingTier::MediumHouse, PropKind::House, BuildingRole::Home,
          28.5,   8.2, 4.6f, 3.8f, 2.10f, 1.60f, 2, 123},

        // Lower terrace: dormitories cleanly flanking Lower Cross Street.
        {BuildingTier::MediumHouse, PropKind::House, BuildingRole::Home,
         -38.0,  54.5, 5.0f, 4.0f, 2.15f, 1.65f, 0, 705},
        {BuildingTier::MediumHouse, PropKind::House, BuildingRole::Home,
         -22.0,  54.5, 4.6f, 3.8f, 2.10f, 1.60f, 2, 706},
        {BuildingTier::MediumHouse, PropKind::House, BuildingRole::Home,
         -11.0,  72.5, 5.0f, 4.0f, 2.15f, 1.65f, 0, 707},
        {BuildingTier::MediumHouse, PropKind::House, BuildingRole::Home,
          12.0,  72.5, 4.4f, 3.6f, 2.05f, 1.55f, 2, 708},
        {BuildingTier::MediumHouse, PropKind::House, BuildingRole::Home,
          26.0,  54.5, 5.0f, 4.0f, 2.15f, 1.65f, 0, 709},
        {BuildingTier::MediumHouse, PropKind::House, BuildingRole::Home,
          40.0,  54.5, 4.4f, 3.6f, 2.05f, 1.55f, 2, 710},

        // =====================================================================
        // 3. SMALL STRUCTURES (altar, shrine, watchtowers, well, market stalls)
        // =====================================================================
        {BuildingTier::SmallStructure, PropKind::Altar, BuildingRole::Altar,
         ALTAR_X, ALTAR_Z, 2.2f, 2.2f, 2.2f, 1.0f, 0, 0xA17A2},
        {BuildingTier::SmallStructure, PropKind::Hall, BuildingRole::Shrine,
         -32.0, -66.0, 3.8f, 3.2f, 1.9f, 1.5f, 2, 103},
        {BuildingTier::SmallStructure, PropKind::Tower, BuildingRole::GuardPost,
          -6.2, -13.8, 2.6f, 2.6f, 6.0f, 1.6f, 3, 104},
        {BuildingTier::SmallStructure, PropKind::Tower, BuildingRole::GuardPost,
          26.8,  19.0, 2.4f, 2.4f, 5.2f, 1.4f, 3, 115},
        {BuildingTier::SmallStructure, PropKind::Tower, BuildingRole::GuardPost,
         -10.0, -90.0, 2.4f, 2.4f, 5.2f, 1.4f, 3, 704},
        {BuildingTier::SmallStructure, PropKind::Well, BuildingRole::Well,
         -16.0,  11.8, 1.0f, 1.0f, 1.0f, 1.0f, 0, 600},

        // Mid Market Square stalls framing the well (leaving merchant spot -19.2, 11.2 open).
        {BuildingTier::SmallStructure, PropKind::Stall, BuildingRole::MarketStall,
         -20.4,   9.6, 1.0f, 1.0f, 1.0f, 1.0f, 0, 610},
        {BuildingTier::SmallStructure, PropKind::Stall, BuildingRole::MarketStall,
         -20.4,  14.8, 1.0f, 1.0f, 1.0f, 1.0f, 0, 611},
        {BuildingTier::SmallStructure, PropKind::Stall, BuildingRole::MarketStall,
         -16.0,  16.4, 1.0f, 1.0f, 1.0f, 1.0f, 0, 612},
        {BuildingTier::SmallStructure, PropKind::Stall, BuildingRole::MarketStall,
         -11.6,  14.8, 1.0f, 1.0f, 1.0f, 1.0f, 0, 613},
        {BuildingTier::SmallStructure, PropKind::Stall, BuildingRole::MarketStall,
         -11.6,   9.6, 1.0f, 1.0f, 1.0f, 1.0f, 0, 614},
        {BuildingTier::SmallStructure, PropKind::Stall, BuildingRole::MarketStall,
         -16.0,   8.8, 1.0f, 1.0f, 1.0f, 1.0f, 0, 615},

        // Lower Market Row stalls neatly lining South edge of Lower Cross Street.
        {BuildingTier::SmallStructure, PropKind::Stall, BuildingRole::MarketStall,
         -34.0,  68.2, 1.0f, 1.0f, 1.0f, 1.0f, 0, 711},
        {BuildingTier::SmallStructure, PropKind::Stall, BuildingRole::MarketStall,
         -24.0,  68.2, 1.0f, 1.0f, 1.0f, 1.0f, 0, 712},
        {BuildingTier::SmallStructure, PropKind::Stall, BuildingRole::MarketStall,
          24.0,  68.2, 1.0f, 1.0f, 1.0f, 1.0f, 0, 713},
        {BuildingTier::SmallStructure, PropKind::Stall, BuildingRole::MarketStall,
          34.0,  68.2, 1.0f, 1.0f, 1.0f, 1.0f, 0, 714},
    };
    return kBuildings;
}

inline const std::vector<FoliageSpot>& villageFoliage() {
    static const std::vector<FoliageSpot> kFoliage = {
        // Large accent trees framing courtyard edges, shrine & outer gardens (ZERO on roads).
        {FoliageTier::LargeTree, PropKind::Conifer,   -24.5, -23.5, 1.25f, 400},
        {FoliageTier::LargeTree, PropKind::Broadleaf,  25.5, -23.5, 1.22f, 401},
        {FoliageTier::LargeTree, PropKind::Conifer,   -25.5,  29.0, 1.20f, 402},
        {FoliageTier::LargeTree, PropKind::Broadleaf,  25.5,  29.0, 1.24f, 403},
        {FoliageTier::LargeTree, PropKind::Conifer,   -38.0, -64.0, 1.26f, 404},
        {FoliageTier::LargeTree, PropKind::Conifer,     7.2, -64.0, 1.22f, 405},

        // Medium courtyard trees tucked cleanly between building rows.
        {FoliageTier::MediumTree, PropKind::Broadleaf, -15.5, -13.8, 1.12f, 406},
        {FoliageTier::MediumTree, PropKind::Broadleaf,  26.0, -13.0, 1.14f, 407},
        {FoliageTier::MediumTree, PropKind::Conifer,    28.0,   0.0, 1.10f, 408},
        {FoliageTier::MediumTree, PropKind::Broadleaf, -31.5,   4.0, 1.14f, 409},
        {FoliageTier::MediumTree, PropKind::Conifer,   -32.0,  20.0, 1.12f, 410},
        {FoliageTier::MediumTree, PropKind::Broadleaf,  15.0,  29.0, 1.14f, 411},
        {FoliageTier::MediumTree, PropKind::Conifer,   -18.5,  29.0, 1.10f, 412},
        {FoliageTier::MediumTree, PropKind::Broadleaf,  34.0,  18.5, 1.12f, 413},
        {FoliageTier::MediumTree, PropKind::Conifer,    34.0,   8.0, 1.10f, 414},
        {FoliageTier::MediumTree, PropKind::Broadleaf, -34.0,  -4.8, 1.12f, 415},

        // Small garden pines flanking terrace approaches & side lanes.
        {FoliageTier::SmallTree, PropKind::Conifer,   -16.5,   4.0, 0.92f, 416},
        {FoliageTier::SmallTree, PropKind::Conifer,    14.5, -13.0, 0.90f, 417},
        {FoliageTier::SmallTree, PropKind::Broadleaf,  -5.5,  29.0, 0.92f, 418},
        {FoliageTier::SmallTree, PropKind::Conifer,    -6.5, -28.0, 0.94f, 419},
        {FoliageTier::SmallTree, PropKind::Conifer,    14.5, -28.0, 0.94f, 420},
        {FoliageTier::SmallTree, PropKind::Broadleaf, -24.0,  74.5, 0.96f, 421},
        {FoliageTier::SmallTree, PropKind::Conifer,    24.0,  74.5, 0.96f, 422},

        // Bamboo groves lining wet courtyard fringes & Spirit Gu Altar back edge.
        {FoliageTier::BambooGrove, PropKind::Bamboo,  -29.0,  21.0, 1.08f, 423},
        {FoliageTier::BambooGrove, PropKind::Bamboo,  -29.5,  -1.5, 1.04f, 424},
        {FoliageTier::BambooGrove, PropKind::Bamboo,   21.5, -14.2, 1.02f, 425},
        {FoliageTier::BambooGrove, PropKind::Bamboo,   26.5, -11.5, 1.06f, 426},
        {FoliageTier::BambooGrove, PropKind::Bamboo,   29.0,  14.2, 1.04f, 427},
        {FoliageTier::BambooGrove, PropKind::Bamboo,  -24.0, -14.0, 1.05f, 428},
        {FoliageTier::BambooGrove, PropKind::Bamboo,   14.5,  19.0, 1.02f, 429},
        {FoliageTier::BambooGrove, PropKind::Bamboo,  -13.5,  20.1, 1.00f, 430},
    };
    return kFoliage;
}

inline const std::vector<FixtureSpot>& villageLanterns() {
    static const std::vector<FixtureSpot> kLanterns = {
        // Flanking MainAvenue curbs.
        {-4.8,  -2.2, 1.0f, 200}, { 4.8,  -2.2, 1.0f, 201},
        {-4.8,   5.4, 1.0f, 202}, { 4.8,   5.4, 1.0f, 203},
        {-4.8, -14.5, 1.0f, 204}, { 4.8, -14.5, 1.0f, 205},
        {-4.8,  20.0, 1.0f, 206}, { 4.8,  20.0, 1.0f, 207},
        // Spirit Gu Altar corners.
        {12.6,  -4.2, 1.0f, 208}, {18.4,  -9.8, 1.0f, 209},
        // Market Square plaza perimeter.
        {-9.2,   8.0, 1.0f, 210}, {-22.6,  8.0, 1.0f, 211},
        {-22.6, 17.2, 1.0f, 212}, {-9.2,  17.2, 1.0f, 213},
        // Side lane & Inn thresholds.
        {-16.5, -8.2, 1.0f, 214}, {15.8,   5.2, 1.0f, 215},
        {16.5,  11.6, 1.0f, 216}, {-11.8, -57.6, 1.0f, 217},
    };
    return kLanterns;
}

inline const std::vector<FixtureSpot>& villageTrainingPosts() {
    static const std::vector<FixtureSpot> kPosts = {
        // Neat flanking west & east rows clear of MainAvenue [-4, 4] and stone (5.4, 4.1).
        {-5.4, -1.6, 1.0f, 300}, {-5.4,  0.0, 1.0f, 301},
        {-5.4,  1.6, 1.0f, 302}, {-5.4,  3.2, 1.0f, 303},
        {-6.8, -1.6, 1.0f, 304}, {-6.8,  0.0, 1.0f, 305},
        { 6.8, -1.6, 1.0f, 306}, { 6.8,  0.0, 1.0f, 307},
        { 6.8,  1.6, 1.0f, 308}, { 6.8,  3.2, 1.0f, 309},
        { 8.2,  0.0, 1.0f, 310},
    };
    return kPosts;
}

inline const std::vector<FixtureSpot>& villageRocks() {
    static const std::vector<FixtureSpot> kRocks = {
        // Outer garden/cliff accent boulders (strictly off every road).
        {-23.5,  -1.8, 0.85f, 500}, { 28.0,   4.8, 0.92f, 501},
        { 29.5,  11.5, 0.88f, 502}, {-29.0, -14.2, 0.95f, 503},
        { 29.5, -18.5, 0.90f, 504}, {-29.0,  26.8, 0.86f, 505},
        { 29.0,  26.8, 0.92f, 506}, {-12.5, -28.0, 0.84f, 507},
        {  9.0, -28.0, 0.90f, 508},
    };
    return kRocks;
}

}  // namespace re
