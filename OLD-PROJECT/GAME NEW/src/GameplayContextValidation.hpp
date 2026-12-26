#pragma once

// ---------------------------------------------------------------------------
// Gameplay Context Validation (wuxia_game)
// ---------------------------------------------------------------------------
//
// Deterministic, hidden validation of the gameplay context layer, driven by
// `wuxia_traversal.exe --auto-context [outdir]`.
//
// It validates three things:
//   1. Pure data: attribute metadata and layering math, cultivation ladder
//      ordering and bounds, talent/affinity aggregation, and the bookkeeping
//      invariants of a seeded CharacterContext.
//   2. Container semantics: GameplayContext id lookup, player protection,
//      duplicate registration, and stable references.
//   3. UI integrity: every registered gameplay panel draws through the real
//      GameplayUi inside a hidden window, the keyboard walk visits every panel
//      and wraps, sheet/overlay scrolling moves and restores exactly, and the
//      F3 developer overlay draws but is suppressed while the sheet is open.
//
// Every check is recorded in order (PASS/FAIL plus a precise detail line).
// Key numeric fields, UI layout heights, and the check outcomes are folded
// into an FNV-1a digest of the final state, so two runs can be compared byte
// for byte. No desktop input is used and no window is shown.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "CharacterContext.hpp"
#include "CharacterPresentation.hpp"
#include "CultivationContext.hpp"
#include "GameplayContext.hpp"
#include "GameplayPanels.hpp"
#include "GameplayUi.hpp"
#include "Player.hpp"
#include "TalentContext.hpp"
#include "raylib.h"

// ---------------------------------------------------------------------------
// Report
// ---------------------------------------------------------------------------

// Ordered check log with a running FNV-1a digest. Fixed capacity: no heap
// allocation, and the report is a value the caller can pass around.
class ContextValidationReport {
public:
    static constexpr std::size_t kCapacity = 192;

    struct Entry {
        const char* name = "";
        bool passed = false;
        char detail[192] = {};
    };

    void Check(bool condition, const char* name, const char* detail)
    {
        if (count_ >= entries_.size()) {
            return;
        }
        Entry& entry = entries_[count_++];
        entry.name = name != nullptr ? name : "";
        entry.passed = condition;
        std::snprintf(entry.detail,
                      sizeof(entry.detail),
                      "%s",
                      detail != nullptr ? detail : "");
        if (condition) {
            ++passed_;
        } else {
            ++failed_;
        }
        DigestText(entry.name);
        DigestU32(condition ? 1u : 0u);
    }

    // Digest inputs for key state fields. The tag keeps the stream readable
    // and makes two different fields with the same value hash differently.
    void Feed(const char* tag, float value)
    {
        DigestText(tag);
        DigestFloat(value);
    }

    void Feed(const char* tag, int value)
    {
        DigestText(tag);
        DigestU32(static_cast<std::uint32_t>(value));
    }

    void Feed(const char* tag, std::uint32_t value)
    {
        DigestText(tag);
        DigestU32(value);
    }

    void Feed(const char* tag, const char* text)
    {
        DigestText(tag);
        DigestText(text);
    }

    std::size_t Count() const { return count_; }
    int Passed() const { return passed_; }
    int Failed() const { return failed_; }
    std::uint32_t Digest() const { return digest_; }
    const Entry& At(std::size_t index) const { return entries_[index]; }

private:
    void DigestByte(std::uint8_t byte)
    {
        digest_ ^= byte;
        digest_ *= 16777619u;
    }

    void DigestU32(std::uint32_t value)
    {
        for (int shift = 0; shift < 32; shift += 8) {
            DigestByte(static_cast<std::uint8_t>((value >> shift) & 0xFFu));
        }
    }

    void DigestFloat(float value)
    {
        std::uint32_t bits = 0;
        if (value == 0.0f) {
            bits = 0; // Collapse -0.0 into +0.0.
        } else if (!std::isfinite(value)) {
            bits = 0x7FC00000u; // Normalize NaN/inf to one sentinel.
        } else {
            std::memcpy(&bits, &value, sizeof(bits));
        }
        DigestU32(bits);
    }

    void DigestText(const char* text)
    {
        if (text == nullptr) {
            DigestByte(0);
            return;
        }
        while (*text != '\0') {
            DigestByte(static_cast<std::uint8_t>(*text));
            ++text;
        }
        DigestByte(0xFFu);
    }

    std::array<Entry, kCapacity> entries_{};
    std::size_t count_ = 0;
    int passed_ = 0;
    int failed_ = 0;
    std::uint32_t digest_ = 2166136261u;
};

// ---------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------

inline bool ContextNearlyEqual(float a, float b, float epsilon = 1e-4f)
{
    return std::fabs(a - b) <= epsilon;
}

inline bool ContextInRange(float value, float minimum, float maximum)
{
    return std::isfinite(value) && value >= minimum && value <= maximum;
}

// Coarse framebuffer signature used only for PASS/FAIL rendering checks. It is
// deterministic within a run (identical draw state produces identical pixels)
// and deliberately never enters the report digest: the digest stays free of
// GPU rasterization so it is stable across machines.
struct ContextFrameSignature {
    std::uint32_t hash = 0;
    int distinctColors = 0;
};

inline ContextFrameSignature CaptureFrameSignature()
{
    ContextFrameSignature signature;
    const Image image = LoadImageFromScreen();
    if (image.data == nullptr) {
        return signature;
    }
    const unsigned char* pixels = static_cast<const unsigned char*>(image.data);
    std::array<std::uint32_t, 64> colors{};
    int colorCount = 0;
    std::uint32_t hash = 2166136261u;
    constexpr int stride = 7;
    for (int y = 0; y < image.height; y += stride) {
        for (int x = 0; x < image.width; x += stride) {
            const std::size_t offset =
                (static_cast<std::size_t>(y) * static_cast<std::size_t>(image.width)
                 + static_cast<std::size_t>(x)) * 4u;
            const std::uint32_t color =
                static_cast<std::uint32_t>(pixels[offset])
                | (static_cast<std::uint32_t>(pixels[offset + 1]) << 8)
                | (static_cast<std::uint32_t>(pixels[offset + 2]) << 16)
                | (static_cast<std::uint32_t>(pixels[offset + 3]) << 24);
            hash = (hash ^ color) * 16777619u;
            bool known = false;
            for (int i = 0; i < colorCount; ++i) {
                if (colors[i] == color) {
                    known = true;
                    break;
                }
            }
            if (!known && colorCount < static_cast<int>(colors.size())) {
                colors[static_cast<std::size_t>(colorCount)] = color;
                ++colorCount;
            }
        }
    }
    signature.hash = hash;
    signature.distinctColors = colorCount;
    UnloadImage(image);
    return signature;
}

// ---------------------------------------------------------------------------
// Attribute context
// ---------------------------------------------------------------------------

