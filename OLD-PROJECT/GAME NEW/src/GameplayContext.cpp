#include "GameplayContext.hpp"

#include <cassert>
#include <utility>

GameplayContext::GameplayContext(CharacterId playerId)
    : playerId_(playerId)
{
    if (playerId_ == kInvalidGameplayId) {
        playerId_ = 1;
    }
    characters_.push_back(MakeDefaultCharacterContext(playerId_, "Unnamed Wanderer"));
}

CharacterContext& GameplayContext::AddCharacter(CharacterId id, std::string name)
{
    if (CharacterContext* existing = Find(id)) {
        return *existing;
    }
    characters_.push_back(MakeDefaultCharacterContext(id, name.c_str()));
    return characters_.back();
}

CharacterContext* GameplayContext::Find(CharacterId id)
{
    for (CharacterContext& character : characters_) {
        if (character.identity.id == id) {
            return &character;
        }
    }
    return nullptr;
}

const CharacterContext* GameplayContext::Find(CharacterId id) const
{
    for (const CharacterContext& character : characters_) {
        if (character.identity.id == id) {
            return &character;
        }
    }
    return nullptr;
}

bool GameplayContext::RemoveCharacter(CharacterId id)
{
    if (id == playerId_) {
        return false;
    }
    for (auto it = characters_.begin(); it != characters_.end(); ++it) {
        if (it->identity.id == id) {
            characters_.erase(it);
            return true;
        }
    }
    return false;
}

bool GameplayContext::SetPlayerCharacter(CharacterId id)
{
    if (Find(id) == nullptr) {
        return false;
    }
    playerId_ = id;
    return true;
}

CharacterId GameplayContext::PlayerCharacterId() const
{
    return playerId_;
}

CharacterContext& GameplayContext::Player()
{
    for (CharacterContext& character : characters_) {
        if (character.identity.id == playerId_) {
            return character;
        }
    }
    assert(false && "GameplayContext invariant violated: player character missing");
    return characters_.front();
}

const CharacterContext& GameplayContext::Player() const
{
    for (const CharacterContext& character : characters_) {
        if (character.identity.id == playerId_) {
            return character;
        }
    }
    assert(false && "GameplayContext invariant violated: player character missing");
    return characters_.front();
}

std::size_t GameplayContext::CharacterCount() const
{
    return characters_.size();
}

const std::deque<CharacterContext>& GameplayContext::Characters() const
{
    return characters_;
}

