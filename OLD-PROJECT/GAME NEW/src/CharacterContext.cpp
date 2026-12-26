#include "CharacterContext.hpp"

const char* MotionStateName(MotionState state)
{
    switch (state) {
    case MotionState::Idle:
        return "Idle";
    case MotionState::Walk:
        return "Walk";
    case MotionState::Run:
        return "Run";
    case MotionState::Sprint:
        return "Sprint";
    case MotionState::Airborne:
        return "Airborne";
    case MotionState::Dodge:
        return "Dodge";
    case MotionState::Landing:
        return "Landing";
    case MotionState::Stagger:
        return "Stagger";
    case MotionState::Count:
        break;
    }
    return "Unknown";
}

const char* StanceStateName(StanceState state)
{
    switch (state) {
    case StanceState::Neutral:
        return "Neutral";
    case StanceState::Ready:
        return "Ready";
    case StanceState::Guard:
        return "Guard";
    case StanceState::Attack:
        return "Attack";
    case StanceState::Evade:
        return "Evade";
    case StanceState::Recovery:
        return "Recovery";
    case StanceState::Stagger:
        return "Stagger";
    case StanceState::Count:
        break;
    }
    return "Unknown";
}

const char* EquipmentSlotName(EquipmentSlot slot)
{
    switch (slot) {
    case EquipmentSlot::MainHand:
        return "Main Hand";
    case EquipmentSlot::OffHand:
        return "Off Hand";
    case EquipmentSlot::Head:
        return "Head";
    case EquipmentSlot::Chest:
        return "Chest";
    case EquipmentSlot::Hands:
        return "Hands";
    case EquipmentSlot::Legs:
        return "Legs";
    case EquipmentSlot::Feet:
        return "Feet";
    case EquipmentSlot::Accessory:
        return "Accessory";
    case EquipmentSlot::Count:
        break;
    }
    return "Unknown";
}

const char* WeaponTypeName(WeaponType type)
{
    switch (type) {
    case WeaponType::None:
        return "None";
    case WeaponType::Sword:
        return "Sword";
    case WeaponType::Saber:
        return "Saber";
    case WeaponType::Spear:
        return "Spear";
    case WeaponType::Staff:
        return "Staff";
    case WeaponType::Fan:
        return "Fan";
    case WeaponType::Whip:
        return "Whip";
    case WeaponType::HiddenWeapon:
        return "Hidden Weapon";
    case WeaponType::Count:
        break;
    }
    return "Unknown";
}

const char* ItemCategoryName(ItemCategory category)
{
    switch (category) {
    case ItemCategory::Consumable:
        return "Consumable";
    case ItemCategory::Material:
        return "Material";
    case ItemCategory::Weapon:
        return "Weapon";
    case ItemCategory::Armor:
        return "Armor";
    case ItemCategory::TechniqueManual:
        return "Technique Manual";
    case ItemCategory::Quest:
        return "Quest";
    case ItemCategory::Currency:
        return "Currency";
    case ItemCategory::Miscellaneous:
        return "Miscellaneous";
    case ItemCategory::Count:
        break;
    }
    return "Unknown";
}

const char* RelationshipKindName(RelationshipKind kind)
{
    switch (kind) {
    case RelationshipKind::Ally:
        return "Ally";
    case RelationshipKind::Friend:
        return "Friend";
    case RelationshipKind::Rival:
        return "Rival";
    case RelationshipKind::Enemy:
        return "Enemy";
    case RelationshipKind::Family:
        return "Family";
    case RelationshipKind::Mentor:
        return "Mentor";
    case RelationshipKind::Disciple:
        return "Disciple";
    case RelationshipKind::Unknown:
        return "Unknown";
    case RelationshipKind::Count:
        break;
    }
    return "Unknown";
}

const char* ConditionSeverityName(ConditionSeverity severity)
{
    switch (severity) {
    case ConditionSeverity::Minor:
        return "Minor";
    case ConditionSeverity::Moderate:
        return "Moderate";
    case ConditionSeverity::Severe:
        return "Severe";
    case ConditionSeverity::Critical:
        return "Critical";
    case ConditionSeverity::Count:
        break;
    }
    return "Unknown";
}

const char* TraitKindName(TraitKind kind)
{
    switch (kind) {
    case TraitKind::Innate:
        return "Innate";
    case TraitKind::Acquired:
        return "Acquired";
    case TraitKind::Curse:
        return "Curse";
    case TraitKind::Blessing:
        return "Blessing";
    case TraitKind::Count:
        break;
    }
    return "Unknown";
}

CharacterContext MakeDefaultCharacterContext(CharacterId id, const char* name)
{
    CharacterContext character;
    character.identity.id = id;
    character.identity.name = (name != nullptr && name[0] != '\0') ? name : "Unnamed";

    for (std::size_t i = 0; i < kAttributeCount; ++i) {
        const AttributeId attribute = static_cast<AttributeId>(i);
        const AttributeDefinition& definition = GetAttributeDefinition(attribute);
        character.attributes.SetBase(attribute, definition.defaultValue);
    }

    character.vitals.health = character.attributes.Final(AttributeId::Health);
    character.vitals.qi = character.attributes.Final(AttributeId::Qi);
    character.vitals.stamina = character.attributes.Final(AttributeId::Stamina);

    return character;
}