inline void RunAttributeContextChecks(ContextValidationReport& report)
{
    char detail[192];

    bool identityOk = true;
    bool textOk = true;
    bool categoryOk = true;
    bool defaultsOk = true;
    for (std::size_t i = 0; i < kAttributeCount; ++i) {
        const AttributeId id = static_cast<AttributeId>(i);
        const AttributeDefinition& definition = GetAttributeDefinition(id);
        identityOk = identityOk && definition.id == id;
        textOk = textOk && definition.name[0] != '\0' && definition.abbreviation[0] != '\0'
            && definition.description[0] != '\0';
        categoryOk = categoryOk
            && static_cast<std::size_t>(definition.category) < kAttributeCategoryCount;
        defaultsOk = defaultsOk && std::isfinite(definition.defaultValue)
            && definition.defaultValue >= 0.0f;
    }

    std::snprintf(detail,
                  sizeof(detail),
                  "%d definitions checked against AttributeId::Count",
                  static_cast<int>(kAttributeCount));
    report.Check(identityOk, "attribute.metadata.identity", detail);
    report.Check(textOk, "attribute.metadata.text",
                 "every definition has a non-empty name, abbreviation, and description");
    report.Check(categoryOk, "attribute.metadata.category",
                 "every definition owns a valid AttributeCategory");
    report.Check(defaultsOk, "attribute.metadata.defaults",
                 "every default value is finite and non-negative");

    bool unique = true;
    for (std::size_t a = 0; a < kAttributeCount; ++a) {
        for (std::size_t b = a + 1; b < kAttributeCount; ++b) {
            const AttributeDefinition& first = GetAttributeDefinition(static_cast<AttributeId>(a));
            const AttributeDefinition& second = GetAttributeDefinition(static_cast<AttributeId>(b));
            unique = unique && std::strcmp(first.name, second.name) != 0
                && std::strcmp(first.abbreviation, second.abbreviation) != 0;
        }
    }
    report.Check(unique, "attribute.metadata.unique",
                 "attribute names and abbreviations are unique");

    bool categoriesCovered = true;
    for (std::size_t c = 0; c < kAttributeCategoryCount; ++c) {
        const AttributeCategory category = static_cast<AttributeCategory>(c);
        int members = 0;
        for (std::size_t i = 0; i < kAttributeCount; ++i) {
            if (GetAttributeDefinition(static_cast<AttributeId>(i)).category == category) {
                ++members;
            }
        }
        const char* name = AttributeCategoryName(category);
        categoriesCovered = categoriesCovered && members > 0 && name != nullptr
            && name[0] != '\0' && std::strcmp(name, "Unknown") != 0;
    }
    report.Check(categoriesCovered, "attribute.metadata.categories",
                 "every category is named and owns at least one attribute");

    report.Check(GetAttributeDefinition(AttributeId::Count).id == AttributeId::Health,
                 "attribute.metadata.fallback",
                 "an out-of-range id falls back to the first definition");

    bool mentalNames = true;
    for (std::size_t i = 0; i < static_cast<std::size_t>(MentalState::Count); ++i) {
        const char* name = MentalStateName(static_cast<MentalState>(i));
        mentalNames = mentalNames && name != nullptr && std::strcmp(name, "Unknown") != 0;
    }
    report.Check(mentalNames, "attribute.metadata.mental_state_names",
                 "every MentalState has a display name");

    AttributeSet layered;
    layered.SetBase(AttributeId::Strength, 10.0f);
    layered.AddModifier(AttributeId::Strength, 5.0f);
    layered.SetMultiplier(AttributeId::Strength, 0.5f);
    const float formulaValue = layered.Final(AttributeId::Strength);
    std::snprintf(detail, sizeof(detail), "(10 + 5) * (1 + 0.5) = %.3f",
                  static_cast<double>(formulaValue));
    report.Check(ContextNearlyEqual(formulaValue, 22.5f), "attribute.layering.formula", detail);

    layered.AddModifier(AttributeId::Strength, 2.5f);
    const float accumulatedValue = layered.Final(AttributeId::Strength);
    std::snprintf(detail, sizeof(detail), "(10 + 7.5) * (1 + 0.5) = %.3f",
                  static_cast<double>(accumulatedValue));
    report.Check(ContextNearlyEqual(accumulatedValue, 26.25f),
                 "attribute.layering.accumulate", detail);

    layered.SetMultiplier(AttributeId::Strength, 0.25f);
    const float replacedValue = layered.Final(AttributeId::Strength);
    std::snprintf(detail, sizeof(detail), "(10 + 7.5) * (1 + 0.25) = %.3f",
                  static_cast<double>(replacedValue));
    report.Check(ContextNearlyEqual(replacedValue, 21.875f),
                 "attribute.layering.multiplier_replaces", detail);

    layered.ClearModifiers(AttributeId::Strength);
    std::snprintf(detail, sizeof(detail),
                  "after clear: base %.1f additive %.1f multiplier %.1f",
                  static_cast<double>(layered.Base(AttributeId::Strength)),
                  static_cast<double>(layered.AdditiveModifier(AttributeId::Strength)),
                  static_cast<double>(layered.Multiplier(AttributeId::Strength)));
    report.Check(layered.Final(AttributeId::Strength) == 10.0f,
                 "attribute.layering.clear", detail);

    AttributeSet clamped;
    clamped.SetBase(AttributeId::Health, -50.0f);
    clamped.AddModifier(AttributeId::Health, -50.0f);
    const float negativeValue = clamped.Final(AttributeId::Health);
    clamped.SetBase(AttributeId::Posture, 100.0f);
    clamped.SetMultiplier(AttributeId::Posture, -2.0f);
    const float multiplierValue = clamped.Final(AttributeId::Posture);
    std::snprintf(detail, sizeof(detail),
                  "negative total %.1f and multiplier -2 total %.1f both clamp at 0",
                  static_cast<double>(negativeValue),
                  static_cast<double>(multiplierValue));
    report.Check(negativeValue == 0.0f && multiplierValue == 0.0f,
                 "attribute.layering.clamp", detail);

    clamped.SetBase(AttributeId::Poise, 100.0f);
    clamped.SetMultiplier(AttributeId::Poise, -0.5f);
    const float halfValue = clamped.Final(AttributeId::Poise);
    std::snprintf(detail, sizeof(detail), "100 * (1 - 0.5) = %.1f",
                  static_cast<double>(halfValue));
    report.Check(ContextNearlyEqual(halfValue, 50.0f),
                 "attribute.layering.partial_multiplier", detail);

    bool emptySetZero = true;
    for (std::size_t i = 0; i < kAttributeCount; ++i) {
        const AttributeSet fresh;
        emptySetZero = emptySetZero
            && fresh.Final(static_cast<AttributeId>(i)) == 0.0f;
    }
    report.Check(emptySetZero, "attribute.defaults.empty_set",
                 "a fresh AttributeSet is zero in every layer");

    const CharacterContext defaultCharacter = MakeDefaultCharacterContext(7, "Default Probe");
    bool characterDefaults = true;
    for (std::size_t i = 0; i < kAttributeCount; ++i) {
        const AttributeId id = static_cast<AttributeId>(i);
        const float expected = GetAttributeDefinition(id).defaultValue;
        characterDefaults = characterDefaults
            && defaultCharacter.attributes.Base(id) == expected
            && defaultCharacter.attributes.Final(id) == expected;
    }
    report.Check(characterDefaults, "attribute.defaults.character",
                 "a default character starts at the metadata defaults with no modifiers");
}

// ---------------------------------------------------------------------------
// Cultivation context
// ---------------------------------------------------------------------------

