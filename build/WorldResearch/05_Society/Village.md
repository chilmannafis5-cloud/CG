---
doc_id: DOC-05-02
canonical_title: Village
status: active
coverage_pct: 70
confidence_pct: 60
simulation_priority: Core
importance_class: Primary
evidence_density: medium
dependencies: [DOC-05-01, DOC-06-04, DOC-07-02, DOC-CLAIMS]
referenced_by: [DOC-09-02, DOC-08-*]
updated_token: REV-0002
safe_use: SAFE
---

# Village

## 1. Canonical description
Verified village-level facts (A4, W:SouthernBorder unless noted):
- Villages are **fortified** against beast tides (CLM-WORLD-005); they sit on mountains, "villages after villages" per mountain, held by kinship (CLM-SOC-001).
- Villages are **clan-run and self-sufficient** (CLM-SOC-002); mortals kneel to Gu Masters (CLM-WORLD-010).
- The village economy mixes **mortal labor** (farming/labor) with **Gu Master functions** (hunting, guarding, gathering) (CLM-SOC-010, draft).
- Recurring crisis: **beast tides** requiring full mobilization (CLM-SOC-011).
- Material culture: bamboo paper suited to moist weather; clans share similar attire; demonic Gu Masters dress bizarrely; marriage custom of jade earrings (CLM-SOC-012).
- Draft anatomy (recall, for the reference Gu Yue village): palisade/wall, clan leader's courtyard, elders' courtyards, **academy**, mission/administration hall (draft), market space, mortal housing quarters, fields and terraces, wells/water source, hidden legacy cache (draft — Flower Wine Monk's cellar, UNSAFE).

## 2. Claim ledger summary
CLM-SOC-001/002/005/007/010..012 · CLM-WORLD-005/010 · CLM-GAME-001.

## 3. Dependency table
| Field | Value |
|---|---|
| Topic ID | DOC-05-02 |
| Inputs | clan decisions, stone flow, food, materials, news |
| Outputs | safety, order, trained talent, surplus, taxes |
| Ownership | clan (territory, hall, academy, vault) |
| Location | Qing Mao Mountain (reference) |
| Consumers | members, neighboring clans (trade), caravans |
| Producers | farm output, hunted materials, refined items, information |
| Constraints | walls, food, stones, morale, tide risk |
| Interactions | tide events (E-073/074); missions (E-069/070); law (E-066/067) |
| Historical origin | founder-era settlement pattern |
| Downstream consequences | NPC daily schedules; crisis politics |
| Simulation priority | Core |
| Canonical coverage | 70% |

## 4. Graph connections
ENT-LOC-GUYUE-VILLAGE, ENT-LOC-QINGMAO · E-002, E-003, E-060..E-078 cluster.

## 5. Simulation relevance
- **Spaces = institutions.** Every canonical space is a system: wall/gates (law enforcement surface + tide defense), academy (talent pipeline), hall (mission board + court), market (price discovery), fields (mortal economy), elders' courtyards (authority nodes), hidden cache (legacy plot). See DOC-09-02 for the build-ready blueprint.
- **Daily routine as simulation output.** A believable village needs schedules: mortals to fields at dawn, students to academy, guards rotating, hunters out with daylight, elders receiving petitioners. Routines should be derived from roles (DOC-08-*), not authored per-NPC.
- **Crisis events re-rank everyone.** Tide outcomes (losses, heroism, failures) should permanently modify reputation, authority, and grief state — the verified kinship structure means casualties propagate socially.

## 6. Unknowns
UNK-006 village population scale · UNK-056 building inventory of the canon reference village · UNK-057 water source details · UNK-012 punishment examples from village life (see law docs).

## 7. Revision notes
- REV-0002: initial publication. Draft anatomy is a design scaffold (labeled); canonical anchor points are the fortification, kinship, kneel-norm, and tide cycle.
