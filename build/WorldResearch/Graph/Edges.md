# Graph — Edges

`DOC-GRAPH-EDGES` · status: active · updated: REV-0002 · edge count: 104 · safe_use: see per edge

**Format:** `ID | From | → type → | To | Basis | Auth | Conf | Cls | Sim implication`
Edge types are the closed vocabulary mandated in Part 3. All A4 bases cite wiki pages read at production time; `R` = recall pending DEBT-001.

## Region & settlement skeleton
| ID | From | Type | To | Basis | Auth | Cnf | Cls | Implication |
|---|---|---|---|---|---|---|---|---|
| E-001 | ENT-LOC-QINGMAO | located_in | ENT-REG-SB | W:SB mountain list | A4 | H | Canon | World placement of the reference mountain. |
| E-002 | ENT-LOC-GUYUE-VILLAGE | located_in | ENT-LOC-QINGMAO | CLM-SOC-003 + R | A4+R | H | Canon | Village sits on the reference mountain. |
| E-003 | ENT-CLAN-GUYUE | controls | ENT-LOC-GUYUE-VILLAGE | CLM-SOC-003 + R | A4+R | H | Canon | Clan = settlement owner. |
| E-004 | ENT-CLAN-GUYUE | belongs_to | ENT-REG-SB | W:SB clan list | A4 | H | Canon | Regional membership. |
| E-005 | ENT-CLAN-BAI-QM | located_in | ENT-LOC-QINGMAO | W:SB clan list | A4 | M | Canon | Second clan on the mountain → neighbor politics. |
| E-006 | ENT-CLAN-WU | controls | ENT-REG-SB | CLM-WORLD-008 | A4 | M | Canon | Overlord clan caps all local powers. |
| E-007 | ENT-CLAN-SHANG | controls | ENT-LOC-SHANG-CITY | CLM-WORLD-009 | A4 | H | Canon | Trade hub ownership. |
| E-008 | ENT-CLAN-CHAI | located_in | ENT-LOC-REDJADE-WHIRLPOOL | CLM-ECON-007 | A4 | M | Canon | Super-force sits on the richest site. |
| E-009 | ENT-CLAN-BA | located_in | ENT-LOC-REDJADE-WHIRLPOOL | CLM-ECON-007 | A4 | M | Canon | Same, south shore. |
| E-010 | ENT-CLAN-XIA | located_in | ENT-LOC-REDJADE-WHIRLPOOL | CLM-ECON-007 | A4 | M | Canon | Same, east. |
| E-011 | ENT-REG-SB | contains | ENT-CLAN-WU | CLM-WORLD-008 | A4 | M | Canon | Region contains overlord. |
| E-012 | ENT-REG-SB | contains | ENT-LOC-REDJADE-WHIRLPOOL | CLM-ECON-006 | A4 | H | Canon | Map feature inside region. |

## People ↔ clan
| ID | From | Type | To | Basis | Auth | Cnf | Cls | Implication |
|---|---|---|---|---|---|---|---|---|
| E-013 | ENT-PERS-FANGYUAN | belongs_to | ENT-CLAN-GUYUE | CLM-SOC-008 + R | A4+R | H | Canon | Protagonist origin anchors tone. |
| E-014 | ENT-PERS-FANGZHENG | belongs_to | ENT-CLAN-GUYUE | CLM-SOC-014 + R | R | M | Canon | Draft canon pairing. |
| E-015 | ENT-PERS-FANGYUAN | originates_from | ENT-REG-SB | CLM-HIST-010 | A4 | H | Canon | Birthplace claim (verified). |
| E-016 | ENT-PERS-GUYUE-BO | belongs_to | ENT-CLAN-GUYUE | R ch≈1-50 | R | M | Canon | Leader identity draft. |
| E-017 | ENT-PERS-GUYUE-BO | used_for | ENT-ROLE-CLANLEADER | R | R | M | Canon | Person fills role. |
| E-018 | ENT-PERS-FIRSTGEN-GUYUE | originates_from | ENT-CLAN-GUYUE | W:nav(FirstGenGuYue) | A4 | M | Canon | Founder node anchored by wiki page existence. |
| E-019 | ENT-PERS-FLOWER-WINE-MONK | associated_with | ENT-LOC-QINGMAO | R (legend) | R | L | Canon | Mountain legend figure; verify before use. |
| E-020 | ENT-PERS-RENZU | precedes | ENT-ERA-REMOTE | CLM-HIST-005 | A4 | H | Canon | Myth precedes all eras. |

