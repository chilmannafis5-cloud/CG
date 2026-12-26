---
doc_id: DOC-05-01
canonical_title: Clan
status: active
coverage_pct: 70
confidence_pct: 65
simulation_priority: Core
importance_class: Primary
evidence_density: medium
dependencies: [DOC-01-01, DOC-02-01, DOC-06-01, DOC-CLAIMS]
referenced_by: [DOC-05-02, DOC-06-04, DOC-07-01, DOC-08-*]
updated_token: REV-0002
safe_use: SAFE
---

# Clan

## 1. Canonical description
The Southern Border clan is the verified basic institution of the world (A4, W:SouthernBorder):

- **Composition & logic.** Clans hole up in fortified mountain villages; membership by blood/kinship; "blood ties sustained the hierarchy, and clansmen were the target for nurturing, accumulating slowly and growing at a stable pace, keeping a pure bloodline" (CLM-SOC-001/002). Clans are **self-sufficient**.
- **Hierarchy (verified rank anchors + draft structure).** Clan leader (族长) at top → elders (verified rank-3+ threshold in small/middle clans; rank-4 patriarch-level) → core lineage → branch members → mortals/servants (CLM-SOC-004, CLM-CULT-008/009).
- **Talent policy.** Clansmen are "the target for nurturing" — the clan invests resources into its own blood; outsiders/loners are structurally disadvantaged (the wiki documents **Lone Cultivators** as a distinct, disadvantaged class — page-existence corroboration).
- **Orphans.** The clan raises the orphaned children of its own (draft canon: protagonist Fang Yuan is a clan orphan) (CLM-SOC-008).
- **Founder veneration.** Clans trace themselves to founders (wiki: "First Gen Gu Yue" page); naming traditions re-use the founder's name (draft, CLM-SOC-014 — UNSAFE until verified).
- **Reference clan.** Gu Yue Clan of Qing Mao Mountain — a small-to-middle clan; a Bai Clan shares the mountain (CLM-SOC-003, A4).

## 2. Claim ledger summary
CLM-SOC-001..005, 008, 014 · CLM-CULT-008/009 · CLM-POL-001/002/006.

## 3. Dependency table
| Field | Value |
|---|---|
| Topic ID | DOC-05-01 |
| Inputs | births/awakenings (talent), stones, food, materials |
| Outputs | protection, education, missions, law, Gu (lending/grants) |
| Ownership | clan owns territory, vault, spring rights (if any) |
| Location | one fortified mountain village (+ satellite hamlets, draft) |
| Consumers | members (stipends), elders (projects), markets (surplus) |
| Producers | taxes/levies, hunting/gathering output, trained Gu Masters |
| Constraints | bloodline policy; resource ceiling; beast tides; super-clan politics |
| Interactions | protection contract (E-060); law (E-065..E-068); academy (E-062/063) |
| Historical origin | founder settlement; deep-time human clustering |
| Downstream consequences | succession, branch politics, orphan loyalty debts |
| Simulation priority | Core |
| Canonical coverage | 70% |

## 4. Graph connections
ENT-CLAN-GUYUE (+BAI-QM, WU, SHANG, CHAI, BA, XIA) · ENT-ORG-ACADEMY · edges E-003..E-018, E-060..E-063, E-078.

## 5. Simulation relevance
- **The clan is the game's central economic and legal agent.** Model it as an agent with: vault (stones), granary/upkeep pool, Gu inventory, mission board, law code, and a kinship graph. Every NPC's opportunity set is computed from their position in that graph.
- **Membership tiers drive behavior:** core lineage gets cultivation investment; branch members get obligations; mortals get protection and kneel. NPC ambition content (marry in, adopt, betray, defect) falls out of tier boundaries.
- **Verified self-sufficiency** means the village economy simulation can be mostly closed: imports (caravans) are upside, not survival — this keeps the first playable economy tractable.
- **Orphan policy** is a ready-made protagonist/PC entry path with built-in loyalty debt and low starting status.

## 6. Unknowns
UNK-006 clan size (population) of the reference village · UNK-007 elder count/council rules · UNK-008 main-vs-branch formal privileges · UNK-055 adoption/marriage-in rules · UNK-054 clan founding date.

## 7. Revision notes
- REV-0002: initial publication. Founder naming tradition flagged UNSAFE (CLM-SOC-014) — do not build on it until verified.
