#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

// Canonical attribute vocabulary for every character. Gameplay systems read and
// write AttributeSet values; UI reads them through the same enum-indexed table.
enum class AttributeId : std::uint8_t {
    Health = 0,
    Qi,
    Stamina,
    Strength,
    Agility,
    Dexterity,
    Vitality,
    Perception,
    Intelligence,
    Spirit,
    Luck,
    Willpower,
    Composure,
    MovementSpeed,
    AttackSpeed,
    Balance,
    Posture,
    Poise,
    Recovery,
    Count
};

inline constexpr std::size_t kAttributeCount = static_cast<std::size_t>(AttributeId::Count);

enum class AttributeCategory : std::uint8_t {
    Resource = 0,
    Physical,
    Mental,
    Combat,
    Mobility,
    Count
};

inline constexpr std::size_t kAttributeCategoryCount =
    static_cast<std::size_t>(AttributeCategory::Count);

// Static metadata for one attribute. Definitions are the single source of truth
// for display names, grouping, and default values; UI must not hardcode them.
struct AttributeDefinition {
    AttributeId id = AttributeId::Health;
    const char* name = "";
    const char* abbreviation = "";
    const char* description = "";
    AttributeCategory category = AttributeCategory::Resource;
    float defaultValue = 0.0f;
};

const AttributeDefinition& GetAttributeDefinition(AttributeId id);
const char* AttributeCategoryName(AttributeCategory category);

// Layered attribute value: (base + additive) * (1 + multiplier), clamped to
// zero. Equipment, status effects, talents, and cultivation can contribute
// modifiers without owning or replacing the base attribute.
class AttributeSet {
public:
    float Base(AttributeId id) const;
    void SetBase(AttributeId id, float value);

    float AdditiveModifier(AttributeId id) const;
    void AddModifier(AttributeId id, float amount);
    void ClearModifiers(AttributeId id);

    float Multiplier(AttributeId id) const;
    void SetMultiplier(AttributeId id, float multiplier);

    float Final(AttributeId id) const;

private:
    static std::size_t Index(AttributeId id);

    std::array<float, kAttributeCount> base_{};
    std::array<float, kAttributeCount> additive_{};
    // Zero means "no multiplier bonus"; final value uses (1 + multiplier).
    std::array<float, kAttributeCount> multiplier_{};
};

enum class MentalState : std::uint8_t {
    Calm = 0,
    Focused,
    Alert,
    Strained,
    Unstable,
    Count
};

const char* MentalStateName(MentalState state);

// Current resource values and mental condition. Maximum values are derived
// from AttributeSet (Health/Qi/Stamina attributes) so capacity has one owner.
struct VitalsContext {
    float health = 0.0f;
    float qi = 0.0f;
    float stamina = 0.0f;
    MentalState mentalState = MentalState::Calm;
    float mentalStability = 1.0f;
    float fatigue = 0.0f;
    float injury = 0.0f;
};

inline float AttributeSet::Base(AttributeId id) const
{
    return base_[Index(id)];
}

inline void AttributeSet::SetBase(AttributeId id, float value)
{
    base_[Index(id)] = value;
}

inline float AttributeSet::AdditiveModifier(AttributeId id) const
{
    return additive_[Index(id)];
}

inline void AttributeSet::AddModifier(AttributeId id, float amount)
{
    additive_[Index(id)] += amount;
}

inline void AttributeSet::ClearModifiers(AttributeId id)
{
    additive_[Index(id)] = 0.0f;
    multiplier_[Index(id)] = 0.0f;
}

inline float AttributeSet::Multiplier(AttributeId id) const
{
    return multiplier_[Index(id)];
}

inline void AttributeSet::SetMultiplier(AttributeId id, float multiplier)
{
    multiplier_[Index(id)] = multiplier;
}

inline float AttributeSet::Final(AttributeId id) const
{
    const float value = (Base(id) + AdditiveModifier(id)) * (1.0f + Multiplier(id));
    return value > 0.0f ? value : 0.0f;
}

inline std::size_t AttributeSet::Index(AttributeId id)
{
    return static_cast<std::size_t>(id);
}