inline void RunCultivationContextChecks(ContextValidationReport& report,
                                       const CharacterContext& character)
{
    char detail[192];

    bool identityOk = true;
    bool textOk = true;
    bool stagesOk = true;
    bool namesUnique = true;
    for (std::size_t i = 0; i < kRealmCount; ++i) {
        const RealmId realm = static_cast<RealmId>(i);
        const RealmDefinition& definition = GetRealmDefinition(realm);
        identityOk = identityOk && definition.id == realm;
        textOk = textOk && definition.name != nullptr && definition.name[0] != '\0'
            && definition.description != nullptr && definition.description[0] != '\0';
        stagesOk = stagesOk && definition.stageCount >= 1
            && definition.stageCount <= static_cast<int>(RealmStage::Count) - 1;
        for (std::size_t j = i + 1; j < kRealmCount; ++j) {
            namesUnique = namesUnique
                && std::strcmp(definition.name,
                               GetRealmDefinition(static_cast<RealmId>(j)).name) != 0;
        }
    }
    std::snprintf(detail, sizeof(detail), "%d realm definitions checked against RealmId",
                  static_cast<int>(kRealmCount));
    report.Check(identityOk, "cultivation.metadata.identity", detail);
    report.Check(textOk, "cultivation.metadata.text",
                 "every realm has a non-empty name and description");
    report.Check(namesUnique, "cultivation.metadata.unique", "realm names are unique");
    report.Check(stagesOk, "cultivation.metadata.stages",
                 "every realm stage count is within 1..RealmStage::Count - 1");

    bool stageNames = true;
    for (std::size_t i = 0; i < static_cast<std::size_t>(RealmStage::Count); ++i) {
        const char* name = RealmStageName(static_cast<RealmStage>(i));
        stageNames = stageNames && name != nullptr && std::strcmp(name, "Unknown") != 0;
    }
    bool bottleneckNames = true;
    for (std::size_t i = 0; i < static_cast<std::size_t>(BottleneckState::Count); ++i) {
        const char* name = BottleneckStateName(static_cast<BottleneckState>(i));
        bottleneckNames = bottleneckNames && name != nullptr && std::strcmp(name, "Unknown") != 0;
    }
    bool dantianNames = true;
    for (std::size_t i = 0; i < static_cast<std::size_t>(DantianLocation::Count); ++i) {
        const char* name = DantianLocationName(static_cast<DantianLocation>(i));
        dantianNames = dantianNames && name != nullptr && std::strcmp(name, "Unknown") != 0;
    }
    report.Check(stageNames && bottleneckNames && dantianNames,
                 "cultivation.metadata.enum_names",
                 "stage, bottleneck, and dantian vocabularies are fully named");

    int previousRank = -1;
    bool monotonic = true;
    for (std::size_t r = 0; r < kRealmCount; ++r) {
        for (std::size_t s = 0; s < static_cast<std::size_t>(RealmStage::Count); ++s) {
            const int rank = CultivationRank(static_cast<RealmId>(r),
                                             static_cast<RealmStage>(s));
            monotonic = monotonic && rank > previousRank;
            previousRank = rank;
        }
    }
    monotonic = monotonic
        && CultivationRank(RealmId::Mortal, RealmStage::Uninitiated) == 0;
    std::snprintf(detail, sizeof(detail),
                  "rank(Immortal Ascension, Peak) = %d, strictly increasing order",
                  CultivationRank(RealmId::ImmortalAscension, RealmStage::Peak));
    report.Check(monotonic, "cultivation.rank.monotonic", detail);

    bool dominance = true;
    for (std::size_t r = 0; r + 1 < kRealmCount; ++r) {
        dominance = dominance
            && CultivationRank(static_cast<RealmId>(r), RealmStage::Peak)
                < CultivationRank(static_cast<RealmId>(r + 1), RealmStage::Uninitiated);
    }
    report.Check(dominance, "cultivation.rank.realm_dominance",
                 "a realm peak ranks below the next realm's first stage");

    bool queries = true;
    for (std::size_t r = 0; r < kRealmCount; ++r) {
        for (std::size_t s = 0; s < static_cast<std::size_t>(RealmStage::Count); ++s) {
            for (std::size_t rr = 0; rr < kRealmCount; ++rr) {
                for (std::size_t ss = 0; ss < static_cast<std::size_t>(RealmStage::Count); ++ss) {
                    const bool reached = HasReachedCultivation(
                        static_cast<RealmId>(r),
                        static_cast<RealmStage>(s),
                        static_cast<RealmId>(rr),
                        static_cast<RealmStage>(ss));
                    const bool expected =
                        CultivationRank(static_cast<RealmId>(r), static_cast<RealmStage>(s))
                        >= CultivationRank(static_cast<RealmId>(rr), static_cast<RealmStage>(ss));
                    queries = queries && reached == expected;
                }
            }
        }
    }
    report.Check(queries, "cultivation.rank.query",
                 "HasReachedCultivation agrees with the rank order for every pair");

    const CultivationState& cultivation = character.cultivation;
    const bool normalizedOk =
        ContextInRange(cultivation.breakthroughProgress, 0.0f, 1.0f)
        && ContextInRange(cultivation.breakthroughChance, 0.0f, 1.0f)
        && ContextInRange(cultivation.foundationQuality, 0.0f, 1.0f);
    const bool capacitiesOk = std::isfinite(cultivation.qiCapacity)
        && cultivation.qiCapacity >= 0.0f
        && std::isfinite(cultivation.qiRecovery)
        && cultivation.qiRecovery >= 0.0f
        && std::isfinite(cultivation.experience)
        && cultivation.experience >= 0.0f;
    std::snprintf(detail, sizeof(detail),
                  "experience %.0f, progress %.2f, chance %.2f, foundation %.2f, qi %.0f",
                  static_cast<double>(cultivation.experience),
                  static_cast<double>(cultivation.breakthroughProgress),
                  static_cast<double>(cultivation.breakthroughChance),
                  static_cast<double>(cultivation.foundationQuality),
                  static_cast<double>(cultivation.qiCapacity));
    report.Check(normalizedOk && capacitiesOk, "cultivation.state.bounds", detail);

    const DantianState& dantian = character.dantian;
    const bool dantianOk = std::isfinite(dantian.capacity) && dantian.capacity >= 0.0f
        && std::isfinite(dantian.fill) && dantian.fill >= 0.0f
        && dantian.fill <= dantian.capacity + 1e-3f
        && ContextInRange(dantian.purity, 0.0f, 1.0f)
        && dantian.grade >= 0;
    std::snprintf(detail, sizeof(detail),
                  "fill %.0f of %.0f, purity %.2f, grade %d",
                  static_cast<double>(dantian.fill),
                  static_cast<double>(dantian.capacity),
                  static_cast<double>(dantian.purity),
                  dantian.grade);
    report.Check(dantianOk, "cultivation.dantian.bounds", detail);

    MeridianSystem system;
    const bool emptyQueries = system.OpenedCount() == 0 && system.AverageOpenness() == 0.0f;
    for (MeridianChannel& channel : system.channels) {
        channel.openness = 0.5f;
        channel.opened = true;
    }
    const bool fullQueries =
        system.OpenedCount() == static_cast<int>(kMeridianCount)
        && ContextNearlyEqual(system.AverageOpenness(), 0.5f);
    report.Check(emptyQueries && fullQueries, "cultivation.meridians.queries",
                 "opened count and average openness follow the channel array");

    bool meridianNames = true;
    for (std::size_t i = 0; i < kMeridianCount; ++i) {
        const char* name = MeridianName(static_cast<MeridianId>(i));
        meridianNames = meridianNames && name != nullptr && std::strcmp(name, "Unknown") != 0;
        for (std::size_t j = i + 1; j < kMeridianCount; ++j) {
            meridianNames = meridianNames
                && std::strcmp(name, MeridianName(static_cast<MeridianId>(j))) != 0;
        }
    }
    std::snprintf(detail, sizeof(detail), "%d meridians have unique display names",
                  static_cast<int>(kMeridianCount));
    report.Check(meridianNames, "cultivation.meridians.names", detail);

    bool opennessOk = true;
    float opennessTotal = 0.0f;
    int openedFlags = 0;
    for (const MeridianChannel& channel : character.meridians.channels) {
        opennessOk = opennessOk && ContextInRange(channel.openness, 0.0f, 1.0f);
        opennessTotal += channel.openness;
        if (channel.opened) {
            ++openedFlags;
        }
    }
    const bool countOk = openedFlags == character.meridians.OpenedCount();
    const bool averageOk = ContextNearlyEqual(
        character.meridians.AverageOpenness(),
        opennessTotal / static_cast<float>(kMeridianCount));
    std::snprintf(detail, sizeof(detail),
                  "%d channels, %d opened, average openness %.3f",
                  static_cast<int>(kMeridianCount),
                  openedFlags,
                  static_cast<double>(character.meridians.AverageOpenness()));
    report.Check(opennessOk && countOk && averageOk,
                 "cultivation.meridians.bounds", detail);
}

// ---------------------------------------------------------------------------
// Talent context
// ---------------------------------------------------------------------------

inline void RunTalentContextChecks(ContextValidationReport& report,
                                  const TalentContext& talents)
{
    char detail[192];

    bool categoryNames = true;
    for (std::size_t i = 0; i < kTalentCategoryCount; ++i) {
        const char* name = TalentCategoryName(static_cast<TalentCategory>(i));
        categoryNames = categoryNames && name != nullptr && name[0] != '\0'
            && std::strcmp(name, "Unknown") != 0;
    }
    report.Check(categoryNames, "talent.metadata.categories",
                 "every TalentCategory has a display name");

    bool affinityNames = true;
    for (std::size_t i = 0; i < kAffinityCount; ++i) {
        const char* name = AffinityTypeName(static_cast<AffinityType>(i));
        affinityNames = affinityNames && name != nullptr && name[0] != '\0'
            && std::strcmp(name, "Unknown") != 0;
    }
    report.Check(affinityNames, "talent.metadata.affinities",
                 "every AffinityType has a display name");

    bool roundTrip = true;
    for (std::size_t i = 0; i + 1 < kElementCount; ++i) {
        const ElementId element = static_cast<ElementId>(i);
        roundTrip = roundTrip && ElementFromAffinity(AffinityFromElement(element)) == element;
    }
    const bool fallbacks = AffinityFromElement(ElementId::Count) == AffinityType::None
        && ElementFromAffinity(AffinityType::Count) == ElementId::Neutral
        && ElementFromAffinity(AffinityType::None) == ElementId::Neutral;
    report.Check(roundTrip && fallbacks, "talent.affinity.element_roundtrip",
                 "element and affinity vocabularies round-trip, sentinels fall back");

    AffinityProfile profile;
    bool defaultEmpty = profile.Dominant() == AffinityType::None;
    for (std::size_t i = 0; i < kAffinityCount; ++i) {
        defaultEmpty = defaultEmpty
            && profile.Weight(static_cast<AffinityType>(i)) == 0.0f;
    }
    report.Check(defaultEmpty, "talent.affinity.defaults",
                 "a default profile is empty and has no dominant affinity");

    profile.SetWeight(AffinityType::Metal, 0.4f);
    profile.SetWeight(AffinityType::Wood, 0.9f);
    const bool stored = profile.Weight(AffinityType::Metal) == 0.4f
        && profile.Weight(AffinityType::Wood) == 0.9f;
    const bool dominant = profile.Dominant() == AffinityType::Wood;
    profile.SetWeight(AffinityType::Wood, 0.4f);
    const bool tieBreak = profile.Dominant() == AffinityType::Metal;
    profile.SetWeight(AffinityType::Count, 5.0f);
    const bool outOfRangeIgnored = profile.Weight(AffinityType::Count) == 0.0f
        && profile.Weight(AffinityType::Metal) == 0.4f;
    report.Check(stored && dominant && tieBreak && outOfRangeIgnored,
                 "talent.affinity.aggregation",
                 "weights store exactly, the maximum dominates, ties pick the lowest index, "
                 "the Count sentinel is ignored");

    bool talentOk = true;
    bool idsUnique = true;
    for (std::size_t i = 0; i < talents.talents.size(); ++i) {
        const TalentRecord& talent = talents.talents[i];
        talentOk = talentOk && talent.id != kInvalidGameplayId && !talent.name.empty()
            && talent.grade >= 0 && std::isfinite(talent.potency) && talent.potency >= 0.0f;
        for (std::size_t j = i + 1; j < talents.talents.size(); ++j) {
            idsUnique = idsUnique && talent.id != talents.talents[j].id;
        }
    }
    std::snprintf(detail, sizeof(detail), "%d talents, ids unique and non-zero",
                  static_cast<int>(talents.talents.size()));
    report.Check(talentOk && idsUnique, "talent.records.talents", detail);

    bool bloodlinesOk = true;
    for (const BloodlineRecord& bloodline : talents.bloodlines) {
        bloodlinesOk = bloodlinesOk && !bloodline.name.empty() && bloodline.grade >= 0
            && bloodline.purity >= 0 && bloodline.purity <= 100;
    }
    std::snprintf(detail, sizeof(detail), "%d bloodline records, purity within 0..100",
                  static_cast<int>(talents.bloodlines.size()));
    report.Check(bloodlinesOk, "talent.records.bloodlines", detail);

    bool constitutionsOk = true;
    for (const ConstitutionRecord& constitution : talents.constitutions) {
        constitutionsOk = constitutionsOk && !constitution.name.empty()
            && constitution.grade >= 0;
    }
    std::snprintf(detail, sizeof(detail), "%d constitution records, grades non-negative",
                  static_cast<int>(talents.constitutions.size()));
    report.Check(constitutionsOk, "talent.records.constitutions", detail);

    float best = 0.0f;
    AffinityType expectedDominant = AffinityType::None;
    for (std::size_t i = 1; i < kAffinityCount; ++i) {
        const AffinityType affinity = static_cast<AffinityType>(i);
        const float weight = talents.affinities.Weight(affinity);
        if (weight > best) {
            best = weight;
            expectedDominant = affinity;
        }
    }
    std::snprintf(detail, sizeof(detail),
                  "dominant %s with weight %.2f",
                  AffinityTypeName(talents.affinities.Dominant()),
                  static_cast<double>(best));
    report.Check(talents.affinities.Dominant() == expectedDominant
                     && expectedDominant != AffinityType::None,
                 "talent.fixture.dominant", detail);
}

