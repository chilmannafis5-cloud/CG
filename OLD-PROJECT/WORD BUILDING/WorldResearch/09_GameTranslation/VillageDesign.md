---
doc_id: DOC-09-02
canonical_title: Village Design
status: active
coverage_pct: 85
confidence_pct: 75
simulation_priority: Core
importance_class: Primary
evidence_density: medium
dependencies: [DOC-05-01, DOC-05-02, DOC-05-03, DOC-06-04, DOC-07-01, DOC-07-03]
referenced_by: [HumanReport]
updated_token: REV-0002
safe_use: SAFE
---

# Village Design — First Playable Village Blueprint

## 1. Canonical description (of the design's basis)
**CLM-GAME-001 (design inference):** the first village is a canon-composite modeled on the Gu Yue clan village archetype: a small-to-middle Southern Border clan on a forested mountain (Qing Mao Mountain pattern, A4), fortified against beast tides (A4), self-sufficient (A4), kinship-organized (A4), with an academy, a mission system (draft), a market space, and — critically — **a resource question** (spring/stone source) that defines its politics.

## 2. Claim ledger summary
CLM-GAME-001/005 · CLM-SOC-001..012 · CLM-WORLD-003/005/010 · CLM-ECON-001..009.

## 3. Dependency table
| Field | Value |
|---|---|
| Topic ID | DOC-09-02 |
| Inputs | canon village facts (above) |
| Outputs | buildable space + population + calendar |
| Ownership | design team |
| Location | one mountain, one fortified village + wilds |
| Consumers | engine (structures), writers (spaces), sim (events) |
| Producers | the playable world |
| Constraints | every element traces to a claim or is labeled Hypothesis |
| Interactions | all Core systems (DOC-09-01) |
| Historical origin | Gu Yue archetype (draft canon) |
| Downstream consequences | NPC schedules, event calendar |
| Simulation priority | Core |
| Canonical coverage | 85% (of the design task) |

## 4. Graph connections
ENT-LOC-GUYUE-VILLAGE, ENT-LOC-QINGMAO, ENT-ORG-ACADEMY · E-001..E-005.

## 5. Simulation relevance — the blueprint

**A. Spaces (each = a system):**
| Space | Canon anchor | System it runs |
|---|---|---|
| Palisade wall + gate + watch posts | fortification vs tides (A4) | defense sim; law checkpoint; aura-scan point |
| Clan leader's courtyard/hall | leader authority (draft) | court, decisions, stipends, audience scenes |
| Elders' courtyards | elder tier (A4 rank mapping) | domains: missions, law, academy, vault |
| Academy (学堂) | draft canon pipeline | teaching, ceremony staging, student cliques |
| Mission hall / board (draft) | mission system (draft canon) | the core loop UI |
| Market street + stalls | trade tier 1 (draft; hubs A4) | prices, merchants, rumors |
| Mortal quarters + fields/terraces | kinship village (A4) | labor, levies, morale, gossip |
| Water source + (optional) spring/seep | spirit springs (A4; local instance = UNK-005) | stone economy — THE politics object |
| Ancestor/founder shrine (draft) | founder veneration (UNSAFE claim) | legitimacy scenes (keep minimal) |
| Hidden cache (draft; Flower Wine legacy, UNSAFE) | recall legend | legacy plot, gated discovery |
| Beast pens / butchery / storehouse (hypothesis) | materials chain | inventory flow, tide provisions |

**B. Population (Hypothesis, tunable):** 800–1,500 total; ~60–70% mortal families; 15–30 active low-rank Gu Masters (rank 1–2); 3–6 elders (rank 3), leader rank 3–4; aligned with verified small/middle-clan role mapping (rank 3 = elder-level, CLM-CULT-008).

**C. Calendar (Hypothesis):** 4 seasons (wet-season flavor verified-adjacent via bamboo paper note); annual Awakening Ceremony (draft: age ~15); tide season as a bounded danger window (cadence UNK-018); caravan arrival every 2–4 weeks (draft).

**D. First three events (design inference):** 1) Awakening Ceremony (sorting drama), 2) first wolf-tide-scale beast tide (defense + losses + politics), 3) caravan arrival with a rare-Gu rumor (economy + temptation). Each is a stress-test for a different Core system.

## 6. Unknowns
UNK-006 population · UNK-056 building inventory · UNK-005 local spring · UNK-018 tide cadence — all flagged; defaults above are Hypothesis, not canon.

## 7. Revision notes
- REV-0002: initial publication. Rule: any UNSAFE claim used here (founder shrine, wine cache) must be replaceable without breaking the layout.
