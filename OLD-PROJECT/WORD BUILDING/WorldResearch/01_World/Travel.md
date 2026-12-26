---
doc_id: DOC-01-04
canonical_title: Travel
status: active
coverage_pct: 50
confidence_pct: 55
simulation_priority: Important
importance_class: Secondary
evidence_density: medium
dependencies: [DOC-01-01, DOC-01-02, DOC-02-01]
referenced_by: [DOC-07-02, DOC-08-02]
updated_token: REV-0002
safe_use: SAFE
---

# Travel

## 1. Canonical description
- **Terrain cost.** Southern Border's mountains/forest are "easy to defend, hard to attack, making long-distance travel a huge expenditure" (CLM-WORLD-006, A4).
- **Rank-gated mobility.** Rank 2 Gu Masters "cannot travel alone in the Southern Border region as most threats could kill them easily"; rank 3 "can protect oneself and travel in the region"; rank 4 "can travel almost unhindered" (CLM-CULT-007..009, A4). Travel freedom is a direct function of rank — a verified mobility ladder.
- **Trade arteries.** Trade runs through caravans and the Shang Clan's number-one trade city (CLM-ECON-009, CLM-WORLD-009).
- **Hidden movers.** The region's many secluded cultivators move unseen by normal society (CLM-WORLD-007) — travel exists at tiers the village never observes.
- Non-verified (recall, COND): movement Gu and beast-mounted travel exist for higher ranks; region-crossing is exceptional for mortals.

## 2. Claim ledger summary
CLM-WORLD-006/007/009 · CLM-CULT-007..009 · CLM-ECON-009.

## 3. Dependency table
| Field | Value |
|---|---|
| Topic ID | DOC-01-04 |
| Inputs | geography costs, rank ladder |
| Outputs | mobility rules, caravan schedules, escort economy |
| Ownership | roads/trails de facto clan territories; trade city hub |
| Location | Southern Border network |
| Consumers | trade sim, mission system, NPC schedules |
| Producers | caravan income, information flow |
| Constraints | rank-gated safety; terrain expenditure |
| Interactions | travel ↔ trade ↔ law enforcement reach |
| Historical origin | fortified-village pattern (CLM-WORLD-005) |
| Downstream consequences | village isolation; news lag; escort missions |
| Simulation priority | Important |
| Canonical coverage | 50% |

## 4. Graph connections
E-056, E-057 (trade edges) · ENT-ROLE-MERCHANT · ENT-LOC-SHANG-CITY.

## 5. Simulation relevance
- Implement **mobility tier = f(rank)**: rank 1–2 should not roam alone without risk of death; this verified ladder is the cleanest way to make progression change *behavior*, not just stats.
- **Caravans** are the natural periodic event: schedule, cargo, guards, risk; they connect the village economy to the wider world and carry news/rumors (information lag is a feature).
- **Escort/guard missions** fall out directly as the mission board's risk tier (DOC-06-04).

## 6. Unknowns
UNK-026 typical inter-village distances/times · UNK-031 movement Gu availability at low rank · UNK-032 region-crossing rules.

## 7. Revision notes
- REV-0002: initial publication; mobility ladder is A4-verified and marked SAFE.
