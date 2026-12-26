#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

#include "GameplayTypes.hpp"

// Realm ladder. The exact progression rules live in future gameplay systems;
// this enum is the shared vocabulary for data, UI, and save files.
enum class RealmId : std::uint8_t {
    Mortal = 0,
    QiCondensation,
    FoundationEstablishment,
    CoreFormation,
    NascentSoul,
    SpiritSevering,
    VoidRefinement,
    ImmortalAscension,
    Count
};

inline constexpr std::size_t kRealmCount = static_cast<std::size_t>(RealmId::Count);

enum class RealmStage : std::uint8_t {
    Uninitiated = 0,
    Early,
    Middle,
    Late,
    Peak,
    Count
};

enum class BottleneckState : std::uint8_t {
    None = 0,
    Minor,
    Major,
    Sealed,
    Count
};

struct RealmDefinition {
    RealmId id = RealmId::Mortal;
    const char* name = "";
    const char* description = "";
    int stageCount = 0;
};

const RealmDefinition& GetRealmDefinition(RealmId realm);
const char* RealmStageName(RealmStage stage);
const char* BottleneckStateName(BottleneckState state);

// Total order over the realm/stage ladder for progression queries. The realm
// dominates, then the stage, so the rank is strictly monotonic across the full
// RealmId x RealmStage space. It deliberately ignores per-realm stage counts:
// a comparison never needs the realm table.
int CultivationRank(RealmId realm, RealmStage stage);

// True when (realm, stage) is at or beyond the required ladder position.
bool HasReachedCultivation(RealmId realm, RealmStage stage,
                          RealmId requiredRealm, RealmStage requiredStage);

// A character's active cultivation method. Gameplay systems will later resolve
// effects; the context only records identity and provenance.
struct CultivationMethod {
    std::string id;
    std::string name;
    int grade = 0;
    ElementId element = ElementId::Neutral;
};

// Progression state for one character. Percentages are normalized to 0..1 so
// UI can present them without knowing gameplay formulas.
struct CultivationState {
    RealmId realm = RealmId::Mortal;
    RealmStage stage = RealmStage::Uninitiated;
    float experience = 0.0f;
    float breakthroughProgress = 0.0f;
    float qiCapacity = 0.0f;
    float qiRecovery = 0.0f;
    float foundationQuality = 0.0f;
    float breakthroughChance = 0.0f;
    BottleneckState bottleneck = BottleneckState::None;
    CultivationMethod method{};
};

enum class DantianLocation : std::uint8_t {
    Lower = 0,
    Middle,
    Upper,
    Count
};

const char* DantianLocationName(DantianLocation location);

struct DantianState {
    DantianLocation location = DantianLocation::Lower;
    float capacity = 0.0f;
    float fill = 0.0f;
    float purity = 0.0f;
    int grade = 0;
};

// Twelve primary meridians plus the eight extraordinary vessels. Openness is a
// normalized 0..1 value; gameplay decides what it means.
enum class MeridianId : std::uint8_t {
    Lung = 0,
    LargeIntestine,
    Stomach,
    Spleen,
    Heart,
    SmallIntestine,
    Bladder,
    Kidney,
    Pericardium,
    TripleBurner,
    Gallbladder,
    Liver,
    GoverningVessel,
    ConceptionVessel,
    PenetratingVessel,
    GirdlingVessel,
    YangLinkingVessel,
    YinLinkingVessel,
    YangHeelVessel,
    YinHeelVessel,
    Count
};

inline constexpr std::size_t kMeridianCount = static_cast<std::size_t>(MeridianId::Count);

const char* MeridianName(MeridianId meridian);

struct MeridianChannel {
    float openness = 0.0f;
    bool opened = false;
};

struct MeridianSystem {
    std::array<MeridianChannel, kMeridianCount> channels{};

    int OpenedCount() const
    {
        int count = 0;
        for (const MeridianChannel& channel : channels) {
            if (channel.opened) {
                ++count;
            }
        }
        return count;
    }

    float AverageOpenness() const
    {
        float total = 0.0f;
        for (const MeridianChannel& channel : channels) {
            total += channel.openness;
        }
        return total / static_cast<float>(kMeridianCount);
    }
};
