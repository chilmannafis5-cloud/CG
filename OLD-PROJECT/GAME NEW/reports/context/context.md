# Gameplay Context Validation Report

- Mode: hidden, fixed-step, programmatic (no desktop input)
- Subject: wuxia gameplay context layer and GameplayUi
- Checks: 75 total, 75 passed, 0 failed
- Result: PASS
- Final-state digest: 0xF9B63CF8 (FNV-1a over context fields, UI layout, and check results)

## Checks

| # | Check | Result | Detail |
| --- | --- | --- | --- |
| 1 | context.session_player | PASS | the session player character resolves by id |
| 2 | attribute.metadata.identity | PASS | 19 definitions checked against AttributeId::Count |
| 3 | attribute.metadata.text | PASS | every definition has a non-empty name, abbreviation, and description |
| 4 | attribute.metadata.category | PASS | every definition owns a valid AttributeCategory |
| 5 | attribute.metadata.defaults | PASS | every default value is finite and non-negative |
| 6 | attribute.metadata.unique | PASS | attribute names and abbreviations are unique |
| 7 | attribute.metadata.categories | PASS | every category is named and owns at least one attribute |
| 8 | attribute.metadata.fallback | PASS | an out-of-range id falls back to the first definition |
| 9 | attribute.metadata.mental_state_names | PASS | every MentalState has a display name |
| 10 | attribute.layering.formula | PASS | (10 + 5) * (1 + 0.5) = 22.500 |
| 11 | attribute.layering.accumulate | PASS | (10 + 7.5) * (1 + 0.5) = 26.250 |
| 12 | attribute.layering.multiplier_replaces | PASS | (10 + 7.5) * (1 + 0.25) = 21.875 |
| 13 | attribute.layering.clear | PASS | after clear: base 10.0 additive 0.0 multiplier 0.0 |
| 14 | attribute.layering.clamp | PASS | negative total 0.0 and multiplier -2 total 0.0 both clamp at 0 |
| 15 | attribute.layering.partial_multiplier | PASS | 100 * (1 - 0.5) = 50.0 |
| 16 | attribute.defaults.empty_set | PASS | a fresh AttributeSet is zero in every layer |
| 17 | attribute.defaults.character | PASS | a default character starts at the metadata defaults with no modifiers |
| 18 | cultivation.metadata.identity | PASS | 8 realm definitions checked against RealmId |
| 19 | cultivation.metadata.text | PASS | every realm has a non-empty name and description |
| 20 | cultivation.metadata.unique | PASS | realm names are unique |
| 21 | cultivation.metadata.stages | PASS | every realm stage count is within 1..RealmStage::Count - 1 |
| 22 | cultivation.metadata.enum_names | PASS | stage, bottleneck, and dantian vocabularies are fully named |
| 23 | cultivation.rank.monotonic | PASS | rank(Immortal Ascension, Peak) = 39, strictly increasing order |
| 24 | cultivation.rank.realm_dominance | PASS | a realm peak ranks below the next realm's first stage |
| 25 | cultivation.rank.query | PASS | HasReachedCultivation agrees with the rank order for every pair |
| 26 | cultivation.state.bounds | PASS | experience 12480, progress 0.42, chance 0.35, foundation 0.68, qi 320 |
| 27 | cultivation.dantian.bounds | PASS | fill 214 of 320, purity 0.72, grade 3 |
| 28 | cultivation.meridians.queries | PASS | opened count and average openness follow the channel array |
| 29 | cultivation.meridians.names | PASS | 20 meridians have unique display names |
| 30 | cultivation.meridians.bounds | PASS | 20 channels, 12 opened, average openness 0.482 |
| 31 | talent.metadata.categories | PASS | every TalentCategory has a display name |
| 32 | talent.metadata.affinities | PASS | every AffinityType has a display name |
| 33 | talent.affinity.element_roundtrip | PASS | element and affinity vocabularies round-trip, sentinels fall back |
| 34 | talent.affinity.defaults | PASS | a default profile is empty and has no dominant affinity |
| 35 | talent.affinity.aggregation | PASS | weights store exactly, the maximum dominates, ties pick the lowest index, the Count sentinel is ignored |
| 36 | talent.records.talents | PASS | 4 talents, ids unique and non-zero |
| 37 | talent.records.bloodlines | PASS | 1 bloodline records, purity within 0..100 |
| 38 | talent.records.constitutions | PASS | 1 constitution records, grades non-negative |
| 39 | talent.fixture.dominant | PASS | dominant Wood with weight 0.85 |
| 40 | character.identity | PASS | id 1 name Shen Li |
| 41 | character.attributes.layering | PASS | every final attribute equals its clamped layered value over a non-negative base |
| 42 | character.vitals.bounds | PASS | health 142/180 qi 214/260 stamina 96/140, stability 0.82 |
| 43 | character.movement_combat | PASS | motion Idle at 0.00 of 7.20, stance Neutral, combo step 0 |
| 44 | character.equipment.slots | PASS | 8 equipped slots, durability within 0..100, ids unique |
| 45 | character.equipment.weapon | PASS | Sword Frostwind Jian, reach 1.60, attack 42.0, main hand Frostwind Jian |
| 46 | character.inventory | PASS | 4 of 32 entries, 480 spirit stones |
| 47 | character.relationships | PASS | 4 relationships, targets non-zero, unique, and not self |
| 48 | character.reputation | PASS | 3 standings, own faction listed: yes |
| 49 | character.achievements | PASS | 2 achievements, progress within 0..1, unlocked implies complete |
| 50 | character.conditions | PASS | 2 conditions, valid severity and timers |
| 51 | character.status_effects | PASS | 3 status effects, ids unique, stacks >= 1, timers >= 0 |
| 52 | character.titles_traits | PASS | 2 titles, 2 traits |
| 53 | character.techniques_skills | PASS | 3 techniques, 3 skills |
| 54 | character.journal | PASS | 2 journal entries, titled and non-empty |
| 55 | character.statistics | PASS | battles 12 won, 2 lost, 18420 m travelled |
| 56 | character.default_context | PASS | a default context is empty, Mortal, and syncs vitals from attributes |
| 57 | context.default | PASS | 1 character, player id 1 |
| 58 | context.invalid_player_id | PASS | player id 0 is coerced to 1 |
| 59 | context.add_lookup | PASS | add returns the new context, duplicate add returns the existing one (2 characters) |
| 60 | context.missing_id | PASS | an unknown id resolves to null through both overloads |
| 61 | context.player_switch | PASS | switching to a registered id works and an unknown id is rejected |
| 62 | context.stable_reference | PASS | adding a character does not invalidate an earlier reference |
| 63 | context.remove | PASS | player protected: yes, removal works, repeat removal rejected |
| 64 | ui.config.defaults | PASS | Tab opens the sheet, F3 opens the developer overlay, layout sizes are positive |
| 65 | ui.registry.complete | PASS | 15 registered panels, each PanelId exactly once |
| 66 | ui.registry.categories | PASS | every category is named and populated; only Debug and Developer Inspector are developer-only |
| 67 | ui.input.policy | PASS | hidden ok, sheet captures, overlay does not capture, wheel released |
| 68 | ui.input.panel_selection | PASS | an invalid panel id is ignored and a valid one is accepted |
| 69 | ui.input.keyboard_walk | PASS | visited 15 of 15 panels, wraps forward yes, backward yes |
| 70 | ui.panel.content | PASS | 15 panels laid out, content height 172 .. 1886 |
| 71 | ui.panel.render | PASS | 15 panels rendered, signatures distinct: yes, minimum 64 sampled colors |
| 72 | ui.input.wheel_scroll | PASS | scrolled frame changed: yes, reverse wheel restored: yes |
| 73 | ui.overlay.render | PASS | drawn: yes, scrolled: yes, restored: yes |
| 74 | ui.overlay.suppressed | PASS | the developer overlay does not draw over the open sheet |
| 75 | ui.panel.bare_view | PASS | the debug panel renders a distinct placeholders-only frame when presentation data is absent |

## Summary

- Passed: 75
- Failed: 0
- Determinism: the digest depends only on fixed context data, UI layout math, and check outcomes, never on wall-clock time or rasterization.
