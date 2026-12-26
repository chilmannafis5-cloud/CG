#include "TalentContext.hpp"

const char* TalentCategoryName(TalentCategory category)
{
    switch (category) {
    case TalentCategory::Unique:
        return "Unique Talents";
    case TalentCategory::Passive:
        return "Passive Talents";
    case TalentCategory::Hidden:
        return "Hidden Talents";
    case TalentCategory::SpecialPhysique:
        return "Special Physiques";
    case TalentCategory::Bloodline:
        return "Bloodlines";
    case TalentCategory::SpecialConstitution:
        return "Special Constitutions";
    case TalentCategory::Affinity:
        return "Affinities";
    case TalentCategory::Count:
        break;
    }
    return "Unknown";
}

const char* AffinityTypeName(AffinityType affinity)
{
    switch (affinity) {
    case AffinityType::None:
        return "None";
    case AffinityType::Metal:
        return "Metal";
    case AffinityType::Wood:
        return "Wood";
    case AffinityType::Water:
        return "Water";
    case AffinityType::Fire:
        return "Fire";
    case AffinityType::Earth:
        return "Earth";
    case AffinityType::Wind:
        return "Wind";
    case AffinityType::Thunder:
        return "Thunder";
    case AffinityType::Ice:
        return "Ice";
    case AffinityType::Light:
        return "Light";
    case AffinityType::Dark:
        return "Dark";
    case AffinityType::Count:
        break;
    }
    return "Unknown";
}

AffinityType AffinityFromElement(ElementId element)
{
    switch (element) {
    case ElementId::Neutral:
        return AffinityType::None;
    case ElementId::Metal:
        return AffinityType::Metal;
    case ElementId::Wood:
        return AffinityType::Wood;
    case ElementId::Water:
        return AffinityType::Water;
    case ElementId::Fire:
        return AffinityType::Fire;
    case ElementId::Earth:
        return AffinityType::Earth;
    case ElementId::Wind:
        return AffinityType::Wind;
    case ElementId::Thunder:
        return AffinityType::Thunder;
    case ElementId::Ice:
        return AffinityType::Ice;
    case ElementId::Light:
        return AffinityType::Light;
    case ElementId::Dark:
        return AffinityType::Dark;
    case ElementId::Count:
        break;
    }
    return AffinityType::None;
}

ElementId ElementFromAffinity(AffinityType affinity)
{
    switch (affinity) {
    case AffinityType::None:
        return ElementId::Neutral;
    case AffinityType::Metal:
        return ElementId::Metal;
    case AffinityType::Wood:
        return ElementId::Wood;
    case AffinityType::Water:
        return ElementId::Water;
    case AffinityType::Fire:
        return ElementId::Fire;
    case AffinityType::Earth:
        return ElementId::Earth;
    case AffinityType::Wind:
        return ElementId::Wind;
    case AffinityType::Thunder:
        return ElementId::Thunder;
    case AffinityType::Ice:
        return ElementId::Ice;
    case AffinityType::Light:
        return ElementId::Light;
    case AffinityType::Dark:
        return ElementId::Dark;
    case AffinityType::Count:
        break;
    }
    return ElementId::Neutral;
}
