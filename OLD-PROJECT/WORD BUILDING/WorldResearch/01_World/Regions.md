---
doc_id: DOC-01-01
canonical_title: Regions
status: active
coverage_pct: 60
confidence_pct: 65
simulation_priority: Important
importance_class: Primary
evidence_density: medium
dependencies: [DOC-00, DOC-01-02, DOC-01-04, DOC-CLAIMS]
referenced_by: [DOC-07-02, DOC-09-02]
updated_token: REV-0002
safe_use: SAFE
---

# Regions

## 1. Canonical description
The Gu world's surface is partitioned into five regions: **Central Continent 中州, Northern Plains 北原, Western Desert 西漠, Eastern Sea 东海, Southern Border 南疆** (CLM-WORLD-001/002). Only Southern Border is deeply documented here; it is the mandated scope for the first playable village. Verified Southern Border structure (A4):

- **Clan system.** Humans hole up in fortified mountain villages organized as clans, bound by blood and kinship; clans are self-sufficient; bloodlines are deliberately kept "pure"; clansmen are the nurturing target (CLM-WORLD-003, CLM-SOC-002).
- **Terrain of villages.** "A hundred thousand mountains"; on every mountain, villages after villages (CLM-WORLD-004, CLM-SOC-001).
- **Power pyramid.** Righteous clans rule; the **Wu Clan** is overlord for generations; thirteen super clans/forces; at the river confluence richest in primeval energy sit the **Chai, Ba, Xia** clans; the **Shang Clan** runs the number one trade city (CLM-WORLD-008/009, CLM-ECON-006/007).
- **Social norm.** Mortals kneel to Gu Masters (CLM-WORLD-010).
- **Hidden depth.** Southern Border has the most secluded cultivators of the five regions; many immortals live and die unknown (CLM-WORLD-007).
- **Deep history.** Southern Border birthed Spectral Soul DV, Paradise Earth IV, and Fang Yuan (CLM-HIST-010).
- **Regional path affinity.** Dominant dao marks: Earth Path & Poison Path (CLM-WORLD-012).

The other four regions are **named but not yet researched** (see Unknowns). The wiki's structure guarantees their canon pages exist; their social systems (Central Continent sects, Northern Plains tribes, etc.) are UNVERIFIED in this package and must not be asserted in design.

## 2. Claim ledger summary
CLM-WORLD-001..012 · CLM-HIST-010 · see `Claims/ClaimLedger.md`.

## 3. Dependency table
| Field | Value |
|---|---|
| Topic ID | DOC-01-01 |
| Inputs | none (top-level partition) |
| Outputs | region contexts for every other system |
| Ownership | regions are not owned; sub-areas are clan-controlled |
| Location | world surface |
| Consumers | travel, trade, law, NPC scope, map builder |
| Producers | regional differentiation of paths, economy, politics |
| Constraints | verified canon exists only for Southern Border |
| Interactions | clans ↔ region power (E-004, E-006, E-101) |
| Historical origin | post-Immemorial human spread (CLM-WORLD-011) |
| Downstream consequences | first village is a Southern Border clan village |
| Simulation priority | Important |
| Canonical coverage | 60% (SB deep, others name-only) |

## 4. Graph connections
Nodes ENT-REG-* · edges E-001..E-012, E-095, E-101..E-103.

## 5. Simulation relevance
- The **region is the legal and economic jurisdiction unit**: law, currency, and social norms change at borders (CLM-POL-009). A simulation needs per-region rule sets even if only one is populated.
- **Southern Border's clan-village pattern** is the template for the first playable space: kinship graph → authority ladder → protection contract (E-060).
- **The overlord/super-clan layer** provides off-map pressure: a small clan's autonomy is bounded by powers it cannot see (rank 5 "seldom seen", CLM-CULT-010) — ideal for background politics without on-screen actors.
- **Regional path affinity** (earth/poison) skews local Gu markets and materials — a regional loot/economy table hook.

## 6. Unknowns
UNK-021 Central Continent structure · UNK-022 Northern Plains structure · UNK-023 Western Desert structure · UNK-024 Eastern Sea structure · region boundary specifics · inter-region travel corridors (see DOC-01-04).

## 7. Revision notes
- REV-0002: initial publication. Southern Border content wiki-verified; other regions intentionally left unasserted.
