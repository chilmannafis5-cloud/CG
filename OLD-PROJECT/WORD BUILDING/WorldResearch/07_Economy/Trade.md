---
doc_id: DOC-07-02
canonical_title: Trade
status: active
coverage_pct: 55
confidence_pct: 55
simulation_priority: Important
importance_class: Secondary
evidence_density: medium
dependencies: [DOC-07-01, DOC-01-04]
referenced_by: [DOC-08-02, DOC-09-02]
updated_token: REV-0002
safe_use: SAFE
---

# Trade

## 1. Canonical description
- **Currency:** primeval stones are the mortal Gu world's hard currency (CLM-ECON-002, A4).
- **Trade tiers (verified frame + draft):**
  1. **Village market** — mortal goods, food, basics; stones as reserve currency (draft; consistent with self-sufficient clans, CLM-SOC-002).
  2. **Caravans** — inter-village/inter-mountain links; travel is a "huge expenditure" (CLM-WORLD-006), so caravans are capitalized, guarded, and risk-priced (draft mechanics; A4 frame).
  3. **Trade city** — the Shang Clan's city is Southern Border's number one trade hub (CLM-WORLD-009, A4); big Gu/material deals happen here, not in villages.
- **What trades (draft, canon-consistent):** beast materials, herbs, refinement materials, mortal goods, information; **Gu themselves** (see DOC-07-04); stone-laden spring output at the confluence (A4 site).
- **Security economics:** roads are dangerous (rank 2 cannot travel alone, CLM-CULT-007); escorts and guards are a standing service market.

## 2. Claim ledger summary
CLM-ECON-002/009/010 · CLM-WORLD-006/009 · CLM-CULT-007 · CLM-NPC-005.

## 3. Dependency table
| Field | Value |
|---|---|
| Topic ID | DOC-07-02 |
| Inputs | surpluses (materials, stones), security, information |
| Outputs | price discovery, imports (rare Gu), news, relationships |
| Ownership | merchants/caravans; hub owned by Shang Clan |
| Location | village market → mountain trails → trade city |
| Consumers | cultivators (materials/Gu), clans (bulk), mortals (goods) |
| Producers | every producer node; caravans produce information too |
| Constraints | travel cost; bandits/beasts; power asymmetry |
| Interactions | trade ↔ law (contracts), NPC merchants (brokers) |
| Historical origin | inter-clan complementarity; hub geography |
| Downstream consequences | price tables; caravan events; rumor system |
| Simulation priority | Important |
| Canonical coverage | 55% |

## 4. Graph connections
E-055..E-057 · ENT-ROLE-MERCHANT, ENT-LOC-SHANG-CITY.

## 5. Simulation relevance
- **Two-speed commerce:** local barter+stones in the village; stone-denominated big deals at the city. A village Gu Master's rare windfall (a valuable Gu) should feel *location-locked* — it must travel to be realized, creating escort/mission hooks (canon-aligned, since travel is expensive and deadly).
- **Caravans as periodic world events:** arrival = new goods, new prices, new rumors, new NPCs. One scheduler, huge atmosphere yield.
- **Information is cargo:** with dangerous roads, news travels with traders — model rumor propagation through caravan arrivals for authentic information lag.

## 6. Unknowns
UNK-015 price anchors · UNK-078 caravan organization (guilds? families?) · UNK-079 tolls/tariffs between clan territories · UNK-080 currency fungibility at village level (do mortals ever hold stones?).

## 7. Revision notes
- REV-0002: initial publication.
