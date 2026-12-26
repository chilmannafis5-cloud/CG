#include "GameplayPanels.hpp"

#include <cstdio>
#include <cstring>

#include "CharacterPresentation.hpp"
#include "Player.hpp"

namespace {

const char* BoolText(bool value)
{
    return value ? "Yes" : "No";
}

const char* CombatIntentName(CombatIntent intent)
{
    switch (intent) {
    case CombatIntent::Ready:
        return "Ready";
    case CombatIntent::Guard:
        return "Guard";
    case CombatIntent::Attack:
        return "Attack";
    case CombatIntent::Evade:
        return "Evade";
    case CombatIntent::Recovery:
        return "Recovery";
    case CombatIntent::Stagger:
        return "Stagger";
    case CombatIntent::Parry:
        return "Parry";
    case CombatIntent::Count:
        break;
    }
    return "Unknown";
}

// Appends attributes into measured text lines. No heap allocation happens
// during UI drawing.
void DrawAttributeSummary(const CharacterContext& character, UiCanvas& canvas)
{
    const int fontSize = canvas.Theme().bodyFontSize;
    const float maxWidth = canvas.Bounds().width - canvas.Theme().indent * 2.0f;

    char line[512];
    line[0] = '\0';
    std::size_t used = 0;

    for (std::size_t i = 0; i < kAttributeCount; ++i) {
        const AttributeId id = static_cast<AttributeId>(i);
        const AttributeDefinition& definition = GetAttributeDefinition(id);
        char cell[64];
        std::snprintf(cell,
                      sizeof(cell),
                      "%s %.0f   ",
                      definition.abbreviation,
                      character.attributes.Final(id));
        const std::size_t cellLength = std::strlen(cell);

        if (used + cellLength + 1 > sizeof(line)) {
            canvas.Text(line);
            used = 0;
            line[0] = '\0';
        }

        char candidate[512];
        std::memcpy(candidate, line, used);
        std::memcpy(candidate + used, cell, cellLength + 1);
        if (used > 0 && canvas.MeasureText(candidate, fontSize) > maxWidth) {
            canvas.Text(line);
            used = 0;
            line[0] = '\0';
        }

        std::memcpy(line + used, cell, cellLength + 1);
        used += cellLength;
    }

    if (used > 0) {
        canvas.Text(line);
    }
}

void DrawStatusEffectEntries(const StatusEffectContext& context, UiCanvas& canvas)
{
    if (context.effects.empty()) {
        canvas.MutedText("No active status effects.");
        return;
    }
    for (const StatusEffectRecord& effect : context.effects) {
        canvas.ListItem(effect.name.c_str(),
                        TextFormat("Stacks %d | %.0fs remaining | %s",
                                   effect.stacks,
                                   effect.remainingSeconds,
                                   effect.harmful ? "Harmful" : "Beneficial"));
    }
}

void DrawConditionEntries(const ConditionContext& context, UiCanvas& canvas)
{
    if (context.conditions.empty()) {
        canvas.MutedText("No active conditions.");
        return;
    }
    for (const ConditionRecord& condition : context.conditions) {
        canvas.ListItem(condition.name.c_str(),
                        TextFormat("%s | %.0fs remaining | %s",
                                   ConditionSeverityName(condition.severity),
                                   condition.remainingSeconds,
                                   condition.description.c_str()));
    }
}

void DrawTalentEntries(const TalentContext& talents, UiCanvas& canvas)
{
    bool any = false;
    for (std::size_t categoryIndex = 0; categoryIndex < kTalentCategoryCount; ++categoryIndex) {
        const TalentCategory category = static_cast<TalentCategory>(categoryIndex);
        if (category == TalentCategory::Affinity) {
            continue;
        }
        bool wroteSection = false;
        for (const TalentRecord& talent : talents.talents) {
            if (talent.category != category) {
                continue;
            }
            if (!wroteSection) {
                canvas.Section(TalentCategoryName(category));
                wroteSection = true;
                any = true;
            }
            canvas.ListItem(talent.name.c_str(),
                            TextFormat("Grade %d | Potency %.2f | %s%s",
                                       talent.grade,
                                       talent.potency,
                                       talent.hidden ? "Hidden" : "Revealed",
                                       talent.revealed ? "" : " (unknown)"));
        }
    }
    if (!any) {
        canvas.MutedText("No talents recorded.");
    }

    canvas.Section("Bloodlines");
    if (talents.bloodlines.empty()) {
        canvas.MutedText("No bloodlines recorded.");
    }
    for (const BloodlineRecord& bloodline : talents.bloodlines) {
        canvas.ListItem(bloodline.name.c_str(),
                        TextFormat("%s | Purity %d%% | Grade %d | %s",
                                   ElementName(bloodline.element),
                                   bloodline.purity,
                                   bloodline.grade,
                                   bloodline.description.c_str()));
    }

    canvas.Section("Constitutions");
    if (talents.constitutions.empty()) {
        canvas.MutedText("No special constitutions recorded.");
    }
    for (const ConstitutionRecord& constitution : talents.constitutions) {
        canvas.ListItem(constitution.name.c_str(),
                        TextFormat("Grade %d | %s | %s",
                                   constitution.grade,
                                   constitution.innate ? "Innate" : "Acquired",
                                   constitution.description.c_str()));
    }

    canvas.Section("Affinities");
    for (std::size_t i = 1; i < kAffinityCount; ++i) {
        const AffinityType affinity = static_cast<AffinityType>(i);
        const float weight = talents.affinities.Weight(affinity);
        if (weight > 0.0f) {
            canvas.Row(AffinityTypeName(affinity), TextFormat("%.2f", weight));
        }
    }
    canvas.Row("Dominant", AffinityTypeName(talents.affinities.Dominant()), canvas.Theme().accent);
}

void DrawEquipmentEntries(const EquipmentContext& equipment, UiCanvas& canvas)
{
    for (std::size_t i = 0; i < kEquipmentSlotCount; ++i) {
        const EquipmentSlot slot = static_cast<EquipmentSlot>(i);
        const EquipmentItem& item = equipment.slots[i];
        if (item.id == kInvalidGameplayId) {
            canvas.Row(EquipmentSlotName(slot), "-");
        } else {
            canvas.Row(EquipmentSlotName(slot),
                       TextFormat("%s  (Rarity %d, %d%%)",
                                  item.name.c_str(),
                                  item.rarity,
                                  item.durability));
        }
    }
}

void DrawCharacterPanel(const GameplayUiView& view, UiCanvas& canvas)
{
    const CharacterContext& character = view.character;

    canvas.Section("Identity");
    canvas.Row("Name", character.identity.name.c_str());
    canvas.Row("Title", character.identity.title.empty() ? "-" : character.identity.title.c_str());
    canvas.Row("Origin", character.identity.origin.empty() ? "-" : character.identity.origin.c_str());
    canvas.Row("Profession",
               character.identity.profession.empty() ? "-" : character.identity.profession.c_str());
    canvas.Row("Age", TextFormat("%d", character.identity.age));
    canvas.Row("Character ID", TextFormat("%u", character.identity.id));

    canvas.Section("Affiliation");
    canvas.Row("Faction", character.faction.name.empty() ? "Unaffiliated" : character.faction.name.c_str());
    canvas.Row("Role", character.faction.role.empty() ? "-" : character.faction.role.c_str());
    canvas.Row("Rank", character.faction.rank.empty() ? "-" : character.faction.rank.c_str());

    canvas.Section("Summary");
    canvas.Row("Realm", GetRealmDefinition(character.cultivation.realm).name);
    canvas.Row("Stage", RealmStageName(character.cultivation.stage));
    canvas.Row("Dominant Affinity",
               AffinityTypeName(character.talents.affinities.Dominant()),
               canvas.Theme().accent);

    canvas.Section("Description");
    canvas.WrappedText(character.identity.description.c_str());
}

void DrawStatusPanel(const GameplayUiView& view, UiCanvas& canvas)
{
    const CharacterContext& character = view.character;
    const UiTheme& theme = canvas.Theme();

    canvas.Section("Vital Resources");
    canvas.ProgressBar("Health",
                       character.vitals.health,
                       character.attributes.Final(AttributeId::Health),
                       theme.health);
    canvas.ProgressBar("Qi",
                       character.vitals.qi,
                       character.attributes.Final(AttributeId::Qi),
                       theme.qi);
    canvas.ProgressBar("Stamina",
                       character.vitals.stamina,
                       character.attributes.Final(AttributeId::Stamina),
                       theme.stamina);

    canvas.Section("Mental State");
    canvas.Row("State", MentalStateName(character.vitals.mentalState));
    canvas.ProgressBar("Stability", character.vitals.mentalStability, 1.0f, theme.accent);
    canvas.ProgressBar("Fatigue", character.vitals.fatigue, 1.0f, theme.warning);
    canvas.ProgressBar("Injury", character.vitals.injury, 1.0f, theme.negative);

    canvas.Section("Conditions");
    DrawConditionEntries(character.conditions, canvas);

    canvas.Section("Status Effects");
    DrawStatusEffectEntries(character.statusEffects, canvas);
}

void DrawAttributesPanel(const GameplayUiView& view, UiCanvas& canvas)
{
    const CharacterContext& character = view.character;

    for (std::size_t categoryIndex = 0; categoryIndex < kAttributeCategoryCount; ++categoryIndex) {
        const AttributeCategory category = static_cast<AttributeCategory>(categoryIndex);
        canvas.Section(AttributeCategoryName(category));

        for (std::size_t i = 0; i < kAttributeCount; ++i) {
            const AttributeId id = static_cast<AttributeId>(i);
            const AttributeDefinition& definition = GetAttributeDefinition(id);
            if (definition.category != category) {
                continue;
            }

            const float base = character.attributes.Base(id);
            const float finalValue = character.attributes.Final(id);
            if (finalValue != base) {
                canvas.Row(definition.name,
                           TextFormat("%.1f  (base %.1f)", finalValue, base),
                           canvas.Theme().positive);
            } else {
                canvas.Row(definition.name, TextFormat("%.1f", finalValue));
            }
        }
    }
}

void DrawCultivationPanel(const GameplayUiView& view, UiCanvas& canvas)
{
    const CharacterContext& character = view.character;
    const CultivationState& cultivation = character.cultivation;
    const UiTheme& theme = canvas.Theme();

    canvas.Section("Realm");
    canvas.Row("Realm", GetRealmDefinition(cultivation.realm).name);
    canvas.Row("Stage", RealmStageName(cultivation.stage));
    canvas.Row("Experience", TextFormat("%.0f", cultivation.experience));
    canvas.Row("Bottleneck", BottleneckStateName(cultivation.bottleneck));
    canvas.ProgressBar("Breakthrough Progress",
                       cultivation.breakthroughProgress * 100.0f,
                       100.0f,
                       theme.accent);
    canvas.ProgressBar("Breakthrough Chance",
                       cultivation.breakthroughChance * 100.0f,
                       100.0f,
                       theme.warning);
    canvas.ProgressBar("Foundation Quality",
                       cultivation.foundationQuality * 100.0f,
                       100.0f,
                       theme.positive);

    canvas.Section("Qi");
    canvas.Row("Qi Capacity", TextFormat("%.0f", cultivation.qiCapacity));
    canvas.Row("Qi Recovery", TextFormat("%.1f / s", cultivation.qiRecovery));
    canvas.Row("Current Qi", TextFormat("%.0f", character.vitals.qi));

    canvas.Section("Method");
    canvas.Row("Name", cultivation.method.name.empty() ? "-" : cultivation.method.name.c_str());
    canvas.Row("Identifier", cultivation.method.id.empty() ? "-" : cultivation.method.id.c_str());
    canvas.Row("Grade", TextFormat("%d", cultivation.method.grade));
    canvas.Row("Element", ElementName(cultivation.method.element));

    canvas.Section("Dantian");
    canvas.Row("Location", DantianLocationName(character.dantian.location));
    canvas.ProgressBar("Fill", character.dantian.fill, character.dantian.capacity, theme.qi);
    canvas.ProgressBar("Purity", character.dantian.purity, 1.0f, theme.accent);
    canvas.Row("Capacity", TextFormat("%.0f", character.dantian.capacity));
    canvas.Row("Grade", TextFormat("%d", character.dantian.grade));

    canvas.Section("Meridians");
    canvas.Row("Opened", TextFormat("%d / %d",
                                    character.meridians.OpenedCount(),
                                    static_cast<int>(kMeridianCount)));
    canvas.Row("Average Openness",
               TextFormat("%.0f%%", character.meridians.AverageOpenness() * 100.0f));
    for (std::size_t i = 0; i < kMeridianCount; ++i) {
        const MeridianId meridian = static_cast<MeridianId>(i);
        const MeridianChannel& channel = character.meridians.channels[i];
        canvas.Row(MeridianName(meridian),
                   TextFormat("%.0f%%  %s",
                              channel.openness * 100.0f,
                              channel.opened ? "Open" : "Closed"),
                   channel.opened ? theme.positive : theme.mutedText);
    }
}

void DrawTalentsPanel(const GameplayUiView& view, UiCanvas& canvas)
{
    DrawTalentEntries(view.character.talents, canvas);
}

void DrawInventoryPanel(const GameplayUiView& view, UiCanvas& canvas)
{
    const InventoryContext& inventory = view.character.inventory;

    canvas.Section("Inventory");
    canvas.Row("Capacity", TextFormat("%d / %d",
                                      static_cast<int>(inventory.entries.size()),
                                      inventory.capacity));
    canvas.Row("Spirit Stones", TextFormat("%.0f", inventory.spiritStones), canvas.Theme().accent);

    canvas.Section("Items");
    if (inventory.entries.empty()) {
        canvas.MutedText("Inventory is empty.");
        return;
    }
    for (const InventoryEntry& entry : inventory.entries) {
        canvas.ListItem(entry.name.c_str(),
                        TextFormat("%s | x%d | Rarity %d",
                                   ItemCategoryName(entry.category),
                                   entry.quantity,
                                   entry.rarity));
    }
}

void DrawEquipmentPanel(const GameplayUiView& view, UiCanvas& canvas)
{
    const CharacterContext& character = view.character;

    canvas.Section("Equipped Items");
    DrawEquipmentEntries(character.equipment, canvas);

    canvas.Section("Weapon");
    const WeaponContext& weapon = character.equipment.weapon;
    canvas.Row("Name", weapon.name.empty() ? "-" : weapon.name.c_str());
    canvas.Row("Type", WeaponTypeName(weapon.type));
    canvas.Row("Grade", TextFormat("%d", weapon.grade));
    canvas.Row("Reach", TextFormat("%.2f m", weapon.reach));
    canvas.Row("Attack Power", TextFormat("%.1f", weapon.attackPower));
    canvas.Row("Element", ElementName(weapon.element));
}

void DrawTechniquesPanel(const GameplayUiView& view, UiCanvas& canvas)
{
    const TechniqueContext& techniques = view.character.techniques;

    canvas.Section("Techniques");
    if (techniques.techniques.empty()) {
        canvas.MutedText("No techniques recorded.");
        return;
    }
    for (const TechniqueRecord& technique : techniques.techniques) {
        canvas.ListItem(technique.name.c_str(),
                        TextFormat("%s | Grade %d | %s | %s",
                                   ElementName(technique.element),
                                   technique.grade,
                                   technique.equipped ? "Equipped" : "Known",
                                   technique.description.c_str()));
    }
}

void DrawSkillsPanel(const GameplayUiView& view, UiCanvas& canvas)
{
    const SkillContext& skills = view.character.skills;

    canvas.Section("Skills");
    if (skills.skills.empty()) {
        canvas.MutedText("No skills recorded.");
        return;
    }
    for (const SkillRecord& skill : skills.skills) {
        canvas.ListItem(skill.name.c_str(),
                        TextFormat("Level %d | %s", skill.level, skill.description.c_str()));
    }
}

void DrawJournalPanel(const GameplayUiView& view, UiCanvas& canvas)
{
    const JournalContext& journal = view.character.journal;

    canvas.Section("Journal");
    if (journal.entries.empty()) {
        canvas.MutedText("No journal entries.");
        return;
    }
    for (const JournalEntry& entry : journal.entries) {
        canvas.Section(entry.title.c_str());
        canvas.Row("Status", entry.completed ? "Completed" : "Active",
                   entry.completed ? canvas.Theme().positive : canvas.Theme().warning);
        canvas.WrappedText(entry.body.c_str());
        canvas.Divider();
    }
}

void DrawRelationshipsPanel(const GameplayUiView& view, UiCanvas& canvas)
{
    const RelationshipContext& relationships = view.character.relationships;

    canvas.Section("Relationships");
    if (relationships.entries.empty()) {
        canvas.MutedText("No known relationships.");
        return;
    }
    for (const RelationshipEntry& entry : relationships.entries) {
        canvas.ListItem(entry.name.c_str(),
                        TextFormat("%s | Affinity %+d | Trust %d | Character %u",
                                   RelationshipKindName(entry.kind),
                                   entry.affinity,
                                   entry.trust,
                                   entry.target));
    }
}

void DrawFactionPanel(const GameplayUiView& view, UiCanvas& canvas)
{
    const CharacterContext& character = view.character;

    canvas.Section("Membership");
    canvas.Row("Faction", character.faction.name.empty() ? "Unaffiliated" : character.faction.name.c_str());
    canvas.Row("Role", character.faction.role.empty() ? "-" : character.faction.role.c_str());
    canvas.Row("Rank", character.faction.rank.empty() ? "-" : character.faction.rank.c_str());
    canvas.Row("Faction ID", TextFormat("%u", character.faction.id));

    canvas.Section("Reputation");
    canvas.Row("Fame", TextFormat("%d", character.reputation.fame), canvas.Theme().positive);
    canvas.Row("Notoriety", TextFormat("%d", character.reputation.notoriety), canvas.Theme().negative);
    if (character.reputation.entries.empty()) {
        canvas.MutedText("No faction standings recorded.");
        return;
    }
    for (const ReputationEntry& entry : character.reputation.entries) {
        canvas.Row(entry.name.c_str(),
                   TextFormat("%+d", entry.standing),
                   entry.standing >= 0 ? canvas.Theme().positive : canvas.Theme().negative);
    }
}

void DrawStatisticsPanel(const GameplayUiView& view, UiCanvas& canvas)
{
    const StatisticsContext& statistics = view.character.statistics;

    canvas.Section("Combat");
    canvas.Row("Battles Won", TextFormat("%d", statistics.battlesWon));
    canvas.Row("Battles Lost", TextFormat("%d", statistics.battlesLost));
    canvas.Row("Enemies Defeated", TextFormat("%d", statistics.enemiesDefeated));
    canvas.Row("Techniques Used", TextFormat("%d", statistics.techniquesUsed));

    canvas.Section("Journey");
    canvas.Row("Distance Traveled", TextFormat("%.0f m", statistics.distanceTraveled));
    canvas.Row("Cultivation Time", TextFormat("%.1f h", statistics.cultivationTime));
}

void DrawDebugPanel(const GameplayUiView& view, UiCanvas& canvas)
{
    const CharacterContext& character = view.character;

    canvas.Section("Live Simulation Snapshot");
    if (view.playerSnapshot != nullptr) {
        const PlayerRenderSnapshot& snapshot = *view.playerSnapshot;
        canvas.Row("Position", TextFormat("%.2f, %.2f, %.2f",
                                          snapshot.position.x,
                                          snapshot.position.y,
                                          snapshot.position.z));
        canvas.Row("Velocity", TextFormat("%.2f, %.2f, %.2f",
                                          snapshot.velocity.x,
                                          snapshot.velocity.y,
                                          snapshot.velocity.z));
        canvas.Row("Horizontal Speed", TextFormat("%.2f", snapshot.horizontalSpeed));
        canvas.Row("Speed (norm)", TextFormat("%.2f", snapshot.speedNormalized));
        canvas.Row("Sprint (norm)", TextFormat("%.2f", snapshot.sprintNormalized));
        canvas.Row("Facing Yaw", TextFormat("%.2f rad", snapshot.facingYaw));
        canvas.Row("Grounded", BoolText(snapshot.grounded));
        canvas.Row("Dodging", BoolText(snapshot.dodging));
        canvas.Row("Dodge Phase", TextFormat("%.2f", snapshot.dodgePhase));
    } else {
        canvas.MutedText("No live player snapshot in this front end.");
    }

    canvas.Section("Combat Presentation Input");
    if (view.combatInput != nullptr) {
        const CombatPresentationInput& input = *view.combatInput;
        canvas.Row("Intent", CombatIntentName(input.intent));
        canvas.Row("Guard Strength", TextFormat("%.2f", input.guardStrength));
        canvas.Row("Action Phase", TextFormat("%.2f", input.actionPhase));
        canvas.Row("Action Intensity", TextFormat("%.2f", input.actionIntensity));
        canvas.Row("Impact Active", BoolText(input.impact.active));
        if (input.impact.active) {
            canvas.Row("Impact Magnitude", TextFormat("%.2f", input.impact.magnitude));
            canvas.Row("Guard Pressure", TextFormat("%.2f", input.impact.guardPressure));
            canvas.Row("Guard Broken", BoolText(input.impact.guardBroken));
        }
    } else {
        canvas.MutedText("No combat presentation input in this front end.");
    }

    canvas.Section("Context Movement State");
    canvas.Row("Motion", MotionStateName(character.movement.motion));
    canvas.Row("Speed", TextFormat("%.2f", character.movement.speed));
    canvas.Row("Max Speed", TextFormat("%.2f", character.movement.maxSpeed));
    canvas.Row("Grounded", BoolText(character.movement.grounded));
    canvas.Row("Sprinting", BoolText(character.movement.sprinting));
    canvas.Row("Dodging", BoolText(character.movement.dodging));

    canvas.Section("Context Combat State");
    canvas.Row("Stance", StanceStateName(character.combat.stance));
    canvas.Row("In Combat", BoolText(character.combat.inCombat));
    canvas.Row("Guard Active", BoolText(character.combat.guardActive));
    canvas.Row("Guard Strength", TextFormat("%.2f", character.combat.guardStrength));
    canvas.Row("Guard Broken", BoolText(character.combat.guardBroken));
    canvas.Row("Posture", TextFormat("%.1f", character.combat.posture));
    canvas.Row("Poise", TextFormat("%.1f", character.combat.poise));
    canvas.Row("Combo Step", TextFormat("%d", character.combat.comboStep));
    canvas.Row("Last Action", character.combat.lastAction.empty() ? "-" : character.combat.lastAction.c_str());

    canvas.Section("Presentation Mechanics");
    if (view.characterDebug != nullptr) {
        const CharacterDebugFrame& debug = *view.characterDebug;
        const BodyMechanicsState& mechanics = debug.mechanics;
        canvas.Row("Support L / R", TextFormat("%.2f / %.2f",
                                                mechanics.supportLeft,
                                                mechanics.supportRight));
        canvas.Row("Center of Mass", TextFormat("%.2f, %.2f, %.2f",
                                                mechanics.centerOfMass.x,
                                                mechanics.centerOfMass.y,
                                                mechanics.centerOfMass.z));
        canvas.Row("Locomotion Phase", TextFormat("%.2f", mechanics.locomotionPhase));
        canvas.Row("Joints Captured", TextFormat("%d", static_cast<int>(debug.jointCount)));

        const MotionChannels& channels = mechanics.channels;
        canvas.Row("Locomotion", TextFormat("%+.2f", channels[MotionChannel::Locomotion]));
        canvas.Row("Balance", TextFormat("%+.2f", channels[MotionChannel::Balance]));
        canvas.Row("Momentum", TextFormat("%+.2f", channels[MotionChannel::Momentum]));
        canvas.Row("Recovery", TextFormat("%+.2f", channels[MotionChannel::Recovery]));
        canvas.Row("Breathing", TextFormat("%+.2f", channels[MotionChannel::Breathing]));
        canvas.Row("Look", TextFormat("%+.2f", channels[MotionChannel::Look]));
    } else {
        canvas.MutedText("No character debug frame in this front end.");
    }
}

void DrawDeveloperInspectorPanel(const GameplayUiView& view, UiCanvas& canvas)
{
    DrawDeveloperInspectorContent(view, canvas);
}

} // namespace

