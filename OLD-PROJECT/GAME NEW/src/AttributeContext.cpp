#include "AttributeContext.hpp"

#include <array>

namespace {

constexpr std::array<AttributeDefinition, kAttributeCount> kAttributeDefinitions{{
    {AttributeId::Health, "Health", "HP",
     "Maximum life force and physical integrity.", AttributeCategory::Resource, 100.0f},
    {AttributeId::Qi, "Qi", "QI",
     "Maximum refined spiritual energy the body can hold.", AttributeCategory::Resource, 100.0f},
    {AttributeId::Stamina, "Stamina", "STA",
     "Maximum physical endurance available for exertion.", AttributeCategory::Resource, 100.0f},
    {AttributeId::Strength, "Strength", "STR",
     "Raw muscular power and force generation.", AttributeCategory::Physical, 10.0f},
    {AttributeId::Agility, "Agility", "AGI",
     "Whole-body quickness and coordination.", AttributeCategory::Physical, 10.0f},
    {AttributeId::Dexterity, "Dexterity", "DEX",
     "Precision, fine control, and weapon handling.", AttributeCategory::Physical, 10.0f},
    {AttributeId::Vitality, "Vitality", "VIT",
     "Constitution, resilience, and recovery capacity.", AttributeCategory::Physical, 10.0f},
    {AttributeId::Perception, "Perception", "PER",
     "Awareness of threats, details, and hidden things.", AttributeCategory::Physical, 10.0f},
    {AttributeId::Intelligence, "Intelligence", "INT",
     "Reasoning, learning speed, and technique comprehension.", AttributeCategory::Mental, 10.0f},
    {AttributeId::Spirit, "Spirit", "SPR",
     "Soul strength, spiritual sense, and qi control.", AttributeCategory::Mental, 10.0f},
    {AttributeId::Luck, "Luck", "LCK",
     "Fortune, serendipity, and resistance to misfortune.", AttributeCategory::Mental, 10.0f},
    {AttributeId::Willpower, "Willpower", "WIL",
     "Determination and resistance to mental pressure.", AttributeCategory::Mental, 10.0f},
    {AttributeId::Composure, "Composure", "CMP",
     "Emotional control and clarity under stress.", AttributeCategory::Mental, 10.0f},
    {AttributeId::MovementSpeed, "Movement Speed", "MOV",
     "Baseline locomotion speed multiplier.", AttributeCategory::Mobility, 5.0f},
    {AttributeId::AttackSpeed, "Attack Speed", "ATK",
     "Baseline action and attack cadence multiplier.", AttributeCategory::Combat, 1.0f},
    {AttributeId::Balance, "Balance", "BAL",
     "Stability, footing, and resistance to displacement.", AttributeCategory::Combat, 10.0f},
    {AttributeId::Posture, "Posture", "POS",
     "Capacity to withstand pressure before the stance breaks.", AttributeCategory::Combat, 100.0f},
    {AttributeId::Poise, "Poise", "POI",
     "Resistance to interrupts and stagger.", AttributeCategory::Combat, 10.0f},
    {AttributeId::Recovery, "Recovery", "REC",
     "Speed of resource and condition recovery.", AttributeCategory::Combat, 10.0f},
}};

} // namespace

const AttributeDefinition& GetAttributeDefinition(AttributeId id)
{
    const std::size_t index = static_cast<std::size_t>(id);
    if (index >= kAttributeDefinitions.size()) {
        return kAttributeDefinitions[0];
    }
    return kAttributeDefinitions[index];
}

const char* AttributeCategoryName(AttributeCategory category)
{
    switch (category) {
    case AttributeCategory::Resource:
        return "Resources";
    case AttributeCategory::Physical:
        return "Physical";
    case AttributeCategory::Mental:
        return "Mental";
    case AttributeCategory::Combat:
        return "Combat";
    case AttributeCategory::Mobility:
        return "Mobility";
    case AttributeCategory::Count:
        break;
    }
    return "Unknown";
}

const char* MentalStateName(MentalState state)
{
    switch (state) {
    case MentalState::Calm:
        return "Calm";
    case MentalState::Focused:
        return "Focused";
    case MentalState::Alert:
        return "Alert";
    case MentalState::Strained:
        return "Strained";
    case MentalState::Unstable:
        return "Unstable";
    case MentalState::Count:
        break;
    }
    return "Unknown";
}