## Gu ↔ mechanics
| ID | From | Type | To | Basis | Auth | Cnf | Cls | Implication |
|---|---|---|---|---|---|---|---|---|
| E-021 | ENT-GU-CLASS-MORTAL | requires | ENT-MECH-PRIMEVALESSENCE | CLM-GU-006 | A4+R | H | Canon | Activation fuel. |
| E-022 | ENT-GU-CLASS-MORTAL | requires | ENT-RES-GUFOOD | CLM-GU-005 | A4+R | H | Canon | Upkeep cost. |
| E-023 | ENT-GU-CLASS-MORTAL | requires | ENT-MECH-APERTURE | CLM-CULT-003 + R | A4+R | H | Canon | Gu are refined into the aperture. |
| E-024 | ENT-MECH-KILLERMOVE | contains | ENT-GU-CLASS-MORTAL | CLM-GU-007 | A4 | H | Canon | Killer moves are made of Gu. |
| E-025 | ENT-MECH-KILLERMOVE | consumes | ENT-MECH-PRIMEVALESSENCE | CLM-GU-007 | A4 | H | Canon | Essence cost per activation. |
| E-026 | ENT-MECH-KILLERMOVE | requires | ENT-MECH-ATTAINMENT | CLM-GU-012 | A4 | H | Canon | Knowledge gates design. |
| E-027 | ENT-MECH-GUFORMATION | depends_on | ENT-MECH-KILLERMOVE | CLM-GU-010 | A4 | H | Canon | Formations are a subtype. |
| E-028 | ENT-MECH-GUHOUSE | depends_on | ENT-MECH-GUFORMATION | CLM-GU-010 | A4 | H | Canon | Houses are a formation subtype. |
| E-029 | ENT-MECH-REFINEMENT | consumes | ENT-RES-GUMATERIALS | CLM-GU-017 | A4+R | M | Canon | Crafting input. |
| E-030 | ENT-MECH-REFINEMENT | consumes | ENT-RES-PRIMEVALSTONE | CLM-ECON-003 | A4 | H | Canon | Stones directly supply refinement. |
| E-031 | ENT-MECH-REFINEMENT | produces | ENT-GU-CLASS-MORTAL | CLM-GU-017 | A4+R | M | Canon | Crafting output. |
| E-032 | ENT-MECH-DAOMARKS | regulates | ENT-MECH-PATHS | CLM-GU-014 | A4 | H | Canon | Paths are dao-mark families. |
| E-033 | ENT-MECH-PATHS | influences | ENT-MECH-KILLERMOVE | CLM-GU-012/014 | A4 | H | Canon | Path attainment shapes combos. |
| E-034 | ENT-GU-CLASS-IMMORTAL | transforms_into | ENT-GU-CLASS-MORTAL | CLM-CULT-013 (leftover qi refines R5 Gu up) | A4 | M | Canon | (Reverse edge recorded at E-035.) |
| E-035 | ENT-MECH-ASCENSION | transforms_into | ENT-GU-CLASS-IMMORTAL | CLM-CULT-013 | A4 | M | Canon | Ascension mints immortal Gu from rank-5 Gu. |
| E-036 | ENT-GU-FATE | regulates | ENT-MECH-RANKLADDER | CLM-HIST-007 | A4 | H | Canon | Fate Gu historically capped destiny; broken by Red Lotus. |
| E-037 | ENT-GU-LIFESPAN | regulates | ENT-MECH-RANKLADDER | CLM-HIST-008 | A4 | M | Canon | Lifespan scarcity = heaven's leash on venerables. |