// ---------------------------------------------------------------------------
// Character context
// ---------------------------------------------------------------------------

inline void RunCharacterContextChecks(ContextValidationReport& report,
                                     const CharacterContext& character)
{
    char detail[192];

    std::snprintf(detail, sizeof(detail),
                  "id %u name %.48s",
                  static_cast<unsigned>(character.identity.id),
                  character.identity.name.c_str());
    report.Check(character.identity.id != kInvalidGameplayId
                     && !character.identity.name.empty(),
                 "character.identity", detail);

    bool layeringOk = true;
    bool basesNonNegative = true;
    for (std::size_t i = 0; i < kAttributeCount; ++i) {
        const AttributeId id = static_cast<AttributeId>(i);
        const float base = character.attributes.Base(id);
        const float expected = (base + character.attributes.AdditiveModifier(id))
            * (1.0f + character.attributes.Multiplier(id));
        layeringOk = layeringOk
            && ContextNearlyEqual(character.attributes.Final(id),
                                  expected > 0.0f ? expected : 0.0f);
        basesNonNegative = basesNonNegative && base >= 0.0f;
    }
    report.Check(layeringOk && basesNonNegative, "character.attributes.layering",
                 "every final attribute equals its clamped layered value over a non-negative base");

    const float maxHealth = character.attributes.Final(AttributeId::Health);
    const float maxQi = character.attributes.Final(AttributeId::Qi);
    const float maxStamina = character.attributes.Final(AttributeId::Stamina);
    const bool resourcesOk = character.vitals.health >= 0.0f
        && character.vitals.health <= maxHealth + 1e-3f
        && character.vitals.qi >= 0.0f
        && character.vitals.qi <= maxQi + 1e-3f
        && character.vitals.stamina >= 0.0f
        && character.vitals.stamina <= maxStamina + 1e-3f;
    const bool normalizedOk = ContextInRange(character.vitals.mentalStability, 0.0f, 1.0f)
        && ContextInRange(character.vitals.fatigue, 0.0f, 1.0f)
        && ContextInRange(character.vitals.injury, 0.0f, 1.0f);
    const bool mentalOk = static_cast<std::size_t>(character.vitals.mentalState)
        < static_cast<std::size_t>(MentalState::Count);
    std::snprintf(detail, sizeof(detail),
                  "health %.0f/%.0f qi %.0f/%.0f stamina %.0f/%.0f, stability %.2f",
                  static_cast<double>(character.vitals.health),
                  static_cast<double>(maxHealth),
                  static_cast<double>(character.vitals.qi),
                  static_cast<double>(maxQi),
                  static_cast<double>(character.vitals.stamina),
                  static_cast<double>(maxStamina),
                  static_cast<double>(character.vitals.mentalStability));
    report.Check(resourcesOk && normalizedOk && mentalOk, "character.vitals.bounds", detail);

    const bool movementOk =
        static_cast<std::size_t>(character.movement.motion)
            < static_cast<std::size_t>(MotionState::Count)
        && std::isfinite(character.movement.speed) && character.movement.speed >= 0.0f
        && std::isfinite(character.movement.maxSpeed) && character.movement.maxSpeed >= 0.0f
        && (character.movement.maxSpeed <= 0.0f
            || character.movement.speed <= character.movement.maxSpeed + 1e-3f);
    const bool combatOk =
        static_cast<std::size_t>(character.combat.stance)
            < static_cast<std::size_t>(StanceState::Count)
        && character.combat.comboStep >= 0
        && std::isfinite(character.combat.guardStrength)
        && character.combat.guardStrength >= 0.0f
        && std::isfinite(character.combat.posture) && character.combat.posture >= 0.0f
        && std::isfinite(character.combat.poise) && character.combat.poise >= 0.0f;
    std::snprintf(detail, sizeof(detail),
                  "motion %s at %.2f of %.2f, stance %s, combo step %d",
                  MotionStateName(character.movement.motion),
                  static_cast<double>(character.movement.speed),
                  static_cast<double>(character.movement.maxSpeed),
                  StanceStateName(character.combat.stance),
                  character.combat.comboStep);
    report.Check(movementOk && combatOk, "character.movement_combat", detail);

    bool slotsOk = true;
    bool slotIdsUnique = true;
    int equippedSlots = 0;
    for (std::size_t i = 0; i < kEquipmentSlotCount; ++i) {
        const EquipmentItem& item = character.equipment.slots[i];
        slotsOk = slotsOk && item.durability >= 0 && item.durability <= 100
            && item.rarity >= 0;
        if (item.id != kInvalidGameplayId) {
            ++equippedSlots;
            slotsOk = slotsOk && !item.name.empty();
            for (std::size_t j = i + 1; j < kEquipmentSlotCount; ++j) {
                slotIdsUnique = slotIdsUnique
                    && item.id != character.equipment.slots[j].id;
            }
        }
    }
    std::snprintf(detail, sizeof(detail),
                  "%d equipped slots, durability within 0..100, ids unique",
                  equippedSlots);
    report.Check(slotsOk && slotIdsUnique, "character.equipment.slots", detail);

    const WeaponContext& weapon = character.equipment.weapon;
    const EquipmentItem& mainHand =
        character.equipment.slots[static_cast<std::size_t>(EquipmentSlot::MainHand)];
    const bool weaponOk =
        static_cast<std::size_t>(weapon.type) < static_cast<std::size_t>(WeaponType::Count)
        && std::isfinite(weapon.reach) && weapon.reach >= 0.0f
        && std::isfinite(weapon.attackPower) && weapon.attackPower >= 0.0f
        && weapon.grade >= 0
        && (mainHand.id == kInvalidGameplayId || mainHand.name == weapon.name);
    std::snprintf(detail, sizeof(detail),
                  "%s %.48s, reach %.2f, attack %.1f, main hand %.48s",
                  WeaponTypeName(weapon.type),
                  weapon.name.c_str(),
                  static_cast<double>(weapon.reach),
                  static_cast<double>(weapon.attackPower),
                  mainHand.name.c_str());
    report.Check(weaponOk, "character.equipment.weapon", detail);

    const InventoryContext& inventory = character.inventory;
    bool inventoryOk = inventory.spiritStones >= 0.0f
        && (inventory.capacity == 0
                ? inventory.entries.empty()
                : inventory.entries.size() <= static_cast<std::size_t>(inventory.capacity));
    bool itemIdsUnique = true;
    for (std::size_t i = 0; i < inventory.entries.size(); ++i) {
        const InventoryEntry& entry = inventory.entries[i];
        inventoryOk = inventoryOk && entry.id != kInvalidGameplayId
            && entry.quantity >= 1 && entry.rarity >= 0;
        for (std::size_t j = i + 1; j < inventory.entries.size(); ++j) {
            itemIdsUnique = itemIdsUnique && entry.id != inventory.entries[j].id;
        }
    }
    std::snprintf(detail, sizeof(detail),
                  "%d of %d entries, %d spirit stones",
                  static_cast<int>(inventory.entries.size()),
                  inventory.capacity,
                  static_cast<int>(inventory.spiritStones));
    report.Check(inventoryOk && itemIdsUnique, "character.inventory", detail);

    bool relationshipsOk = true;
    bool targetsUnique = true;
    for (std::size_t i = 0; i < character.relationships.entries.size(); ++i) {
        const RelationshipEntry& entry = character.relationships.entries[i];
        relationshipsOk = relationshipsOk && entry.target != kInvalidGameplayId
            && entry.target != character.identity.id && !entry.name.empty()
            && static_cast<std::size_t>(entry.kind)
                < static_cast<std::size_t>(RelationshipKind::Count);
        for (std::size_t j = i + 1; j < character.relationships.entries.size(); ++j) {
            targetsUnique = targetsUnique
                && entry.target != character.relationships.entries[j].target;
        }
    }
    std::snprintf(detail, sizeof(detail),
                  "%d relationships, targets non-zero, unique, and not self",
                  static_cast<int>(character.relationships.entries.size()));
    report.Check(relationshipsOk && targetsUnique, "character.relationships", detail);

    bool reputationOk = character.reputation.fame >= 0 && character.reputation.notoriety >= 0;
    bool factionIdsUnique = true;
    bool ownFactionListed = character.faction.id == kInvalidGameplayId;
    for (std::size_t i = 0; i < character.reputation.entries.size(); ++i) {
        const ReputationEntry& entry = character.reputation.entries[i];
        reputationOk = reputationOk && entry.faction != kInvalidGameplayId;
        ownFactionListed = ownFactionListed || entry.faction == character.faction.id;
        for (std::size_t j = i + 1; j < character.reputation.entries.size(); ++j) {
            factionIdsUnique = factionIdsUnique
                && entry.faction != character.reputation.entries[j].faction;
        }
    }
    std::snprintf(detail, sizeof(detail),
                  "%d standings, own faction listed: %s",
                  static_cast<int>(character.reputation.entries.size()),
                  ownFactionListed ? "yes" : "no");
    report.Check(reputationOk && factionIdsUnique && ownFactionListed,
                 "character.reputation", detail);

    bool achievementsOk = true;
    for (const AchievementRecord& achievement : character.achievements.achievements) {
        achievementsOk = achievementsOk && !achievement.name.empty()
            && ContextInRange(achievement.progress, 0.0f, 1.0f)
            && (!achievement.unlocked || achievement.progress >= 1.0f - 1e-4f);
    }
    std::snprintf(detail, sizeof(detail),
                  "%d achievements, progress within 0..1, unlocked implies complete",
                  static_cast<int>(character.achievements.achievements.size()));
    report.Check(achievementsOk, "character.achievements", detail);

    bool conditionsOk = true;
    for (const ConditionRecord& condition : character.conditions.conditions) {
        conditionsOk = conditionsOk && !condition.name.empty()
            && static_cast<std::size_t>(condition.severity)
                < static_cast<std::size_t>(ConditionSeverity::Count)
            && std::isfinite(condition.remainingSeconds) && condition.remainingSeconds >= 0.0f;
    }
    std::snprintf(detail, sizeof(detail), "%d conditions, valid severity and timers",
                  static_cast<int>(character.conditions.conditions.size()));
    report.Check(conditionsOk, "character.conditions", detail);

    bool effectsOk = true;
    bool effectIdsUnique = true;
    for (std::size_t i = 0; i < character.statusEffects.effects.size(); ++i) {
        const StatusEffectRecord& effect = character.statusEffects.effects[i];
        effectsOk = effectsOk && effect.id != kInvalidGameplayId && !effect.name.empty()
            && effect.stacks >= 1 && std::isfinite(effect.remainingSeconds)
            && effect.remainingSeconds >= 0.0f;
        for (std::size_t j = i + 1; j < character.statusEffects.effects.size(); ++j) {
            effectIdsUnique = effectIdsUnique
                && effect.id != character.statusEffects.effects[j].id;
        }
    }
    std::snprintf(detail, sizeof(detail),
                  "%d status effects, ids unique, stacks >= 1, timers >= 0",
                  static_cast<int>(character.statusEffects.effects.size()));
    report.Check(effectsOk && effectIdsUnique, "character.status_effects", detail);

    bool titlesTraitsOk = true;
    for (const TitleRecord& title : character.titles.titles) {
        titlesTraitsOk = titlesTraitsOk && !title.name.empty();
    }
    for (const TraitRecord& trait : character.traits.traits) {
        titlesTraitsOk = titlesTraitsOk && !trait.name.empty() && trait.grade >= 0
            && static_cast<std::size_t>(trait.kind)
                < static_cast<std::size_t>(TraitKind::Count);
    }
    std::snprintf(detail, sizeof(detail),
                  "%d titles, %d traits",
                  static_cast<int>(character.titles.titles.size()),
                  static_cast<int>(character.traits.traits.size()));
    report.Check(titlesTraitsOk, "character.titles_traits", detail);

    bool techniquesOk = true;
    bool techniqueIdsUnique = true;
    for (std::size_t i = 0; i < character.techniques.techniques.size(); ++i) {
        const TechniqueRecord& technique = character.techniques.techniques[i];
        techniquesOk = techniquesOk && technique.id != kInvalidGameplayId
            && !technique.name.empty() && technique.grade >= 0
            && static_cast<std::size_t>(technique.element)
                < static_cast<std::size_t>(ElementId::Count);
        for (std::size_t j = i + 1; j < character.techniques.techniques.size(); ++j) {
            techniqueIdsUnique = techniqueIdsUnique
                && technique.id != character.techniques.techniques[j].id;
        }
    }
    bool skillsOk = true;
    for (const SkillRecord& skill : character.skills.skills) {
        skillsOk = skillsOk && !skill.name.empty() && skill.level >= 1;
    }
    std::snprintf(detail, sizeof(detail),
                  "%d techniques, %d skills",
                  static_cast<int>(character.techniques.techniques.size()),
                  static_cast<int>(character.skills.skills.size()));
    report.Check(techniquesOk && techniqueIdsUnique && skillsOk,
                 "character.techniques_skills", detail);

    bool journalOk = true;
    for (const JournalEntry& entry : character.journal.entries) {
        journalOk = journalOk && !entry.title.empty() && !entry.body.empty();
    }
    std::snprintf(detail, sizeof(detail), "%d journal entries, titled and non-empty",
                  static_cast<int>(character.journal.entries.size()));
    report.Check(journalOk, "character.journal", detail);

    const StatisticsContext& statistics = character.statistics;
    const bool statisticsOk = statistics.battlesWon >= 0 && statistics.battlesLost >= 0
        && statistics.enemiesDefeated >= 0 && statistics.techniquesUsed >= 0
        && std::isfinite(statistics.distanceTraveled) && statistics.distanceTraveled >= 0.0f
        && std::isfinite(statistics.cultivationTime) && statistics.cultivationTime >= 0.0f;
    std::snprintf(detail, sizeof(detail),
                  "battles %d won, %d lost, %.0f m travelled",
                  statistics.battlesWon,
                  statistics.battlesLost,
                  static_cast<double>(statistics.distanceTraveled));
    report.Check(statisticsOk, "character.statistics", detail);

    const CharacterContext fresh = MakeDefaultCharacterContext(9, "Probe");
    const CharacterContext unnamed = MakeDefaultCharacterContext(4, nullptr);
    const CharacterContext blank = MakeDefaultCharacterContext(5, "");
    bool freshOk = fresh.identity.id == 9 && fresh.identity.name == "Probe"
        && fresh.vitals.health == fresh.attributes.Final(AttributeId::Health)
        && fresh.vitals.qi == fresh.attributes.Final(AttributeId::Qi)
        && fresh.vitals.stamina == fresh.attributes.Final(AttributeId::Stamina)
        && fresh.cultivation.realm == RealmId::Mortal
        && fresh.cultivation.stage == RealmStage::Uninitiated
        && fresh.dantian.capacity == 0.0f
        && fresh.meridians.OpenedCount() == 0
        && fresh.talents.talents.empty()
        && fresh.talents.bloodlines.empty()
        && fresh.talents.constitutions.empty()
        && fresh.inventory.entries.empty()
        && fresh.relationships.entries.empty()
        && fresh.reputation.entries.empty()
        && fresh.titles.titles.empty()
        && fresh.achievements.achievements.empty()
        && fresh.conditions.conditions.empty()
        && fresh.statusEffects.effects.empty()
        && fresh.traits.traits.empty()
        && fresh.techniques.techniques.empty()
        && fresh.skills.skills.empty()
        && fresh.journal.entries.empty()
        && unnamed.identity.name == "Unnamed"
        && blank.identity.name == "Unnamed";
    report.Check(freshOk, "character.default_context",
                 "a default context is empty, Mortal, and syncs vitals from attributes");
}