const char* PanelCategoryName(PanelCategory category)
{
    switch (category) {
    case PanelCategory::Overview:
        return "OVERVIEW";
    case PanelCategory::Progression:
        return "PROGRESSION";
    case PanelCategory::Arsenal:
        return "ARSENAL";
    case PanelCategory::World:
        return "WORLD";
    case PanelCategory::Diagnostics:
        return "DIAGNOSTICS";
    case PanelCategory::Count:
        break;
    }
    return "UNKNOWN";
}

void GameplayPanelRegistry::Register(const GameplayPanelDescriptor& descriptor)
{
    if (descriptor.title == nullptr || descriptor.draw == nullptr) {
        return;
    }
    if (Find(descriptor.id) != nullptr) {
        return;
    }
    descriptors_.push_back(descriptor);
}

const GameplayPanelDescriptor* GameplayPanelRegistry::Find(PanelId id) const
{
    for (const GameplayPanelDescriptor& descriptor : descriptors_) {
        if (descriptor.id == id) {
            return &descriptor;
        }
    }
    return nullptr;
}

const std::vector<GameplayPanelDescriptor>& GameplayPanelRegistry::Descriptors() const
{
    return descriptors_;
}

void RegisterDefaultGameplayPanels(GameplayPanelRegistry& registry)
{
    registry.Register({PanelId::Character, "Character", PanelCategory::Overview, false, DrawCharacterPanel});
    registry.Register({PanelId::Status, "Status", PanelCategory::Overview, false, DrawStatusPanel});
    registry.Register({PanelId::Attributes, "Attributes", PanelCategory::Overview, false, DrawAttributesPanel});
    registry.Register({PanelId::Cultivation, "Cultivation", PanelCategory::Progression, false, DrawCultivationPanel});
    registry.Register({PanelId::Talents, "Talents", PanelCategory::Progression, false, DrawTalentsPanel});
    registry.Register({PanelId::Statistics, "Statistics", PanelCategory::Progression, false, DrawStatisticsPanel});
    registry.Register({PanelId::Inventory, "Inventory", PanelCategory::Arsenal, false, DrawInventoryPanel});
    registry.Register({PanelId::Equipment, "Equipment", PanelCategory::Arsenal, false, DrawEquipmentPanel});
    registry.Register({PanelId::Techniques, "Techniques", PanelCategory::Arsenal, false, DrawTechniquesPanel});
    registry.Register({PanelId::Skills, "Skills", PanelCategory::Arsenal, false, DrawSkillsPanel});
    registry.Register({PanelId::Journal, "Journal", PanelCategory::World, false, DrawJournalPanel});
    registry.Register({PanelId::Relationships, "Relationships", PanelCategory::World, false, DrawRelationshipsPanel});
    registry.Register({PanelId::Faction, "Faction", PanelCategory::World, false, DrawFactionPanel});
    registry.Register({PanelId::Debug, "Debug", PanelCategory::Diagnostics, true, DrawDebugPanel});
    registry.Register({PanelId::DeveloperInspector, "Developer Inspector", PanelCategory::Diagnostics, true, DrawDeveloperInspectorPanel});
}

