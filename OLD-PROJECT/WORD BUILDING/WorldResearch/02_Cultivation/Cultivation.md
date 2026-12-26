---
doc_id: DOC-02-01
canonical_title: Cultivation
status: active
coverage_pct: 85
confidence_pct: 85
simulation_priority: Core
importance_class: Primary
evidence_density: high
dependencies: [DOC-02-02, DOC-02-03, DOC-02-04, DOC-07-01, DOC-CLAIMS]
referenced_by: [DOC-03-01, DOC-06-01, DOC-08-*, DOC-09-01]
updated_token: REV-0002
safe_use: SAFE
---

# Cultivation

## 1. Canonical description
Cultivation is the world's central machine. Verified structure (A4, W:Cultivation):

- **Nine ranks.** Gu Masters: ranks 1–5 (mortal). Gu Immortals: ranks 6–9. Mortals are the unopened (CLM-CULT-001).
- **Twenty mortal steps.** Each mortal rank = 4 stages: initial, middle, upper, peak (CLM-CULT-002).
- **The core loop.** Cultivate by refining the aperture walls with primeval essence; when walls can refine no further, shatter them to advance; the aperture then produces essence of the higher rank (CLM-CULT-003).
- **Named essence tiers.** R1 Green Copper → R2 Red Steel → R3 White Silver → R4 Yellow Golden → R5 Purple Crystal (CLM-CULT-004). Immortal essences: R6 Green Grape, R7 Red Date, R8 White Litchi, R9 Yellow Apricot (CLM-CULT-005).
- **Aptitude gates rank.** Achievable rank is primarily dependent on aptitude (CLM-CULT-006); large-realm barriers harden as one rises; Ten Extreme Physiques advance without barriers (CLM-CULT-011).
- **Social mapping (A4-verified rank-role table).** Rank 2: weakest true Gu Masters, the clan young, cannot travel alone. Rank 3: real career start, elder-level in small/middle clans. Rank 4: patriarch-level in small/middle clans, elder in big clans, travels almost unhindered. Rank 5: mortal peak, overlord of the mortal world, stands behind big clans, seldom seen (CLM-CULT-007..010).
- **Rough talent distribution.** "Generally speaking, it is not bad if five out of ten people have talent" (W:Cultivation trivia) — the calibration anchor for character generation (CLM-GAME-003).

## 2. Claim ledger summary
CLM-CULT-001..016 (mortal portion primary here; immortal portion deferred per CLM-GAME-006).

## 3. Dependency table
| Field | Value |
|---|---|
| Topic ID | DOC-02-01 |
| Inputs | aptitude (creation stat), primeval stones (fuel), Gu (tools), food/upkeep |
| Outputs | rank = power, mobility, legal weight, social role eligibility |
| Ownership | self; resources owned/clan-controlled |
| Location | everywhere; institutions vary |
| Consumers | clan role assignment, law enforcement weighting, economy demand |
| Producers | personal combat power, labor capacity, social status |
| Constraints | essence capacity; bottlenecks; stone supply; mental energy |
| Interactions | stones→speed (E-040); rank→roles (E-046/047); rank→mobility (DOC-01-04) |
| Historical origin | system since Ren Zu-era inheritances (CLM-HIST-006) |
| Downstream consequences | the entire village power pyramid |
| Simulation priority | Core |
| Canonical coverage | 85% (mortal) |

## 4. Graph connections
ENT-MECH-APERTURE, ENT-MECH-PRIMEVALESSENCE, ENT-MECH-APTITUDE, ENT-MECH-RANKLADDER, ENT-MECH-TENEXTREME · edges E-038..E-047.

## 5. Simulation relevance
- **Progression = attrition + fuel, not XP.** The verified loop (fill walls → shatter walls) suggests modeling advancement as a resource-burning process with failure/plateau states, tuned by aptitude.
- **Rank must drive three curves at once:** combat power, mobility freedom (DOC-01-04), and authority weight (who can order whom, who kneels — E-047). A rank increase without social-consequence updates would break canon feel.
- **Elder threshold at rank 3** and **patriarch at rank 4** are verified role gates: NPC authority assignment should be derived from rank, not free-assigned.
- **"5 of 10 have talent"** is the only canon-anchored distribution stat — use it as the character-gen base rate, with grade thresholds kept tunable (CLM-GAME-003).

## 6. Unknowns
UNK-001 aptitude grade conversion thresholds · UNK-002 essence capacity numbers per rank/stage · UNK-003 cultivation speed multipliers · UNK-004 mortal lifespans by rank · immortal-layer detail deferred (UNK-033).

## 7. Revision notes
- REV-0002: initial publication; mortal loop A4-verified (SAFE). Immortal layer scoped to Future Expansion by design (CLM-GAME-006).