// ---------------------------------------------------------------------------
// Gameplay context container
// ---------------------------------------------------------------------------

inline void RunGameplayContextChecks(ContextValidationReport& report)
{
    char detail[192];

    GameplayContext context;
    const bool initial = context.CharacterCount() == 1
        && context.PlayerCharacterId() == 1
        && context.Player().identity.id == 1
        && context.Find(1) == &context.Player();
    std::snprintf(detail, sizeof(detail),
                  "%d character, player id %u",
                  static_cast<int>(context.CharacterCount()),
                  static_cast<unsigned>(context.PlayerCharacterId()));
    report.Check(initial, "context.default", detail);

    GameplayContext coerced(0);
    report.Check(coerced.PlayerCharacterId() == 1,
                 "context.invalid_player_id",
                 "player id 0 is coerced to 1");

    CharacterContext& added = context.AddCharacter(2, "Probe Two");
    CharacterContext* found = context.Find(2);
    const bool addOk = context.CharacterCount() == 2 && found == &added
        && added.identity.name == "Probe Two";
    CharacterContext& duplicate = context.AddCharacter(2, "Duplicate");
    const bool duplicateOk = &duplicate == &added
        && duplicate.identity.name == "Probe Two"
        && context.CharacterCount() == 2;
    std::snprintf(detail, sizeof(detail),
                  "add returns the new context, duplicate add returns the existing one (%d characters)",
                  static_cast<int>(context.CharacterCount()));
    report.Check(addOk && duplicateOk, "context.add_lookup", detail);

    const bool missingOk = context.Find(99) == nullptr
        && static_cast<const GameplayContext&>(context).Find(99) == nullptr;
    report.Check(missingOk, "context.missing_id",
                 "an unknown id resolves to null through both overloads");

    const bool switchOk = context.SetPlayerCharacter(2)
        && context.PlayerCharacterId() == 2
        && context.Player().identity.id == 2;
    const bool rejectOk = !context.SetPlayerCharacter(99)
        && context.PlayerCharacterId() == 2;
    report.Check(switchOk && rejectOk, "context.player_switch",
                 "switching to a registered id works and an unknown id is rejected");
    context.SetPlayerCharacter(1);

    CharacterContext* stable = context.Find(2);
    context.AddCharacter(3, "Probe Three");
    const bool stableOk = context.Find(2) == stable
        && stable->identity.name == "Probe Two";
    report.Check(stableOk, "context.stable_reference",
                 "adding a character does not invalidate an earlier reference");

    const bool protectOk = !context.RemoveCharacter(1) && context.Find(1) != nullptr;
    const bool removeOk = context.RemoveCharacter(3) && context.Find(3) == nullptr
        && context.CharacterCount() == 2;
    const bool absentOk = !context.RemoveCharacter(3);
    std::snprintf(detail, sizeof(detail),
                  "player protected: %s, removal works, repeat removal rejected",
                  protectOk ? "yes" : "no");
    report.Check(protectOk && removeOk && absentOk, "context.remove", detail);
}