## Cultivation loop
| ID | From | Type | To | Basis | Auth | Cnf | Cls | Implication |
|---|---|---|---|---|---|---|---|---|
| E-038 | ENT-MECH-APERTURE | produces | ENT-MECH-PRIMEVALESSENCE | CLM-CULT-003/004 | A4 | H | Canon | Aperture generates essence. |
| E-039 | ENT-MECH-APTITUDE | regulates | ENT-MECH-RANKLADDER | CLM-CULT-006 | A4 | H | Canon | Talent gates rank. |
| E-040 | ENT-RES-PRIMEVALSTONE | influences | ENT-MECH-RANKLADDER | CLM-ECON-004 | A4 | H | Canon | Money substitutes for talent at bottlenecks. |
| E-041 | ENT-MECH-RANKLADDER | requires | ENT-MECH-TRIBULATION | CLM-CULT-012/014 | A4 | H | Canon | 5→6 and immortal steps need tribulations. |
| E-042 | ENT-MECH-ASCENSION | precedes | ENT-MECH-TRIBULATION | CLM-CULT-012 | A4 | H | Canon | Three qi first, then disaster. |
| E-043 | ENT-MECH-TENEXTREME | conflicts_with | ENT-MECH-RANKLADDER | CLM-CULT-011 (no barriers) | A4 | H | Canon | Outlier physiques ignore bottlenecks. |
| E-044 | ENT-MECH-CEREMONY | produces | ENT-MECH-APTITUDE | CLM-SOC-005/007 | A4+R | M | Canon | Ceremony reveals aptitude publicly. |
| E-045 | ENT-MECH-CEREMONY | requires | ENT-MECH-APERTURE | CLM-SOC-005 | A4+R | M | Canon | Ceremony opens the aperture. |
| E-046 | ENT-MECH-RANKLADDER | influences | ENT-ROLE-ELDER | CLM-CULT-008 | A4 | H | Canon | Rank 3+ → elder eligibility. |
| E-047 | ENT-MECH-RANKLADDER | influences | ENT-ROLE-VILLAGER | CLM-WORLD-010 | A4 | H | Canon | Mortals kneel; rank orders society. |

## Economy
| ID | From | Type | To | Basis | Auth | Cnf | Cls | Implication |
|---|---|---|---|---|---|---|---|---|
| E-048 | ENT-RES-SPIRITSPRING | produces | ENT-RES-PRIMEVALSTONE | CLM-ECON-001 | A4 | H | Canon | Springs mint currency. |
| E-049 | ENT-LOC-REDJADE-WHIRLPOOL | contains | ENT-RES-SPIRITSPRING | CLM-ECON-006 | A4 | M | Canon | Tens of thousands of unstable springs. |
| E-050 | ENT-RES-SPIRITSPRING | produces | ENT-RES-GUMATERIALS | CLM-ECON-008 | A4 | M | Canon | Essence-rich waters breed materials. |
| E-051 | ENT-RES-PRIMEVALSTONE | used_for | ENT-MECH-RANKLADDER | CLM-ECON-004 | A4 | H | Canon | Fuel for advancement. |
| E-052 | ENT-RES-PRIMEVALSTONE | used_for | ENT-MECH-REFINEMENT | CLM-ECON-003 | A4 | H | Canon | Crafting fuel. |
| E-053 | ENT-CLAN-GUYUE | consumes | ENT-RES-PRIMEVALSTONE | CLM-ECON-012 + R | A4+R | M | Inf | Clans burn stones on stipends, Gu, advancement. |
| E-054 | ENT-CLAN-GUYUE | produces | ENT-RES-PRIMEVALSTONE | CLM-ECON-012 + R (levies/taxes) | A4+R | M | Inf | Clan gathers stones from members/sites. |
| E-055 | ENT-ROLE-MERCHANT | trades_with | ENT-ROLE-VILLAGER | CLM-ECON-009 | A4+R | M | Inf | Local market layer. |
| E-056 | ENT-LOC-SHANG-CITY | trades_with | ENT-REG-SB | CLM-WORLD-009 | A4 | H | Canon | Hub-and-spoke trade. |
| E-057 | ENT-CLAN-SHANG | trades_with | ENT-CLAN-GUYUE | CLM-ECON-009 + R | A4+R | M | Inf | Caravan connection (draft). |
| E-058 | ENT-MECH-REFINEMENT | consumes | ENT-RES-PRIMEVALSTONE | duplicate-of-E-052 | — | — | — | Deprecated duplicate; archived REV-0002. |
| E-059 | ENT-RES-GUMATERIALS | transforms_into | ENT-GU-CLASS-MORTAL | CLM-GU-013/017 | A4+R | M | Canon | Materials become Gu via recipes. |
| E-060 | ENT-CLAN-GUYUE | protects | ENT-ROLE-VILLAGER | CLM-POL-006 | A4+R | H | Inf | Protection contract. |
| E-061 | ENT-ROLE-VILLAGER | consumes | ENT-RES-PRIMEVALSTONE | R (taxes) | R | M | Inf | Mortals pay in stones/labor. |

