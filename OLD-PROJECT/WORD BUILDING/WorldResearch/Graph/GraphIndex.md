# Graph Index

`DOC-GRAPH-INDEX` · status: active · updated: REV-0002 · safe_use: SAFE

## Statistics
| Metric | Value |
|---|---|
| Nodes | 81 (Regions 5 · Locations 5 · Clans 7 · People 6 · Gu 7 · Mechanics 18 · Resources 6 · Roles 7 · Eras 6 · Factions 2 · Institutions 2 · Venerables 10 · Beasts/Races 2) |
| Edges | 104 typed, directional edges (E-058 deprecated duplicate, archived) |
| Edge types used | located_in, belongs_to, controls, produces, consumes, requires, depends_on, influences, precedes, causes, regulates, trades_with, protects, hides, contains, originates_from, transforms_into, used_for, associated_with, conflicts_with |
| Edge types unused so far | inherits_from (no verified lineage chain yet — candidate: clan-founder → current clan once First Gen Gu Yue is verified) |
| Claims wired | 96 of 106 claims referenced by ≥1 edge or node; 10 GAME-class claims are design-layer and intentionally not graph edges |

## Node clusters → documents
| Cluster | Node IDs | Primary docs |
|---|---|---|
| World structure | ENT-REG-*, ENT-LOC-* | 01_World/* |
| Cultivation | ENT-MECH-APERTURE/PRIMEVALESSENCE/APTITUDE/RANKLADDER/ASCENSION/TRIBULATION/TENEXTREME | 02_Cultivation/* |
| Gu system | ENT-GU-*, ENT-MECH-KILLERMOVE/GUFORMATION/GUHOUSE/REFINEMENT/DAOMARKS/PATHS/ATTAINMENT | 03_Gu/* |
| History | ENT-ERA-*, ENT-VEN-*, ENT-PERS-RENZU | 04_History/* |
| Society | ENT-CLAN-*, ENT-ROLE-*, ENT-ORG-ACADEMY, ENT-MECH-CEREMONY/CLANLAW/MISSIONS/BEASTTIDE | 05_Society/*, 06_Politics/* |
| Economy | ENT-RES-*, ENT-LOC-SHANG-CITY, ENT-LOC-REDJADE-WHIRLPOOL | 07_Economy/* |
| NPC | ENT-ROLE-* | 08_NPC/* |
| Translation | (no nodes — design layer) | 09_GameTranslation/* |

## Isolated / weakly anchored nodes
| Node | Status | Missing relationship |
|---|---|---|
| ENT-PERS-FLOWER-WINE-MONK | weak anchor (E-019, recall-only) | needs: legacy location, era, rank — verify in chapters before any use |
| ENT-RES-FLOWERWINE | weak anchor (E-104, hypothesis) | needs: canon confirmation that a wine cache exists on Qing Mao Mountain |
| ENT-LOC-WEDDING-LAKE | unanchored (name only from wiki location list) | needs: any canon description; candidate for Optional flavor |
| ENT-CLAN-BAI-QM | anchored by name only (E-005/E-078) | needs: relation type to Gu Yue clan (ally/rival/neutral) |

## Expansion queue (recursive research rule)
Highest downstream simulation value first:
1. `ENT-CLAN-GUYUE` internals (leader, elders, lineage, income) — Core.
2. `ENT-LOC-GUYUE-VILLAGE` anatomy (buildings, spaces, routines) — Core.
3. `ENT-MECH-MISSIONS` detail (task types, rewards, enforcement) — Core.
4. `ENT-MECH-BEASTTIDE` detail (frequency, composition, aftermath) — Core.
5. `ENT-RES-SPIRITSPRING` local instance on/near Qing Mao Mountain (does the reference mountain have one?) — Core economy question.
6. `ENT-MECH-CLANLAW` case examples — Core law system.
7. Gu starter set (rank 1–2 common Gu of a mountain village) — Core loadout.
8. `ENT-CLAN-BAI-QM` relation — Important.
9. Shang city caravan economics — Important.
10. Venerable inheritances — Future Expansion (do not pull forward).

## Maintenance rules
- New node → check for existing alias first (no duplicates); place in cluster; give priority + importance; wire ≥1 edge or mark isolated with missing relationship.
- New edge → must cite basis (wiki page and/or claim ID), class, confidence, implication.
- Deprecated edge/node → move to `Archive/DeprecatedNodes.md` with reason; never delete silently.
- E-096..E-100 are stored collapsed for space; expand to explicit rows when the graph is machine-ingested.