// ---------------------------------------------------------------------------
// Digest of the seeded character's key fields
// ---------------------------------------------------------------------------

inline void FeedCharacterDigest(ContextValidationReport& report,
                                const CharacterContext& character)
{
    report.Feed("identity.id", static_cast<std::uint32_t>(character.identity.id));
    report.Feed("identity.name", character.identity.name.c_str());
    report.Feed("identity.title", character.identity.title.c_str());

    for (std::size_t i = 0; i < kAttributeCount; ++i) {
        const AttributeId id = static_cast<AttributeId>(i);
        const AttributeDefinition& definition = GetAttributeDefinition(id);
        report.Feed(definition.abbreviation, character.attributes.Base(id));
        report.Feed(definition.abbreviation, character.attributes.Final(id));
    }

    report.Feed("vitals.health", character.vitals.health);
    report.Feed("vitals.qi", character.vitals.qi);
    report.Feed("vitals.stamina", character.vitals.stamina);
    report.Feed("vitals.mentalState", static_cast<int>(character.vitals.mentalState));
    report.Feed("vitals.stability", character.vitals.mentalStability);
    report.Feed("vitals.fatigue", character.vitals.fatigue);
    report.Feed("vitals.injury", character.vitals.injury);

    const CultivationState& cultivation = character.cultivation;
    report.Feed("cultivation.realm", static_cast<int>(cultivation.realm));
    report.Feed("cultivation.stage", static_cast<int>(cultivation.stage));
    report.Feed("cultivation.experience", cultivation.experience);
    report.Feed("cultivation.progress", cultivation.breakthroughProgress);
    report.Feed("cultivation.chance", cultivation.breakthroughChance);
    report.Feed("cultivation.foundation", cultivation.foundationQuality);
    report.Feed("cultivation.qiCapacity", cultivation.qiCapacity);
    report.Feed("cultivation.qiRecovery", cultivation.qiRecovery);
    report.Feed("cultivation.bottleneck", static_cast<int>(cultivation.bottleneck));
    report.Feed("cultivation.method", cultivation.method.id.c_str());
    report.Feed("dantian.capacity", character.dantian.capacity);
    report.Feed("dantian.fill", character.dantian.fill);
    report.Feed("dantian.purity", character.dantian.purity);
    report.Feed("dantian.grade", character.dantian.grade);
    report.Feed("meridians.opened", character.meridians.OpenedCount());
    report.Feed("meridians.openness", character.meridians.AverageOpenness());

    report.Feed("talents.count", static_cast<int>(character.talents.talents.size()));
    report.Feed("talents.bloodlines", static_cast<int>(character.talents.bloodlines.size()));
    report.Feed("talents.constitutions", static_cast<int>(character.talents.constitutions.size()));
    for (std::size_t i = 0; i < kAffinityCount; ++i) {
        const AffinityType affinity = static_cast<AffinityType>(i);
        report.Feed(AffinityTypeName(affinity), character.talents.affinities.Weight(affinity));
    }

    report.Feed("equipment.weapon.attack", character.equipment.weapon.attackPower);
    report.Feed("equipment.weapon.reach", character.equipment.weapon.reach);
    report.Feed("equipment.weapon.grade", character.equipment.weapon.grade);
    for (std::size_t i = 0; i < kEquipmentSlotCount; ++i) {
        const EquipmentItem& item = character.equipment.slots[i];
        report.Feed("equipment.slot.id", static_cast<std::uint32_t>(item.id));
        report.Feed("equipment.slot.durability", item.durability);
    }

    report.Feed("inventory.entries", static_cast<int>(character.inventory.entries.size()));
    report.Feed("inventory.capacity", character.inventory.capacity);
    report.Feed("inventory.spiritStones", character.inventory.spiritStones);
    report.Feed("relationships.count", static_cast<int>(character.relationships.entries.size()));
    for (const RelationshipEntry& entry : character.relationships.entries) {
        report.Feed("relationship.affinity", entry.affinity);
        report.Feed("relationship.trust", entry.trust);
    }
    report.Feed("reputation.fame", character.reputation.fame);
    report.Feed("reputation.notoriety", character.reputation.notoriety);
    report.Feed("reputation.count", static_cast<int>(character.reputation.entries.size()));
    report.Feed("titles.count", static_cast<int>(character.titles.titles.size()));
    report.Feed("achievements.count", static_cast<int>(character.achievements.achievements.size()));
    report.Feed("conditions.count", static_cast<int>(character.conditions.conditions.size()));
    report.Feed("statusEffects.count", static_cast<int>(character.statusEffects.effects.size()));
    report.Feed("traits.count", static_cast<int>(character.traits.traits.size()));
    report.Feed("techniques.count", static_cast<int>(character.techniques.techniques.size()));
    report.Feed("skills.count", static_cast<int>(character.skills.skills.size()));
    report.Feed("journal.count", static_cast<int>(character.journal.entries.size()));
    report.Feed("statistics.battlesWon", character.statistics.battlesWon);
    report.Feed("statistics.battlesLost", character.statistics.battlesLost);
    report.Feed("statistics.enemiesDefeated", character.statistics.enemiesDefeated);
    report.Feed("statistics.techniquesUsed", character.statistics.techniquesUsed);
    report.Feed("statistics.distance", character.statistics.distanceTraveled);
    report.Feed("statistics.cultivationTime", character.statistics.cultivationTime);
}

// ---------------------------------------------------------------------------
// Gameplay UI
// ---------------------------------------------------------------------------

