---
doc_id: DOC-08-01
canonical_title: Guard
status: active
coverage_pct: 55
confidence_pct: 50
simulation_priority: Core
importance_class: Support
evidence_density: low
dependencies: [DOC-06-01, DOC-06-02, DOC-05-02]
referenced_by: [DOC-09-03]
updated_token: REV-0002
safe_use: COND
---

# Guard

## 1. Canonical description
Role profile (inference built on verified clan/law structure; the role itself is draft canon): guards are low-rank (rank 1–2) clan Gu Masters — or trusted mortals for menial watch — assigned by the clan to patrol walls, gates, and the market; they enforce clan law, watch for beast-tide signs, and check killer-move auras of strangers (aura sensing is canon-verified mechanics, CLM-GU-007).

**Plausible behavior pattern (derived):**
- **Motives:** steady stones, standing in the clan, mild authority over mortals; few guards expect to rise far — the post is a job, not a career peak.
- **Fears:** being blamed for a breach; a stranger stronger than their backup; tide nights.
- **Behavior:** rigid by the book with the weak (checking, small extortions possible), extremely deferential upward (any rank-3 elder overrides them instantly — verified rank logic, CLM-CULT-008).
- **Speech:** mortal-deferential to cultivators above them; clipped commands to mortals; report-style sentences upward ("Elder, all quiet at the east gate").
- **Corruption vector:** small bribes to look away (smuggling, curfew breaks) — believable and mechanically useful.

## 2. Claim ledger summary
CLM-NPC-004 · CLM-CULT-007/008 · CLM-POL-003/004/010 · CLM-GU-007 (aura).

## 3. Dependency table
| Field | Value |
|---|---|
| Topic ID | DOC-08-01 |
| Inputs | patrol schedules, law code, tide alerts, orders |
| Outputs | detection events, arrests, reports |
| Ownership | clan staff |
| Location | walls, gates, market, paths |
| Consumers | law system, leader's information state |
| Producers | safety, deterrence, grievances |
| Constraints | rank ceiling (personal power); backup distance |
| Interactions | guards ↔ merchants (checks), ↔ strangers (aura scan) |
| Historical origin | fortified-village defense (A4 frame) |
| Downstream consequences | crime/detection gameplay |
| Simulation priority | Core |
| Canonical coverage | 55% (inference-heavy) |

## 4. Graph connections
E-067, E-072 · ENT-ROLE-GUARD.

## 5. Simulation relevance
- Guards are the **interface between law and physics**: implement their detection roll as (patrol coverage × offender stealth × aura telltale) and their enforcement decision as power-symmetric retreat (verified: they cannot arrest up).
- **Schedule visibility:** guards should visibly rotate (dawn/midday/dusk/night shifts) — cheap atmosphere and honest windows for player/NPC mischief.

## 6. Unknowns
UNK-086 canon examples of village watch duties · UNK-087 armament (do they carry Gu or weapons?).

## 7. Revision notes
- REV-0002: initial publication; profile is a derived archetype pending chapter examples (DEBT-010).