## Society & institutions
| ID | From | Type | To | Basis | Auth | Cnf | Cls | Implication |
|---|---|---|---|---|---|---|---|---|
| E-062 | ENT-CLAN-GUYUE | contains | ENT-ORG-ACADEMY | CLM-SOC-005 | A4+R | M | Canon | Clan runs its school. |
| E-063 | ENT-ORG-ACADEMY | produces | ENT-ROLE-STUDENT | CLM-SOC-005 | A4+R | M | Canon | Academy outputs students. |
| E-064 | ENT-ROLE-STUDENT | requires | ENT-MECH-CEREMONY | CLM-SOC-005 | A4+R | M | Canon | Students graduate via ceremony. |
| E-065 | ENT-CLAN-GUYUE | regulates | ENT-MECH-CLANLAW | CLM-POL-003 | A4+R | M | Canon | Clan owns its law. |
| E-066 | ENT-MECH-CLANLAW | regulates | ENT-ROLE-VILLAGER | CLM-POL-003/004 | A4+R | M | Inf | Law reaches everyone. |
| E-067 | ENT-MECH-CLANLAW | regulates | ENT-ROLE-GUARD | CLM-POL-004 | A4+R | M | Inf | Guards enforce. |
| E-068 | ENT-ROLE-CLANLEADER | controls | ENT-MECH-CLANLAW | CLM-POL-001 | A4+R | M | Canon | Leader = judge. |
| E-069 | ENT-ROLE-CLANLEADER | controls | ENT-MECH-MISSIONS | CLM-POL-005 | A4+R | M | Canon | Leader controls reward flow. |
| E-070 | ENT-MECH-MISSIONS | produces | ENT-RES-PRIMEVALSTONE | CLM-POL-005 | A4+R | M | Canon | Missions pay stones. |
| E-071 | ENT-ROLE-HUNTER | consumes | ENT-MECH-MISSIONS | CLM-NPC-003 | A4+R | M | Inf | Hunters live off the board. |
| E-072 | ENT-ROLE-GUARD | belongs_to | ENT-CLAN-GUYUE | CLM-NPC-004 | A4+R | M | Inf | Guards are clan staff. |
| E-073 | ENT-MECH-BEASTTIDE | influences | ENT-ROLE-VILLAGER | CLM-SOC-011 | A4+R | H | Canon | Tide drives civilian fear/behavior. |
| E-074 | ENT-MECH-BEASTTIDE | influences | ENT-MECH-CLANLAW | CLM-SOC-011 + R | A4+R | M | Inf | Crises change enforcement (mobilization rules). |
| E-075 | ENT-BEAST-WILD | causes | ENT-MECH-BEASTTIDE | CLM-WORLD-005 | A4 | H | Canon | Beasts are the threat source. |
| E-076 | ENT-ROLE-HUNTER | produces | ENT-RES-GUMATERIALS | CLM-NPC-003 | A4+R | M | Inf | Hunting harvests materials. |
| E-077 | ENT-ROLE-ELDER | regulates | ENT-MECH-MISSIONS | CLM-POL-002/005 | A4+R | M | Inf | Elders adjudicate tasks. |
| E-078 | ENT-CLAN-GUYUE | associated_with | ENT-CLAN-BAI-QM | W:SB (same mountain) | A4 | M | Canon | Neighbor-clan relation (type unverified: ally/rival). |