inline void RunGameplayUiChecks(ContextValidationReport& report,
                               GameplayUi& ui,
                               const GameplayUiView& view,
                               const GameplayUiView& bareView)
{
    char detail[192];

    const GameplayUiConfig& config = ui.Config();
    report.Check(config.sheetToggleKey == KEY_TAB
                     && config.developerOverlayToggleKey == KEY_F3
                     && config.preferredWindowWidth > 0.0f
                     && config.preferredWindowHeight > 0.0f
                     && config.sidebarWidth > 0.0f,
                 "ui.config.defaults",
                 "Tab opens the sheet, F3 opens the developer overlay, layout sizes are positive");

    GameplayPanelRegistry registry;
    RegisterDefaultGameplayPanels(registry);
    const std::vector<GameplayPanelDescriptor>& descriptors = registry.Descriptors();

    bool idsMatch = true;
    bool titlesOk = true;
    bool drawOk = true;
    bool categoriesOk = true;
    bool developerSetOk = true;
    for (const GameplayPanelDescriptor& descriptor : descriptors) {
        idsMatch = idsMatch && registry.Find(descriptor.id) == &descriptor
            && static_cast<std::size_t>(descriptor.id) < kGameplayPanelCount;
        titlesOk = titlesOk && descriptor.title != nullptr && descriptor.title[0] != '\0';
        drawOk = drawOk && descriptor.draw != nullptr;
        categoriesOk = categoriesOk
            && static_cast<std::size_t>(descriptor.category) < kPanelCategoryCount;
        const bool expectedDeveloper = descriptor.id == PanelId::Debug
            || descriptor.id == PanelId::DeveloperInspector;
        developerSetOk = developerSetOk && descriptor.developerOnly == expectedDeveloper;
    }
    bool exactlyOnce = true;
    for (std::size_t i = 0; i < kGameplayPanelCount; ++i) {
        int matches = 0;
        for (const GameplayPanelDescriptor& descriptor : descriptors) {
            if (static_cast<std::size_t>(descriptor.id) == i) {
                ++matches;
            }
        }
        exactlyOnce = exactlyOnce && matches == 1;
    }
    std::snprintf(detail, sizeof(detail), "%d registered panels, each PanelId exactly once",
                  static_cast<int>(descriptors.size()));
    report.Check(descriptors.size() == kGameplayPanelCount && idsMatch && titlesOk
                     && drawOk && exactlyOnce,
                 "ui.registry.complete", detail);

    bool everyCategoryUsed = true;
    for (std::size_t c = 0; c < kPanelCategoryCount; ++c) {
        const PanelCategory category = static_cast<PanelCategory>(c);
        bool used = false;
        for (const GameplayPanelDescriptor& descriptor : descriptors) {
            used = used || descriptor.category == category;
        }
        const char* name = PanelCategoryName(category);
        everyCategoryUsed = everyCategoryUsed && used && name != nullptr
            && std::strcmp(name, "UNKNOWN") != 0;
    }
    report.Check(categoriesOk && developerSetOk && everyCategoryUsed,
                 "ui.registry.categories",
                 "every category is named and populated; only Debug and Developer Inspector are developer-only");

    ui.SetSheetVisible(false);
    ui.SetDeveloperOverlayVisible(false);
    const bool initiallyHidden =
        !ui.SheetVisible() && !ui.CapturesGameplayInput() && !ui.ConsumesMouseWheel();
    ui.ToggleSheet();
    const bool sheetOpened =
        ui.SheetVisible() && ui.CapturesGameplayInput() && ui.ConsumesMouseWheel();
    ui.ToggleDeveloperOverlay();
    const bool overlayWhileSheet = ui.DeveloperOverlayVisible();
    ui.ToggleSheet();
    const bool sheetClosed =
        !ui.SheetVisible() && !ui.CapturesGameplayInput() && ui.ConsumesMouseWheel();
    ui.ToggleDeveloperOverlay();
    const bool overlayClosed = !ui.DeveloperOverlayVisible() && !ui.ConsumesMouseWheel();
    std::snprintf(detail, sizeof(detail),
                  "hidden %s, sheet captures, overlay does not capture, wheel %s",
                  initiallyHidden ? "ok" : "broken",
                  overlayClosed ? "released" : "stuck");
    report.Check(initiallyHidden && sheetOpened && overlayWhileSheet && sheetClosed
                     && overlayClosed,
                 "ui.input.policy", detail);

    ui.SetActivePanel(PanelId::Character);
    ui.SetActivePanel(PanelId::Count);
    const bool invalidIgnored = ui.ActivePanel() == PanelId::Character;
    ui.SetActivePanel(PanelId::Cultivation);
    const bool validAccepted = ui.ActivePanel() == PanelId::Cultivation;
    report.Check(invalidIgnored && validAccepted, "ui.input.panel_selection",
                 "an invalid panel id is ignored and a valid one is accepted");

    ui.SetSheetVisible(true);
    ui.SetActivePanel(PanelId::Character);
    std::array<bool, kGameplayPanelCount> visited{};
    visited[0] = true;
    bool walkUnique = true;
    for (int step = 0; step + 1 < static_cast<int>(kGameplayPanelCount); ++step) {
        UiInputState input{};
        input.mousePosition = {-1.0f, -1.0f};
        input.listStep = 1;
        ui.HandleInput(input);
        const std::size_t index = static_cast<std::size_t>(ui.ActivePanel());
        walkUnique = walkUnique && index < visited.size() && !visited[index];
        visited[index] = true;
    }
    bool walkComplete = walkUnique;
    for (const bool seen : visited) {
        walkComplete = walkComplete && seen;
    }
    UiInputState wrapInput{};
    wrapInput.mousePosition = {-1.0f, -1.0f};
    wrapInput.listStep = 1;
    ui.HandleInput(wrapInput);
    const bool wrapsForward = ui.ActivePanel() == PanelId::Character;
    wrapInput.listStep = -1;
    ui.HandleInput(wrapInput);
    const bool wrapsBackward = ui.ActivePanel() == PanelId::DeveloperInspector;
    std::snprintf(detail, sizeof(detail),
                  "visited %d of %d panels, wraps forward %s, backward %s",
                  static_cast<int>(kGameplayPanelCount),
                  static_cast<int>(kGameplayPanelCount),
                  wrapsForward ? "yes" : "no",
                  wrapsBackward ? "yes" : "no");
    report.Check(walkComplete && wrapsForward && wrapsBackward,
                 "ui.input.keyboard_walk", detail);

    // Every panel's content is laid out through its own draw entry point with
    // the real font set. Content height is deterministic layout math, so it is
    // a stable digest input (unlike rasterized pixels).
    std::array<float, kGameplayPanelCount> contentHeights{};
    BeginDrawing();
    ClearBackground({38, 47, 62, 255});
    {
        const UiTheme theme{};
        for (std::size_t i = 0; i < descriptors.size() && i < contentHeights.size(); ++i) {
            if (descriptors[i].draw == nullptr) {
                continue;
            }
            UiCanvas canvas({0.0f, 0.0f, 900.0f, 600.0f}, theme, ui.Fonts(), 0.0f);
            descriptors[i].draw(view, canvas);
            contentHeights[i] = canvas.ContentHeight();
        }
    }
    EndDrawing();

    float minimumHeight = contentHeights[0];
    float maximumHeight = contentHeights[0];
    bool heightsOk = true;
    for (const float height : contentHeights) {
        heightsOk = heightsOk && height > 0.0f;
        minimumHeight = std::min(minimumHeight, height);
        maximumHeight = std::max(maximumHeight, height);
    }
    std::snprintf(detail, sizeof(detail),
                  "%d panels laid out, content height %.0f .. %.0f",
                  static_cast<int>(descriptors.size()),
                  static_cast<double>(minimumHeight),
                  static_cast<double>(maximumHeight));
    report.Check(heightsOk, "ui.panel.content", detail);
    for (std::size_t i = 0; i < descriptors.size() && i < contentHeights.size(); ++i) {
        report.Feed("ui.panel.id", static_cast<std::uint32_t>(descriptors[i].id));
        report.Feed("ui.panel.height",
                    static_cast<std::uint32_t>(contentHeights[i] * 100.0f + 0.5f));
    }

    // Render every panel through the real sheet window. A crash fails the
    // run; distinct sampled signatures prove each panel drew its own content.
    ui.SetSheetVisible(true);
    ui.SetDeveloperOverlayVisible(false);
    std::array<std::uint32_t, kGameplayPanelCount> panelSignatures{};
    int minimumDistinctColors = 1 << 30;
    for (std::size_t i = 0; i < kGameplayPanelCount; ++i) {
        ui.SetActivePanel(static_cast<PanelId>(i));
        BeginDrawing();
        ClearBackground({38, 47, 62, 255});
        ui.Draw(view);
        const ContextFrameSignature signature = CaptureFrameSignature();
        EndDrawing();
        panelSignatures[i] = signature.hash;
        minimumDistinctColors = std::min(minimumDistinctColors, signature.distinctColors);
    }
    bool signaturesDistinct = true;
    for (std::size_t a = 0; a < panelSignatures.size(); ++a) {
        for (std::size_t b = a + 1; b < panelSignatures.size(); ++b) {
            signaturesDistinct = signaturesDistinct
                && panelSignatures[a] != panelSignatures[b];
        }
    }
    std::snprintf(detail, sizeof(detail),
                  "%d panels rendered, signatures distinct: %s, minimum %d sampled colors",
                  static_cast<int>(kGameplayPanelCount),
                  signaturesDistinct ? "yes" : "no",
                  minimumDistinctColors);
    report.Check(signaturesDistinct && minimumDistinctColors > 8,
                 "ui.panel.render", detail);

    // The wheel scrolls the sheet content and the reverse wheel restores the
    // exact top frame (clamped offsets are exact).
    ui.SetActivePanel(PanelId::Cultivation);
    UiInputState wheel{};
    wheel.mousePosition = {640.0f, 360.0f};
    BeginDrawing();
    ClearBackground({38, 47, 62, 255});
    ui.Draw(view);
    const ContextFrameSignature sheetTop = CaptureFrameSignature();
    EndDrawing();
    wheel.wheelDelta = -1000.0f;
    ui.HandleInput(wheel);
    BeginDrawing();
    ClearBackground({38, 47, 62, 255});
    ui.Draw(view);
    const ContextFrameSignature sheetScrolled = CaptureFrameSignature();
    EndDrawing();
    wheel.wheelDelta = 1000.0f;
    ui.HandleInput(wheel);
    BeginDrawing();
    ClearBackground({38, 47, 62, 255});
    ui.Draw(view);
    const ContextFrameSignature sheetRestored = CaptureFrameSignature();
    EndDrawing();
    const bool sheetScrolls = sheetScrolled.hash != sheetTop.hash;
    const bool sheetRestores = sheetRestored.hash == sheetTop.hash;
    std::snprintf(detail, sizeof(detail),
                  "scrolled frame changed: %s, reverse wheel restored: %s",
                  sheetScrolls ? "yes" : "no",
                  sheetRestores ? "yes" : "no");
    report.Check(sheetScrolls && sheetRestores, "ui.input.wheel_scroll", detail);

    // Developer overlay: draws standalone, scrolls, restores, and is
    // suppressed while the sheet is open.
    ui.SetSheetVisible(false);
    ui.SetDeveloperOverlayVisible(false);
    BeginDrawing();
    ClearBackground({38, 47, 62, 255});
    const ContextFrameSignature emptyFrame = CaptureFrameSignature();
    EndDrawing();
    ui.SetDeveloperOverlayVisible(true);
    BeginDrawing();
    ClearBackground({38, 47, 62, 255});
    ui.DrawDeveloperOverlay(view);
    const ContextFrameSignature overlayFrame = CaptureFrameSignature();
    EndDrawing();
    wheel.wheelDelta = -1000.0f;
    ui.HandleInput(wheel);
    BeginDrawing();
    ClearBackground({38, 47, 62, 255});
    ui.DrawDeveloperOverlay(view);
    const ContextFrameSignature overlayScrolled = CaptureFrameSignature();
    EndDrawing();
    wheel.wheelDelta = 1000.0f;
    ui.HandleInput(wheel);
    BeginDrawing();
    ClearBackground({38, 47, 62, 255});
    ui.DrawDeveloperOverlay(view);
    const ContextFrameSignature overlayRestored = CaptureFrameSignature();
    EndDrawing();
    const bool overlayDrawn = overlayFrame.hash != emptyFrame.hash;
    const bool overlayScrolls = overlayScrolled.hash != overlayFrame.hash;
    const bool overlayRestores = overlayRestored.hash == overlayFrame.hash;
    std::snprintf(detail, sizeof(detail),
                  "drawn: %s, scrolled: %s, restored: %s",
                  overlayDrawn ? "yes" : "no",
                  overlayScrolls ? "yes" : "no",
                  overlayRestores ? "yes" : "no");
    report.Check(overlayDrawn && overlayScrolls && overlayRestores,
                 "ui.overlay.render", detail);

    ui.SetSheetVisible(true);
    ui.SetActivePanel(PanelId::Character);
    ui.SetDeveloperOverlayVisible(true);
    BeginDrawing();
    ClearBackground({38, 47, 62, 255});
    ui.Draw(view);
    const ContextFrameSignature sheetWithOverlay = CaptureFrameSignature();
    EndDrawing();
    ui.SetDeveloperOverlayVisible(false);
    BeginDrawing();
    ClearBackground({38, 47, 62, 255});
    ui.Draw(view);
    const ContextFrameSignature sheetWithoutOverlay = CaptureFrameSignature();
    EndDrawing();
    report.Check(sheetWithOverlay.hash == sheetWithoutOverlay.hash,
                 "ui.overlay.suppressed",
                 "the developer overlay does not draw over the open sheet");

    // Panels must tolerate a view without live presentation pointers.
    ui.SetActivePanel(PanelId::Debug);
    BeginDrawing();
    ClearBackground({38, 47, 62, 255});
    ui.Draw(view);
    const ContextFrameSignature debugLive = CaptureFrameSignature();
    EndDrawing();
    BeginDrawing();
    ClearBackground({38, 47, 62, 255});
    ui.Draw(bareView);
    const ContextFrameSignature debugBare = CaptureFrameSignature();
    EndDrawing();
    report.Check(debugLive.hash != debugBare.hash, "ui.panel.bare_view",
                 "the debug panel renders a distinct placeholders-only frame when presentation data is absent");
}