void DrawDeveloperInspectorContent(const GameplayUiView& view, UiCanvas& canvas)
{
    const CharacterContext& character = view.character;
    const CultivationState& cultivation = character.cultivation;

    canvas.Section("Cultivation");
    canvas.Row("Realm", GetRealmDefinition(cultivation.realm).name);
    canvas.Row("Stage", RealmStageName(cultivation.stage));
    canvas.Row("Experience", TextFormat("%.0f", cultivation.experience));
    canvas.Row("Breakthrough Progress", TextFormat("%.0f%%", cultivation.breakthroughProgress * 100.0f));
    canvas.Row("Breakthrough Chance", TextFormat("%.0f%%", cultivation.breakthroughChance * 100.0f));
    canvas.Row("Bottleneck", BottleneckStateName(cultivation.bottleneck));
    canvas.Row("Method", cultivation.method.name.empty() ? "-" : cultivation.method.name.c_str());

    canvas.Section("Qi");
    canvas.Row("Current / Maximum", TextFormat("%.0f / %.0f",
                                               character.vitals.qi,
                                               character.attributes.Final(AttributeId::Qi)));
    canvas.Row("Capacity", TextFormat("%.0f", cultivation.qiCapacity));
    canvas.Row("Recovery", TextFormat("%.1f / s", cultivation.qiRecovery));
    canvas.Row("Dantian Fill", TextFormat("%.0f / %.0f",
                                          character.dantian.fill,
                                          character.dantian.capacity));

    canvas.Section("Attributes");
    DrawAttributeSummary(character, canvas);

    canvas.Section("Status Effects");
    DrawStatusEffectEntries(character.statusEffects, canvas);

    canvas.Section("Talents");
    DrawTalentEntries(character.talents, canvas);

    canvas.Section("Equipment");
    DrawEquipmentEntries(character.equipment, canvas);
    canvas.Row("Weapon", character.equipment.weapon.name.empty() ? "-" : character.equipment.weapon.name.c_str());

    canvas.Section("Motion State");
    canvas.Row("Context", MotionStateName(character.movement.motion));
    if (view.playerSnapshot != nullptr) {
        const PlayerRenderSnapshot& snapshot = *view.playerSnapshot;
        canvas.Row("Runtime Speed", TextFormat("%.2f", snapshot.horizontalSpeed));
        canvas.Row("Runtime Grounded", BoolText(snapshot.grounded));
        canvas.Row("Runtime Dodging", BoolText(snapshot.dodging));
    } else {
        canvas.MutedText("No live player snapshot in this front end.");
    }

    canvas.Section("Combat State");
    canvas.Row("Context Stance", StanceStateName(character.combat.stance));
    canvas.Row("Context Guard", BoolText(character.combat.guardActive));
    if (view.combatInput != nullptr) {
        const CombatPresentationInput& input = *view.combatInput;
        canvas.Row("Runtime Intent", CombatIntentName(input.intent));
        canvas.Row("Runtime Guard", TextFormat("%.2f", input.guardStrength));
    } else {
        canvas.MutedText("No combat presentation input in this front end.");
    }

    canvas.Section("Conditions");
    DrawConditionEntries(character.conditions, canvas);
}