void SeedDevelopmentCharacter(GameplayContext& context)
{
    CharacterContext& character = context.Player();

    character.identity.id = context.PlayerCharacterId();
    character.identity.name = "Shen Li";
    character.identity.title = "Wandering Disciple";
    character.identity.origin = "Azure Cloud Sect";
    character.identity.profession = "Sword Cultivator";
    character.identity.age = 19;
    character.identity.description =
        "An inner disciple of the Azure Cloud Sect who left the mountain to temper "
        "the sword heart through the mortal world. Calm in speech, relentless in "
        "practice, and unusually sensitive to the flow of qi.";

    character.attributes.SetBase(AttributeId::Health, 180.0f);
    character.attributes.SetBase(AttributeId::Qi, 260.0f);
    character.attributes.SetBase(AttributeId::Stamina, 140.0f);
    character.attributes.SetBase(AttributeId::Strength, 18.0f);
    character.attributes.SetBase(AttributeId::Agility, 22.0f);
    character.attributes.SetBase(AttributeId::Dexterity, 24.0f);
    character.attributes.SetBase(AttributeId::Vitality, 17.0f);
    character.attributes.SetBase(AttributeId::Perception, 21.0f);
    character.attributes.SetBase(AttributeId::Intelligence, 19.0f);
    character.attributes.SetBase(AttributeId::Spirit, 26.0f);
    character.attributes.SetBase(AttributeId::Luck, 12.0f);
    character.attributes.SetBase(AttributeId::Willpower, 23.0f);
    character.attributes.SetBase(AttributeId::Composure, 25.0f);
    character.attributes.SetBase(AttributeId::MovementSpeed, 7.2f);
    character.attributes.SetBase(AttributeId::AttackSpeed, 1.15f);
    character.attributes.SetBase(AttributeId::Balance, 18.0f);
    character.attributes.SetBase(AttributeId::Posture, 120.0f);
    character.attributes.SetBase(AttributeId::Poise, 16.0f);
    character.attributes.SetBase(AttributeId::Recovery, 14.0f);

    // Example modifiers demonstrate that equipment/talent contributions layer
    // over the base without owning it.
    character.attributes.AddModifier(AttributeId::Spirit, 4.0f);
    character.attributes.SetMultiplier(AttributeId::Agility, 0.08f);

    character.vitals.health = 142.0f;
    character.vitals.qi = 214.0f;
    character.vitals.stamina = 96.0f;
    character.vitals.mentalState = MentalState::Focused;
    character.vitals.mentalStability = 0.82f;
    character.vitals.fatigue = 0.24f;
    character.vitals.injury = 0.12f;

    character.cultivation.realm = RealmId::FoundationEstablishment;
    character.cultivation.stage = RealmStage::Middle;
    character.cultivation.experience = 12480.0f;
    character.cultivation.breakthroughProgress = 0.42f;
    character.cultivation.qiCapacity = 320.0f;
    character.cultivation.qiRecovery = 12.5f;
    character.cultivation.foundationQuality = 0.68f;
    character.cultivation.breakthroughChance = 0.35f;
    character.cultivation.bottleneck = BottleneckState::Minor;
    character.cultivation.method.id = "azure_cloud_art";
    character.cultivation.method.name = "Azure Cloud Art";
    character.cultivation.method.grade = 3;
    character.cultivation.method.element = ElementId::Wood;

    character.dantian.location = DantianLocation::Lower;
    character.dantian.capacity = 320.0f;
    character.dantian.fill = 214.0f;
    character.dantian.purity = 0.72f;
    character.dantian.grade = 3;

    for (std::size_t i = 0; i < kMeridianCount; ++i) {
        MeridianChannel& channel = character.meridians.channels[i];
        channel.openness = 0.15f + 0.035f * static_cast<float>(i);
        channel.opened = i < 12;
    }

    TalentId nextTalentId = 1;
    auto addTalent = [&character, &nextTalentId](TalentCategory category,
                                                 const char* name,
                                                 const char* description,
                                                 int grade,
                                                 bool hidden,
                                                 float potency) {
        TalentRecord record;
        record.id = nextTalentId++;
        record.category = category;
        record.name = name;
        record.description = description;
        record.grade = grade;
        record.hidden = hidden;
        record.revealed = !hidden;
        record.potency = potency;
        character.talents.talents.push_back(std::move(record));
    };

    addTalent(TalentCategory::Unique, "Heavenly Spirit Root",
              "An extraordinarily clear spirit root that draws ambient qi without resistance.",
              4, false, 1.0f);
    addTalent(TalentCategory::Passive, "Sword Heart",
              "Instinctive understanding of blade intent and edge alignment.",
              3, false, 0.85f);
    addTalent(TalentCategory::Hidden, "Hidden Dragon Vein",
              "A dormant meridian pattern that reacts to extreme qi pressure.",
              4, true, 1.0f);
    addTalent(TalentCategory::SpecialPhysique, "Nine Yang Physique",
              "Yang-dominant body that burns hot and recovers quickly from cold injuries.",
              3, false, 0.9f);

    BloodlineRecord bloodline;
    bloodline.name = "Azure Dragon Bloodline";
    bloodline.description = "A diluted draconic inheritance that strengthens spirit and wood affinity.";
    bloodline.purity = 38;
    bloodline.grade = 3;
    bloodline.element = ElementId::Wood;
    character.talents.bloodlines.push_back(std::move(bloodline));

    ConstitutionRecord constitution;
    constitution.name = "Jade Bone Constitution";
    constitution.description = "Dense bones and clean marrow that resist meridian blockage.";
    constitution.grade = 3;
    constitution.innate = true;
    character.talents.constitutions.push_back(std::move(constitution));

    character.talents.affinities.SetWeight(AffinityType::Metal, 0.30f);
    character.talents.affinities.SetWeight(AffinityType::Wood, 0.85f);
    character.talents.affinities.SetWeight(AffinityType::Water, 0.55f);
    character.talents.affinities.SetWeight(AffinityType::Fire, 0.25f);
    character.talents.affinities.SetWeight(AffinityType::Earth, 0.40f);

    auto setSlot = [&character](EquipmentSlot slot,
                                ItemId id,
                                const char* name,
                                int rarity,
                                int durability) {
        EquipmentItem& item = character.equipment.slots[static_cast<std::size_t>(slot)];
        item.id = id;
        item.name = name;
        item.rarity = rarity;
        item.durability = durability;
    };

    setSlot(EquipmentSlot::MainHand, 101, "Frostwind Jian", 3, 88);
    setSlot(EquipmentSlot::OffHand, 102, "Cloudweave Sheath", 2, 100);
    setSlot(EquipmentSlot::Head, 103, "Silver Hairpin", 2, 100);
    setSlot(EquipmentSlot::Chest, 104, "Azure Cloud Robe", 3, 74);
    setSlot(EquipmentSlot::Hands, 105, "Wrist Wraps", 1, 92);
    setSlot(EquipmentSlot::Legs, 106, "Traveler Trousers", 1, 81);
    setSlot(EquipmentSlot::Feet, 107, "Cloudstep Boots", 2, 69);
    setSlot(EquipmentSlot::Accessory, 108, "Jade Pendant", 3, 100);

    character.equipment.weapon.name = "Frostwind Jian";
    character.equipment.weapon.type = WeaponType::Sword;
    character.equipment.weapon.grade = 3;
    character.equipment.weapon.reach = 1.6f;
    character.equipment.weapon.attackPower = 42.0f;
    character.equipment.weapon.element = ElementId::Water;

    ItemId nextItemId = 201;
    auto addItem = [&character, &nextItemId](const char* name,
                                              ItemCategory category,
                                              int quantity,
                                              int rarity) {
        InventoryEntry entry;
        entry.id = nextItemId++;
        entry.name = name;
        entry.category = category;
        entry.quantity = quantity;
        entry.rarity = rarity;
        character.inventory.entries.push_back(std::move(entry));
    };

    addItem("Qi Gathering Pill", ItemCategory::Consumable, 6, 2);
    addItem("Spirit Herb Bundle", ItemCategory::Material, 12, 1);
    addItem("Azure Cloud Manual", ItemCategory::TechniqueManual, 1, 3);
    addItem("Tarnished Token", ItemCategory::Quest, 1, 1);

    character.inventory.capacity = 32;
    character.inventory.spiritStones = 480.0f;

    auto addRelationship = [&character](CharacterId target,
                                         const char* name,
                                         RelationshipKind kind,
                                         int affinity,
                                         int trust) {
        RelationshipEntry entry;
        entry.target = target;
        entry.name = name;
        entry.kind = kind;
        entry.affinity = affinity;
        entry.trust = trust;
        character.relationships.entries.push_back(std::move(entry));
    };

    addRelationship(2, "Elder Bai", RelationshipKind::Mentor, 64, 82);
    addRelationship(3, "Lin Yue", RelationshipKind::Friend, 48, 61);
    addRelationship(4, "Zhou Kang", RelationshipKind::Rival, -22, 18);
    addRelationship(5, "Shen Qing", RelationshipKind::Family, 90, 88);

    character.faction.id = 7;
    character.faction.name = "Azure Cloud Sect";
    character.faction.role = "Inner Disciple";
    character.faction.rank = "Second Rank";

    auto addReputation = [&character](FactionId faction, const char* name, int standing) {
        ReputationEntry entry;
        entry.faction = faction;
        entry.name = name;
        entry.standing = standing;
        character.reputation.entries.push_back(std::move(entry));
    };

    addReputation(7, "Azure Cloud Sect", 120);
    addReputation(8, "Black Lotus Society", -60);
    addReputation(9, "Wandering Court", 15);
    character.reputation.fame = 35;
    character.reputation.notoriety = 8;

    character.titles.titles.push_back({"Sword Prodigy", "Recognized for exceptional blade comprehension.", true});
    character.titles.titles.push_back({"Wandering Disciple", "Left the sect mountain to temper the heart.", false});

    character.achievements.achievements.push_back(
        {"First Steps", "Complete the first traversal trial.", true, 1.0f});
    character.achievements.achievements.push_back(
        {"Sword Intent", "Reach a hundred focused sword practices.", false, 0.60f});

    character.conditions.conditions.push_back(
        {"Mild Qi Deviation", "Qi flow is unstable around the heart meridian.", ConditionSeverity::Moderate, 42.0f});
    character.conditions.conditions.push_back(
        {"Worn Joints", "Fatigue accumulated from continuous travel.", ConditionSeverity::Minor, 0.0f});

    StatusEffectId nextEffectId = 1;
    auto addStatusEffect = [&character, &nextEffectId](const char* name,
                                                        const char* description,
                                                        int stacks,
                                                        float remaining,
                                                        bool harmful) {
        StatusEffectRecord effect;
        effect.id = nextEffectId++;
        effect.name = name;
        effect.description = description;
        effect.stacks = stacks;
        effect.remainingSeconds = remaining;
        effect.harmful = harmful;
        character.statusEffects.effects.push_back(std::move(effect));
    };

    addStatusEffect("Qi Surge", "Spirit is amplified while the dantian stabilizes.", 2, 12.0f, false);
    addStatusEffect("Meridian Strain", "Opened channels ache under sustained flow.", 1, 30.0f, true);
    addStatusEffect("Cloudstep", "Footwork is lighter after the sect movement art.", 1, 8.0f, false);

    character.traits.traits.push_back(
        {"Calm Mind", "Years of meditation leave the mind difficult to disturb.", TraitKind::Innate, 2});
    character.traits.traits.push_back(
        {"Sword Affinity", "Sword-shaped techniques settle quickly into the body.", TraitKind::Blessing, 3});

    TechniqueId nextTechniqueId = 1;
    auto addTechnique = [&character, &nextTechniqueId](const char* name,
                                                       const char* description,
                                                       ElementId element,
                                                       int grade,
                                                       bool equipped) {
        TechniqueRecord technique;
        technique.id = nextTechniqueId++;
        technique.name = name;
        technique.description = description;
        technique.element = element;
        technique.grade = grade;
        technique.equipped = equipped;
        character.techniques.techniques.push_back(std::move(technique));
    };

    addTechnique("Azure Cloud Sword", "A flowing sword form that redirects force along the blade.", ElementId::Wood, 3, true);
    addTechnique("Wind Step", "Short-range movement art that lightens the body.", ElementId::Wind, 2, true);
    addTechnique("Cloud Palm", "A soft palm strike that disperses qi on contact.", ElementId::Water, 1, false);

    character.skills.skills.push_back({"Swordsmanship", "Blade forms, edge control, and footwork.", 5});
    character.skills.skills.push_back({"Qi Sensing", "Awareness of ambient and internal qi flow.", 3});
    character.skills.skills.push_back({"Herbalism", "Identification and preparation of spirit herbs.", 2});

    character.journal.entries.push_back(
        {"The Road Below the Mountain",
         "Elder Bai asked me to observe mortal life before seeking the next realm. The city gates are a day away.",
         false});
    character.journal.entries.push_back(
        {"First Traversal Trial",
         "The courtyard trial was completed without falling from the terraces.",
         true});

    character.statistics.battlesWon = 12;
    character.statistics.battlesLost = 2;
    character.statistics.enemiesDefeated = 31;
    character.statistics.techniquesUsed = 148;
    character.statistics.distanceTraveled = 18420.0f;
    character.statistics.cultivationTime = 96.5f;

    character.movement.motion = MotionState::Idle;
    character.movement.maxSpeed = 7.2f;
    character.movement.grounded = true;
    character.combat.stance = StanceState::Neutral;
}
