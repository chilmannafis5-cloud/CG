#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "AttributeContext.hpp"
#include "CultivationContext.hpp"
#include "GameplayTypes.hpp"
#include "TalentContext.hpp"

// Character-scoped context aggregate. It is pure data: no simulation, no
// rendering, no input, no UI. Gameplay systems populate and mutate it; UI and
// tooling consume it through const references.

struct CharacterIdentity {
    CharacterId id = 0;
    std::string name = "Unnamed";
    std::string title;
    std::string origin;
    std::string profession;
    int age = 0;
    std::string description;
};

enum class MotionState : std::uint8_t {
    Idle = 0,
    Walk,
    Run,
    Sprint,
    Airborne,
    Dodge,
    Landing,
    Stagger,
    Count
};

const char* MotionStateName(MotionState state);

enum class StanceState : std::uint8_t {
    Neutral = 0,
    Ready,
    Guard,
    Attack,
    Evade,
    Recovery,
    Stagger,
    Count
};

const char* StanceStateName(StanceState state);

struct MovementContext {
    MotionState motion = MotionState::Idle;
    float speed = 0.0f;
    float maxSpeed = 0.0f;
    bool grounded = true;
    bool sprinting = false;
    bool dodging = false;
};

struct CombatContext {
    StanceState stance = StanceState::Neutral;
    bool inCombat = false;
    bool guardActive = false;
    float guardStrength = 0.0f;
    bool guardBroken = false;
    float posture = 0.0f;
    float poise = 0.0f;
    int comboStep = 0;
    std::string lastAction;
};

enum class EquipmentSlot : std::uint8_t {
    MainHand = 0,
    OffHand,
    Head,
    Chest,
    Hands,
    Legs,
    Feet,
    Accessory,
    Count
};

inline constexpr std::size_t kEquipmentSlotCount = static_cast<std::size_t>(EquipmentSlot::Count);

const char* EquipmentSlotName(EquipmentSlot slot);

enum class WeaponType : std::uint8_t {
    None = 0,
    Sword,
    Saber,
    Spear,
    Staff,
    Fan,
    Whip,
    HiddenWeapon,
    Count
};

const char* WeaponTypeName(WeaponType type);

struct EquipmentItem {
    ItemId id = 0;
    std::string name;
    int rarity = 0;
    int durability = 100;
};

struct WeaponContext {
    std::string name;
    WeaponType type = WeaponType::None;
    int grade = 0;
    float reach = 0.0f;
    float attackPower = 0.0f;
    ElementId element = ElementId::Neutral;
};

struct EquipmentContext {
    std::array<EquipmentItem, kEquipmentSlotCount> slots{};
    WeaponContext weapon{};
};

enum class ItemCategory : std::uint8_t {
    Consumable = 0,
    Material,
    Weapon,
    Armor,
    TechniqueManual,
    Quest,
    Currency,
    Miscellaneous,
    Count
};

const char* ItemCategoryName(ItemCategory category);

struct InventoryEntry {
    ItemId id = 0;
    std::string name;
    ItemCategory category = ItemCategory::Miscellaneous;
    int quantity = 1;
    int rarity = 0;
};

struct InventoryContext {
    std::vector<InventoryEntry> entries;
    int capacity = 0;
    float spiritStones = 0.0f;
};

enum class RelationshipKind : std::uint8_t {
    Ally = 0,
    Friend,
    Rival,
    Enemy,
    Family,
    Mentor,
    Disciple,
    Unknown,
    Count
};

const char* RelationshipKindName(RelationshipKind kind);

struct RelationshipEntry {
    CharacterId target = 0;
    std::string name;
    RelationshipKind kind = RelationshipKind::Unknown;
    int affinity = 0;
    int trust = 0;
};

struct RelationshipContext {
    std::vector<RelationshipEntry> entries;
};

struct FactionContext {
    FactionId id = 0;
    std::string name;
    std::string role;
    std::string rank;
};

struct ReputationEntry {
    FactionId faction = 0;
    std::string name;
    int standing = 0;
};

struct ReputationContext {
    std::vector<ReputationEntry> entries;
    int fame = 0;
    int notoriety = 0;
};

struct TitleRecord {
    std::string name;
    std::string description;
    bool active = false;
};

struct TitleContext {
    std::vector<TitleRecord> titles;
};

struct AchievementRecord {
    std::string name;
    std::string description;
    bool unlocked = false;
    float progress = 0.0f;
};

struct AchievementContext {
    std::vector<AchievementRecord> achievements;
};

enum class ConditionSeverity : std::uint8_t {
    Minor = 0,
    Moderate,
    Severe,
    Critical,
    Count
};

const char* ConditionSeverityName(ConditionSeverity severity);

struct ConditionRecord {
    std::string name;
    std::string description;
    ConditionSeverity severity = ConditionSeverity::Minor;
    float remainingSeconds = 0.0f;
};

struct ConditionContext {
    std::vector<ConditionRecord> conditions;
};

struct StatusEffectRecord {
    StatusEffectId id = 0;
    std::string name;
    std::string description;
    int stacks = 1;
    float remainingSeconds = 0.0f;
    bool harmful = true;
};

struct StatusEffectContext {
    std::vector<StatusEffectRecord> effects;
};

enum class TraitKind : std::uint8_t {
    Innate = 0,
    Acquired,
    Curse,
    Blessing,
    Count
};

const char* TraitKindName(TraitKind kind);

struct TraitRecord {
    std::string name;
    std::string description;
    TraitKind kind = TraitKind::Innate;
    int grade = 0;
};

struct TraitContext {
    std::vector<TraitRecord> traits;
};

struct TechniqueRecord {
    TechniqueId id = 0;
    std::string name;
    std::string description;
    ElementId element = ElementId::Neutral;
    int grade = 0;
    bool equipped = false;
};

struct TechniqueContext {
    std::vector<TechniqueRecord> techniques;
};

struct SkillRecord {
    std::string name;
    std::string description;
    int level = 1;
};

struct SkillContext {
    std::vector<SkillRecord> skills;
};

struct JournalEntry {
    std::string title;
    std::string body;
    bool completed = false;
};

struct JournalContext {
    std::vector<JournalEntry> entries;
};

struct StatisticsContext {
    int battlesWon = 0;
    int battlesLost = 0;
    int enemiesDefeated = 0;
    int techniquesUsed = 0;
    float distanceTraveled = 0.0f;
    float cultivationTime = 0.0f;
};

struct CharacterContext {
    CharacterIdentity identity;
    AttributeSet attributes;
    VitalsContext vitals;
    CultivationState cultivation;
    TalentContext talents;
    MovementContext movement;
    CombatContext combat;
    EquipmentContext equipment;
    InventoryContext inventory;
    RelationshipContext relationships;
    FactionContext faction;
    ReputationContext reputation;
    TitleContext titles;
    AchievementContext achievements;
    ConditionContext conditions;
    StatusEffectContext statusEffects;
    TraitContext traits;
    TechniqueContext techniques;
    SkillContext skills;
    JournalContext journal;
    StatisticsContext statistics;
    DantianState dantian;
    MeridianSystem meridians;
};

// Constructs a valid, empty character context with attribute defaults applied.
CharacterContext MakeDefaultCharacterContext(CharacterId id, const char* name);
