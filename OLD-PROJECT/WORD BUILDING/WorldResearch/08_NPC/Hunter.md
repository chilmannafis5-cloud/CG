---
doc_id: DOC-08-05
canonical_title: Hunter
status: active
coverage_pct: 55
confidence_pct: 50
simulation_priority: Important
importance_class: Support
evidence_density: low
dependencies: [DOC-03-03, DOC-06-04, DOC-01-04]
referenced_by: [DOC-09-03]
updated_token: REV-0002
safe_use: COND
---

# Hunter

## 1. Canonical description
Role profile (derived from verified ecology + mission frame): hunters are rank 1–2 Gu Masters (plus skilled mortal trackers) who leave the village to harvest beasts and materials, guided by essence-rich zones (rivers, springs — verified material richness, CLM-ECON-008) and tide signs. They are the village's risk-takers and its early-warning network.

**Plausible behavior pattern (derived):**
- **Motives:** mission rewards (stones/Gu), private windfalls (a Gu nest, a rare herb), reputation as courage.
- **Fears:** dying unheard; debts to the clan for lost equipment; being outshone by a luckier rival.
- **Behavior:** superstitious, route-disciplined (never alone beyond the ridge — verified: rank 2 cannot travel alone safely, CLM-CULT-007); secretive about good spots (a hunter's map is his capital); heavy drinkers of stories when home.
- **Speech:** terse in the field; colorful in the tavern/market — boast-modesty blend ("this one merely survived"); information sold reluctantly, traded gladly.
- **Economic role:** primary supplier of beast materials and wild-Gu intelligence; first casualties in tides (verified tide mobilization frame, CLM-SOC-011).

## 2. Claim ledger summary
CLM-NPC-003 · CLM-CULT-007 · CLM-ECON-008/009 · CLM-SOC-011.

## 3. Dependency table
| Field | Value |
|---|---|
| Topic ID | DOC-08-05 |
| Inputs | ecology state (spawns, springs), missions, weather/season (hypothesis) |
| Outputs | materials, meat, intelligence, tide warnings |
| Ownership | harvests personal; mission quotas owed to clan |
| Location | wilds, trails, field camps |
| Consumers | refiners, kitchens, merchants, clan vault |
| Producers | materials, maps, warnings |
| Constraints | personal rank; distance from backup |
| Interactions | hunters ↔ ecology ↔ missions; guards (gate logs) |
| Historical origin | fortified-village survival economy |
| Downstream consequences | expedition gameplay; tide预警 events |
| Simulation priority | Important |
| Canonical coverage | 55% |

## 4. Graph connections
E-071, E-076 · ENT-ROLE-HUNTER, ENT-BEAST-WILD, ENT-RES-GUMATERIALS.

## 5. Simulation relevance
- **Hunters convert geography into income** — they are the playable proof of the ecology→economy chain (E-048..E-050). Their route choices visualize the risk gradient.
- **Intelligence role:** returning hunters update the village's beast map and rumor pool; their silence (missing party) should be the *first* tide signal — organic crisis escalation.
- **Secret-spot economics:** private knowledge (a Gu nest) vs clan claim rules (everything big belongs to the clan, draft) creates the classic poaching dilemma — canon-consistent tension.

## 6. Unknowns
UNK-095 canon hunting methods (Gu-assisted tracking?) · UNK-096 quota/sharing rules · UNK-018 tide warning signs.

## 7. Revision notes
- REV-0002: initial publication.
