#include "CultivationContext.hpp"

#include <array>

namespace {

constexpr std::array<RealmDefinition, kRealmCount> kRealmDefinitions{{
    {RealmId::Mortal, "Mortal",
     "Unrefined body and spirit. The starting state of all living beings.", 1},
    {RealmId::QiCondensation, "Qi Condensation",
     "The first drawing of ambient qi into the meridians and dantian.", 4},
    {RealmId::FoundationEstablishment, "Foundation Establishment",
     "A stable cultivation base is laid. Qi is compressed into a durable core.", 4},
    {RealmId::CoreFormation, "Core Formation",
     "A golden core condenses. Qi becomes dense, self-sustaining essence.", 4},
    {RealmId::NascentSoul, "Nascent Soul",
     "A soul embryo forms inside the core and can perceive beyond the body.", 4},
    {RealmId::SpiritSevering, "Spirit Severing",
     "The cultivator severs mortal attachments to refine the spirit.", 4},
    {RealmId::VoidRefinement, "Void Refinement",
     "The spirit harmonizes with emptiness and spatial law.", 4},
    {RealmId::ImmortalAscension, "Immortal Ascension",
     "The mortal shell is transcended. The final known realm.", 4},
}};

} // namespace

const RealmDefinition& GetRealmDefinition(RealmId realm)
{
    const std::size_t index = static_cast<std::size_t>(realm);
    if (index >= kRealmDefinitions.size()) {
        return kRealmDefinitions[0];
    }
    return kRealmDefinitions[index];
}

int CultivationRank(RealmId realm, RealmStage stage)
{
    return static_cast<int>(realm) * static_cast<int>(RealmStage::Count)
        + static_cast<int>(stage);
}

bool HasReachedCultivation(RealmId realm, RealmStage stage,
                          RealmId requiredRealm, RealmStage requiredStage)
{
    return CultivationRank(realm, stage) >= CultivationRank(requiredRealm, requiredStage);
}

const char* RealmStageName(RealmStage stage)
{
    switch (stage) {
    case RealmStage::Uninitiated:
        return "Uninitiated";
    case RealmStage::Early:
        return "Early";
    case RealmStage::Middle:
        return "Middle";
    case RealmStage::Late:
        return "Late";
    case RealmStage::Peak:
        return "Peak";
    case RealmStage::Count:
        break;
    }
    return "Unknown";
}

const char* BottleneckStateName(BottleneckState state)
{
    switch (state) {
    case BottleneckState::None:
        return "None";
    case BottleneckState::Minor:
        return "Minor";
    case BottleneckState::Major:
        return "Major";
    case BottleneckState::Sealed:
        return "Sealed";
    case BottleneckState::Count:
        break;
    }
    return "Unknown";
}

const char* DantianLocationName(DantianLocation location)
{
    switch (location) {
    case DantianLocation::Lower:
        return "Lower Dantian";
    case DantianLocation::Middle:
        return "Middle Dantian";
    case DantianLocation::Upper:
        return "Upper Dantian";
    case DantianLocation::Count:
        break;
    }
    return "Unknown";
}

const char* MeridianName(MeridianId meridian)
{
    switch (meridian) {
    case MeridianId::Lung:
        return "Lung Meridian";
    case MeridianId::LargeIntestine:
        return "Large Intestine Meridian";
    case MeridianId::Stomach:
        return "Stomach Meridian";
    case MeridianId::Spleen:
        return "Spleen Meridian";
    case MeridianId::Heart:
        return "Heart Meridian";
    case MeridianId::SmallIntestine:
        return "Small Intestine Meridian";
    case MeridianId::Bladder:
        return "Bladder Meridian";
    case MeridianId::Kidney:
        return "Kidney Meridian";
    case MeridianId::Pericardium:
        return "Pericardium Meridian";
    case MeridianId::TripleBurner:
        return "Triple Burner Meridian";
    case MeridianId::Gallbladder:
        return "Gallbladder Meridian";
    case MeridianId::Liver:
        return "Liver Meridian";
    case MeridianId::GoverningVessel:
        return "Governing Vessel";
    case MeridianId::ConceptionVessel:
        return "Conception Vessel";
    case MeridianId::PenetratingVessel:
        return "Penetrating Vessel";
    case MeridianId::GirdlingVessel:
        return "Girdling Vessel";
    case MeridianId::YangLinkingVessel:
        return "Yang Linking Vessel";
    case MeridianId::YinLinkingVessel:
        return "Yin Linking Vessel";
    case MeridianId::YangHeelVessel:
        return "Yang Heel Vessel";
    case MeridianId::YinHeelVessel:
        return "Yin Heel Vessel";
    case MeridianId::Count:
        break;
    }
    return "Unknown";
}
