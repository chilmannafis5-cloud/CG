---
doc_id: DOC-01-02
canonical_title: Geography
status: active
coverage_pct: 55
confidence_pct: 60
simulation_priority: Important
importance_class: Primary
evidence_density: medium
dependencies: [DOC-01-01, DOC-CLAIMS]
referenced_by: [DOC-07-03, DOC-09-02]
updated_token: REV-0002
safe_use: SAFE
---

# Geography

## 1. Canonical description
- **Scale.** The world surface is boundless; Southern Border alone exceeds seven-to-eight Earth-surface areas; only heights ≥10,000 ft qualify as "mountains"; Southern Border has "a hundred thousand mountains" (CLM-WORLD-004, A4). Treat scale as **qualitative vastness**, not literal cartography.
- **Rivers.** Three great rivers cross Southern Border — **Red Dragon, Jade Dragon, Yellow Dragon** — cutting it into segments; Red Dragon intersects both others (CLM-ECON-006).
- **The whirlpool.** At the Red–Jade intersection, tens of thousands of **unstable spirit springs** appear and vanish "every breath," drenching the banks in primeval energy; Paradise Earth IV rated it Southern Border's densest primeval-energy site; the Chai, Ba, Xia clans base themselves there (CLM-ECON-006/007).
- **Settlement logic.** Hostile, cruel environment → humans build fortified mountain villages (CLM-WORLD-005); terrain is easy to defend, hard to attack; long-distance travel is a huge expenditure (CLM-WORLD-006).
- **Named reference anchor.** Qing Mao Mountain, home of the Gu Yue clan (and a Bai clan) (CLM-SOC-003, E-001/002/005).

## 2. Claim ledger summary
CLM-WORLD-003..006 · CLM-ECON-006/007/008 · CLM-SOC-001/003.

## 3. Dependency table
| Field | Value |
|---|---|
| Topic ID | DOC-01-02 |
| Inputs | world partition (DOC-01-01) |
| Outputs | terrain costs, site values, settlement placement rules |
| Ownership | confluences/mountains controlled by clans; springs are natural but claimable |
| Location | Southern Border (primary) |
| Consumers | map builder, pathfinding, economy, military sim |
| Producers | spirit springs (stones, materials); defended villages (safety) |
| Constraints | no canonical world map scale; treat as qualitative |
| Interactions | rivers → springs → materials → clans (E-048..E-050) |
| Historical origin | human clustering driven by beast threat (CLM-WORLD-005) |
| Downstream consequences | village-isolation economy; caravan routes between mountains |
| Simulation priority | Important |
| Canonical coverage | 55% |

## 4. Graph connections
ENT-LOC-QINGMAO, ENT-LOC-REDJADE-WHIRLPOOL · edges E-001, E-008..E-012, E-048..E-050.

## 5. Simulation relevance
- **Terrain = cost function.** Movement between villages should be expensive and risky (CLM-WORLD-006): this makes locality, caravan scheduling, and escort missions structurally important rather than decorative.
- **Sites create geopolitics.** A spring site concentrates currency generation; its instability (springs appear/vanish) creates a natural dynamic-resource mechanic: scouts, claims, conflicts, windfall economics.
- **Defense-shaped settlements.** Palisades/fortification are canon-native; village layout simulation should include wall integrity, gates, and sightlines as first-class state.
- **Reference mountain.** Qing Mao Mountain is the verified anchor for the first playable region; its canon inventory includes two clans (Gu Yue, Bai) — instant neighbor politics.

## 6. Unknowns
UNK-005 whether Qing Mao Mountain itself has a spirit spring or stone source · UNK-026 distances/travel times between villages · UNK-027 what lies beyond the reference mountain (nearest trade town) · beast habitats mapping.

## 7. Revision notes
- REV-0002: initial publication. Scale claim flagged COND (wiki text strains literal belief; treated as qualitative vastness).
