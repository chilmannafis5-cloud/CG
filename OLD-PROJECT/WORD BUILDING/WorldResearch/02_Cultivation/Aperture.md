---
doc_id: DOC-02-03
canonical_title: Aperture
status: active
coverage_pct: 75
confidence_pct: 75
simulation_priority: Core
importance_class: Primary
evidence_density: high
dependencies: [DOC-02-01, DOC-02-02]
referenced_by: [DOC-03-01, DOC-09-01]
updated_token: REV-0002
safe_use: SAFE
---

# Aperture

## 1. Canonical description
- The **aperture** (空窍) is the cultivator's inner organ-system: opened in the unawakened at the Awakening Ceremony (draft canon, CLM-SOC-005), it becomes a "primeval sea" at rank 1 (W:Cultivation rank-1 note: "the Gu Master had just opened his primeval sea").
- **Walls.** The aperture has walls whose refinement level defines the current stage; cultivation refines walls with primeval essence, then **shatters** them to advance — broken walls "give way to that of the next minor realm, or in case of a rank up, to that of the next rank" (CLM-CULT-003, A4).
- **Production.** The aperture produces primeval essence of the rank corresponding to its current state (CLM-CULT-003/004).
- **Ascension transform.** At immortal ascension the mortal aperture is completely crushed; heaven qi and earth qi nurture it; success births an **immortal aperture** in which a **blessed land** forms (CLM-CULT-012/013, A4) — Future Expansion scope (CLM-GAME-006).
- Wiki maintains dedicated pages for Aperture, Mortal Aperture, Immortal Aperture (page-existence corroboration).

## 2. Claim ledger summary
CLM-CULT-003/004/012/013 · CLM-SOC-005.

## 3. Dependency table
| Field | Value |
|---|---|
| Topic ID | DOC-02-03 |
| Inputs | aptitude (wall quality), primeval stones (essence supply) |
| Outputs | essence regeneration, Gu housing (Gu are refined into the aperture, draft), advancement state |
| Ownership | personal |
| Location | inside the cultivator |
| Consumers | Gu activation, killer moves, refinement |
| Producers | primeval essence |
| Constraints | wall refinement ceilings; shatter-timing risk; essence capacity |
| Interactions | stones refill essence (E-051); ceremony opens it (E-045) |
| Historical origin | foundational system |
| Downstream consequences | pacing of all progression |
| Simulation priority | Core |
| Canonical coverage | 75% |

## 4. Graph connections
ENT-MECH-APERTURE · E-023, E-038, E-045 · ENT-MECH-ASCENSION (Future Expansion).

## 5. Simulation relevance
- Model the aperture as a **tank + refinery + workshop**: essence pool (tank), production rate (refinery, scaled by rank), and Gu storage (workshop, draft-canon rule that Gu live refined inside the aperture — verify in DEBT-004 pass).
- The **shatter moment** is a natural dramatic state change: implement breakthrough as a discrete event with preconditions (full walls), costs (essence dump), and risk — matching the canon loop exactly.
- Essence production differing **per rank** means a rank-2's income-generating capacity (via Gu) outstrips rank-1's mechanically, not just numerically.

## 6. Unknowns
UNK-002 capacity numbers · UNK-037 whether aperture space limits Gu count (slot rule) · UNK-038 aperture-opening failure rules (can one fail to open? mortality?).

## 7. Revision notes
- REV-0002: initial publication.
