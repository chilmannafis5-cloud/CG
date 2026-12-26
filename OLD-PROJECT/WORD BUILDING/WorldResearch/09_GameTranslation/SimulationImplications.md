---
doc_id: DOC-09-01
canonical_title: Simulation Implications
status: active
coverage_pct: 90
confidence_pct: 80
simulation_priority: Core
importance_class: Primary
evidence_density: high
dependencies: [all topic docs, DOC-CLAIMS]
referenced_by: [HumanReport]
updated_token: REV-0002
safe_use: SAFE
---

# Simulation Implications

## 1. Canonical description (of the translation itself)
This document converts verified canon structure into build order and system requirements. Everything canon-grounded is marked; design choices are labeled.

## 2. Claim ledger summary
CLM-GAME-001..006 + the canonical loops cited below.

## 3. Dependency table
| Field | Value |
|---|---|
| Topic ID | DOC-09-01 |
| Inputs | all Knowledge-layer docs + Claim Ledger |
| Outputs | system build order, data models, tunables list |
| Ownership | engine/simulation teams |
| Location | — |
| Consumers | engine builders, simulation designers |
| Producers | implementable specifications |
| Constraints | Core scope only; immortal layer fenced (CLM-GAME-006) |
| Interactions | — |
| Historical origin | — |
| Downstream consequences | first playable village |
| Simulation priority | Core |
| Canonical coverage | 90% (of the translation task) |

## 4. Graph connections
Consumes the entire graph; no new nodes.

## 5. Simulation relevance — the canon-mandated system list

**A. Build order (design inference, priority-ranked):**
1. **Cultivation core loop** — aperture {essence pool, wall stage, production rate}; rank ladder 1–5 × 4 stages; shatter-breakthrough event; aptitude multiplier. *All verified (DOC-02-*).*
2. **Primeval stone economy** — stones as currency+fuel; drain-to-dust sink; spring as the mint; clan vault, stipends, levies. *Verified spine (DOC-07-01/03).*
3. **Clan authority graph** — leader/elders/roles keyed to verified rank thresholds (rank 3 elder / rank 4 patriarch); authority score = f(rank, role, resources, reputation). *DOC-06-01.*
4. **Mission board** — clan needs → tasks → stones/Gu rewards; access rules by lineage/rank. *Draft canon, load-bearing (DOC-06-04).*
5. **Beast tide crisis** — periodic village-wide event: warning signs (hunters), mobilization, defense (walls/guards), casualties, aftermath politics. *Verified frame (DOC-05-02).*
6. **NPC role simulation** — six roles with schedules, moods, registers (DOC-08-*, DOC-09-03).
7. **Gu inventory & upkeep** — one-ability items; food + essence + attention costs; killer moves as loadout recipes (DOC-03-*).
8. **Law & enforcement** — offense/detection/sanction pipeline with power-weighted override (DOC-06-02/03).
9. **Trade layer** — village market + caravan scheduler + Shang-hub abstraction (DOC-07-02).

**B. Data models (minimal viable):**
- `Actor {id, role, rank, stage, aptitude, lineage, essence, stones, Gu[], knownMoves[], mood, reputation}`
- `Clan {vault_stones, granary, GuVault[], lawCode, missionBoard[], members[], springClaims[]}`
- `Village {structures[], schedules[], events[], rumorPool[], morale}`
- `World {day, season(hyp), ecologySpawns[], caravanSchedule[], tideRisk}`

**C. Tunables that canon leaves open (never hardcode as canon):** aptitude conversion thresholds (UNK-001), stipend amounts (UNK-009), prices (UNK-015), tide cadence (UNK-018), lifespans (UNK-004).

**D. Anti-goals for the engine:** no XP-from-kills abstraction (advancement is resource-burning); no alignment system (righteous/demonic is a *label others assign*, verified); no generic fantasy tropes (constitution §12).

## 6. Unknowns
See UnknownsRegister — the tunables list above is its simulation-side mirror.

## 7. Revision notes
- REV-0002: initial publication; build order reflects claim safe-use flags (Core items are the SAFE/COND set; no UNSAFE claim feeds any Core system).