// ---------------------------------------------------------------------------
// Report export and the --auto-context entry point
// ---------------------------------------------------------------------------

inline bool WriteContextValidationReport(const ContextValidationReport& report,
                                        const char* outputDirectory)
{
    if (outputDirectory == nullptr || outputDirectory[0] == '\0') {
        return false;
    }
    if (!DirectoryExists(outputDirectory)) {
        MakeDirectory(outputDirectory);
    }
    if (!DirectoryExists(outputDirectory)) {
        return false;
    }

    char path[512];
    std::snprintf(path, sizeof(path), "%.480s/context.md", outputDirectory);
    FILE* file = std::fopen(path, "w");
    if (file == nullptr) {
        return false;
    }

    std::fprintf(file, "# Gameplay Context Validation Report\n\n");
    std::fprintf(file, "- Mode: hidden, fixed-step, programmatic (no desktop input)\n");
    std::fprintf(file, "- Subject: wuxia gameplay context layer and GameplayUi\n");
    std::fprintf(file, "- Checks: %d total, %d passed, %d failed\n",
                 static_cast<int>(report.Count()),
                 report.Passed(),
                 report.Failed());
    std::fprintf(file, "- Result: %s\n", report.Failed() == 0 ? "PASS" : "FAIL");
    std::fprintf(file,
                 "- Final-state digest: 0x%08X (FNV-1a over context fields, UI layout, and check results)\n",
                 static_cast<unsigned>(report.Digest()));

    std::fprintf(file, "\n## Checks\n\n");
    std::fprintf(file, "| # | Check | Result | Detail |\n");
    std::fprintf(file, "| --- | --- | --- | --- |\n");
    for (std::size_t i = 0; i < report.Count(); ++i) {
        const ContextValidationReport::Entry& entry = report.At(i);
        std::fprintf(file, "| %d | %s | %s | %s |\n",
                     static_cast<int>(i + 1),
                     entry.name,
                     entry.passed ? "PASS" : "FAIL",
                     entry.detail);
    }

    std::fprintf(file, "\n## Summary\n\n");
    std::fprintf(file, "- Passed: %d\n", report.Passed());
    std::fprintf(file, "- Failed: %d\n", report.Failed());
    if (report.Failed() > 0) {
        std::fprintf(file, "- Failed checks:");
        for (std::size_t i = 0; i < report.Count(); ++i) {
            const ContextValidationReport::Entry& entry = report.At(i);
            if (!entry.passed) {
                std::fprintf(file, " %s", entry.name);
            }
        }
        std::fprintf(file, "\n");
    }
    std::fprintf(file, "- Determinism: the digest depends only on fixed context data, "
                       "UI layout math, and check outcomes, never on wall-clock time or rasterization.\n");

    std::fclose(file);
    return true;
}

// Runs the full context + UI validation suite and exports the report. Returns
// the process exit code: 0 all checks pass, 1 check failures, 2 setup/export
// errors.
inline int RunGameplayContextAutomation(GameplayContext& context,
                                       GameplayUi& ui,
                                       const PlayerRenderSnapshot& snapshot,
                                       const CombatPresentationInput& combatInput,
                                       const CharacterDebugFrame& debugFrame,
                                       const char* outputDirectory)
{
    ContextValidationReport report;

    const CharacterContext* player = context.Find(context.PlayerCharacterId());
    report.Check(player != nullptr, "context.session_player",
                 "the session player character resolves by id");

    const CharacterContext fallback;
    const CharacterContext& character = player != nullptr ? *player : fallback;

    if (player != nullptr) {
        RunAttributeContextChecks(report);
        RunCultivationContextChecks(report, character);
        RunTalentContextChecks(report, character.talents);
        RunCharacterContextChecks(report, character);
        FeedCharacterDigest(report, character);
    }
    RunGameplayContextChecks(report);

    const GameplayUiView view{character, &snapshot, &combatInput, &debugFrame};
    const GameplayUiView bareView{character, nullptr, nullptr, nullptr};
    RunGameplayUiChecks(report, ui, view, bareView);

    int exitCode = 0;
    if (!WriteContextValidationReport(report, outputDirectory)) {
        exitCode = 2;
    } else if (report.Failed() > 0) {
        exitCode = 1;
    }

    std::printf("auto-context: %d checks, %d passed, %d failed, digest 0x%08X\n",
                static_cast<int>(report.Count()),
                report.Passed(),
                report.Failed(),
                static_cast<unsigned>(report.Digest()));
    for (std::size_t i = 0; i < report.Count(); ++i) {
        const ContextValidationReport::Entry& entry = report.At(i);
        if (!entry.passed) {
            std::printf("  FAIL %s: %s\n", entry.name, entry.detail);
        }
    }
    std::printf("auto-context: %s\n",
                exitCode == 0 ? "PASS" : (exitCode == 1 ? "FAIL" : "SETUP ERROR"));
    std::fflush(stdout);
    return exitCode;
}