## History
| ID | From | Type | To | Basis | Auth | Cnf | Cls | Implication |
|---|---|---|---|---|---|---|---|---|
| E-079 | ENT-ERA-IMMEMORIAL | precedes | ENT-ERA-REMOTE | CLM-HIST-001 | A4 | H | Canon | Era chain. |
| E-080 | ENT-ERA-REMOTE | precedes | ENT-ERA-OLDEN | CLM-HIST-001 | A4 | H | Canon | Era chain. |
| E-081 | ENT-ERA-OLDEN | precedes | ENT-ERA-MEDIEVAL | CLM-HIST-001 | A4 | H | Canon | Era chain. |
| E-082 | ENT-ERA-MEDIEVAL | precedes | ENT-ERA-LATE | CLM-HIST-001 | A4 | H | Canon | Era chain. |
| E-083 | ENT-ERA-LATE | precedes | ENT-ERA-CURRENT | CLM-HIST-001 | A4 | H | Canon | Era chain. |
| E-084 | ENT-ERA-IMMEMORIAL | contains | ENT-PERS-RENZU | CLM-HIST-005 | A4 | H | Canon | Ren Zu era placement. |
| E-085 | ENT-RACE-VARIANT | associated_with | ENT-ERA-REMOTE | CLM-WORLD-011 | A4 | H | Canon | Variant humans dominated early eras. |
| E-086 | ENT-VEN-REDLOTUS | causes | ENT-GU-FATE (damage) | CLM-HIST-007 | A4 | H | Canon | Fate broken → future open. |
| E-087 | ENT-VEN-SPECTRALSOUL | originates_from | ENT-REG-SB | CLM-HIST-010 | A4 | H | Canon | Regional venerable birthright. |
| E-088 | ENT-VEN-PARADISEEARTH | originates_from | ENT-REG-SB | CLM-HIST-010 | A4 | H | Canon | Same. |
| E-089 | ENT-PERS-FANGYUAN | originates_from | ENT-REG-SB | CLM-HIST-010 | A4 | H | Canon | Same. |
| E-090 | ENT-VEN-GIANTSUN | associated_with | ENT-MECH-PATHS (Luck) | CLM-HIST-009 | A4 | M | Canon | Luck path founder pairing. |
| E-091 | ENT-VEN-GENESISLOTUS | produces | ENT-MECH-KILLERMOVE (battlefield inheritance) | W:KillerMove trivia | A4 | M | Canon | #1 battlefield killer move inheritance. |
| E-092 | ENT-PERS-RENZU | produces | ENT-MECH-PATHS (Human path inheritance) | CLM-HIST-006 | A4 | H | Canon | Legends of Ren Zu = first inheritance. |
| E-093 | ENT-ORG-HEAVENLYCOURT | regulates | ENT-FAC-RIGHTEOUS | W:Venerable (titles by HT opinion) | A4 | M | Canon | HT arbitrates righteous status. |
| E-094 | ENT-FAC-DEMONIC | conflicts_with | ENT-FAC-RIGHTEOUS | CLM-POL-007 | A4+R | H | Canon | Core faction axis. |
| E-095 | ENT-FAC-DEMONIC | associated_with | ENT-REG-SB | W:SB (bizarre dress of demonic) | A4 | M | Canon | Demonic presence in region. |
| E-096..E-100 | ENT-VEN-* (each of 10) | belongs_to | respective ENT-ERA-* | CLM-HIST-003/004 | A4 | H | Canon | Venerable-era membership (10 edges; see GraphIndex for expansion). |

## Clans ↔ region power
| ID | From | Type | To | Basis | Auth | Cnf | Cls | Implication |
|---|---|---|---|---|---|---|---|---|
| E-101 | ENT-CLAN-WU | influences | ENT-FAC-RIGHTEOUS | CLM-WORLD-008 | A4 | M | Canon | Overlord anchors righteous rule. |
| E-102 | ENT-CLAN-SHANG | associated_with | ENT-FAC-RIGHTEOUS | CLM-WORLD-008/009 | A4 | M | Canon | Trade city inside righteous order. |
| E-103 | ENT-REG-SB | contains | ENT-RACE-VARIANT | W:nav + R | A4+R | L | Canon | Variant presence unverified in SB; future research. |
| E-104 | ENT-LOC-GUYUE-VILLAGE | hides | ENT-RES-FLOWERWINE | R (wine cellar legend) | R | L | Hyp | Draft: hidden legacy cache under the village. |

---

**Isolated nodes:** none — all 81 nodes have at least one edge (E-103 and E-104 are low-confidence placeholders; see `GraphIndex.md`).
