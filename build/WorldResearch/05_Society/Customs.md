---
doc_id: DOC-05-04
canonical_title: Customs
status: active
coverage_pct: 40
confidence_pct: 50
simulation_priority: Optional
importance_class: Support
evidence_density: low
dependencies: [DOC-05-01, DOC-05-02]
referenced_by: [DOC-08-*]
updated_token: REV-0002
safe_use: COND
---

# Customs

## 1. Canonical description
Verified customs (A4, W:SouthernBorder):
- **Marriage marker:** a woman wears thick ball-shaped **jade earrings** after marriage/consummation "to show that she had successfully become one with her man" (CLM-SOC-012).
- **Dress codes:** clans share basically the same attire; **demonic Gu Masters wear bizarre dresses** — clothing visually encodes faction (CLM-SOC-012).
- **Material culture:** bamboo paper suited to the moist climate (CLM-SOC-012).
- **Deference ritual:** mortals kneel to Gu Masters (CLM-WORLD-010).
- **Draft canon (recall, unverified):** founder-veneration and descendant naming (CLM-SOC-014, UNSAFE); ancestor rites, funerals, festivals — **no verified content**; presumed but unconfirmed: offerings at ceremony, tide-mourning rites.

## 2. Claim ledger summary
CLM-SOC-010/012/014 · CLM-WORLD-010.

## 3. Dependency table
| Field | Value |
|---|---|
| Topic ID | DOC-05-04 |
| Inputs | lineage events (births, marriages, deaths), tide outcomes |
| Outputs | ritual calendar, visual identity, legitimacy performances |
| Ownership | clan customs |
| Location | village spaces (hall, graves, homes) |
| Consumers | NPC dialogue, art direction, event design |
| Producers | social cohesion, status signaling |
| Constraints | thin canon beyond the verified set |
| Interactions | customs → speech registers (DOC-05-05) |
| Historical origin | clan/kinship tradition |
| Downstream consequences | playable ceremonies; gossip content |
| Simulation priority | Optional |
| Canonical coverage | 40% |

## 4. Graph connections
Role nodes (dress/faction: E-095); no dedicated custom edges yet.

## 5. Simulation relevance
- **Visual faction grammar is verified:** same-robes = clan, bizarre-dress = demonic — implement as automatic NPC dress rules by faction.
- **Wearables as status tokens** (jade earrings) show the canon encodes life-status in appearance — a pattern to extend carefully (label extensions Hypothesis).
- Do **not** invent festivals for the AI package; if the game needs a festival, add one explicitly labeled Hypothesis in DOC-09-02.

## 6. Unknowns
UNK-060 funerals & ancestor rites · UNK-061 festivals/calendar feasts · UNK-062 courtship & marriage arrangement rules · UNK-063 taboos (food, speech, dates).

## 7. Revision notes
- REV-0002: initial publication; kept Optional and thin by design (no invented culture).
