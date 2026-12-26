#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "GameplayTypes.hpp"

// Innate and acquired character gifts. Categories are presentation/query
// vocabulary, not gameplay rules.
enum class TalentCategory : std::uint8_t {
    Unique = 0,
    Passive,
    Hidden,
    SpecialPhysique,
    Bloodline,
    SpecialConstitution,
    Affinity,
    Count
};

inline constexpr std::size_t kTalentCategoryCount =
    static_cast<std::size_t>(TalentCategory::Count);

const char* TalentCategoryName(TalentCategory category);

struct TalentRecord {
    TalentId id = 0;
    TalentCategory category = TalentCategory::Passive;
    std::string name;
    std::string description;
    int grade = 0;
    bool hidden = false;
    bool revealed = true;
    float potency = 1.0f;
};

// Elemental affinity vocabulary. It mirrors ElementId with an explicit None so
// affinity profiles can represent "no affinity" without a sentinel weight.
enum class AffinityType : std::uint8_t {
    None = 0,
    Metal,
    Wood,
    Water,
    Fire,
    Earth,
    Wind,
    Thunder,
    Ice,
    Light,
    Dark,
    Count
};

inline constexpr std::size_t kAffinityCount = static_cast<std::size_t>(AffinityType::Count);

const char* AffinityTypeName(AffinityType affinity);
AffinityType AffinityFromElement(ElementId element);
ElementId ElementFromAffinity(AffinityType affinity);

struct AffinityProfile {
    std::array<float, kAffinityCount> weights{};

    float Weight(AffinityType affinity) const
    {
        const std::size_t index = static_cast<std::size_t>(affinity);
        return index < weights.size() ? weights[index] : 0.0f;
    }

    void SetWeight(AffinityType affinity, float value)
    {
        const std::size_t index = static_cast<std::size_t>(affinity);
        if (index < weights.size()) {
            weights[index] = value;
        }
    }

    AffinityType Dominant() const
    {
        AffinityType dominant = AffinityType::None;
        float best = 0.0f;
        for (std::size_t i = 1; i < weights.size(); ++i) {
            if (weights[i] > best) {
                best = weights[i];
                dominant = static_cast<AffinityType>(i);
            }
        }
        return dominant;
    }
};

struct BloodlineRecord {
    std::string name;
    std::string description;
    int purity = 0;
    int grade = 0;
    ElementId element = ElementId::Neutral;
};

struct ConstitutionRecord {
    std::string name;
    std::string description;
    int grade = 0;
    bool innate = true;
};

// Character-scoped talent aggregate. Special physiques are talents with
// TalentCategory::SpecialPhysique; bloodlines and constitutions have dedicated
// records because they carry category-specific data.
struct TalentContext {
    std::vector<TalentRecord> talents;
    std::vector<BloodlineRecord> bloodlines;
    std::vector<ConstitutionRecord> constitutions;
    AffinityProfile affinities{};
};
