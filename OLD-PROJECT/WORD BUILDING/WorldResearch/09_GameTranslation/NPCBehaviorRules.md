---
doc_id: DOC-09-03
canonical_title: NPC Behavior Rules
status: active
coverage_pct: 80
confidence_pct: 70
simulation_priority: Core
importance_class: Primary
evidence_density: medium
dependencies: [DOC-08-*, DOC-05-05, DOC-06-02]
referenced_by: [HumanReport]
updated_token: REV-0002
safe_use: SAFE
---

# NPC Behavior Rules

## 1. Canonical description (of the rule system's basis)
Derived behavior rules that operationalize the verified social physics: rank-ordered society (kneel-norm A4), rank-role mapping (A4), protection contract (inference), stone economy (A4), law-as-enforcement-probability (reconstructed), speech registers (inference on verified substrate).

## 2. Claim ledger summary
CLM-GAME-004 · CLM-WORLD-010 · CLM-CULT-007..010 · CLM-POL-006/010 · CLM-SOC-013.

## 3. Dependency table
| Field | Value |
|---|---|
| Topic ID | DOC-09-03 |
| Inputs | actor state (rank/role/lineage/mood), context (place/audience), events |
| Outputs | dialogue register, gestures, decisions, schedule changes |
| Ownership | simulation/AI teams |
| Location | all village spaces |
| Consumers | dialogue system, animation, event scripts |
| Producers | believable social life |
| Constraints | every rule traces to a claim; violations are events |
| Interactions | all Core systems |
| Historical origin | rank-ordered clan society |
| Downstream consequences | NPC believability |
| Simulation priority | Core |
| Canonical coverage | 80% (of the behavior task) |

## 4. Graph connections
Role nodes ENT-ROLE-* · E-047, E-060, E-066/067.

## 5. Simulation relevance — the rule tables

**R1. Register rule (dialogue).** Compute `register = f(relative_rank, faction, audience_public?)`:
- inferior→superior (any gap): mortal-deferential if either side is mortal; peer-formal if both Gu Masters.
- superior→inferior: power-blunt as the gap grows; blunt + generous = terrifying kindness (use sparingly).
- merchant override: register-switching per customer (identity behavior, DOC-08-02).
- **Violation events:** failed kneel, public backtalk, taboo words → logged as social incidents with witnesses.

**R2. Kneel/posture rule (animation, A4-verified norm).** Any mortal in the presence of a Gu Master (rank ≥1) defaults to deference posture unless performing a role that exempts them (guard on duty speaking *to* an elder still defers verbally). Automatic, universal, non-optional.

**R3. Authority override rule (decisions).** An order from a higher authority node cancels lower ones (verified rank-role mapping). Guards never enforce against rank ≥3; elders never countermand the leader publicly (council politics is private).

**R4. Protection-contract rule (obligations).** Members owe: mission availability, levies (stones/labor), obedience to clan law; in exchange they may call for protection. Non-payment → escalating sanction ladder (DOC-06-03). This rule should be *visible* (levy days, mission board) or the world reads as texture-less.

**R5. Fear floor (tides).** Tide signs (hunter silence, beast movements) raise village-wide fear; fear modifies: curfew compliance, market prices (hoarding), guard alertness, gossip content. Post-tide: grief + reputation re-ranking + succession pressure if leaders fell.

**R6. Economy pressure rule (motivation).** Every Gu Master NPC tracks `burn = Gu food + essence use + advancement goal`; when burn > income, behavior switches to need-mode: extra missions, loans, risky choices, resentment of stipend policy. This single rule generates most villager-and-student story content.

**R7. Knowledge asymmetry rule (information).** NPCs know: public ceremony results, public verdicts, caravan news. NPCs don't know: others' private stones, hidden caches, travelers' real strength. Implement per-NPC knowledge sets; rumors propagate via gossip/caravan edges with decay.

**R8. Faction label rule (law).** Righteous/demonic is an assigned label (A4, W:Venerable phrasing); NPCs react to labels (hospitality, prices, alarms), not to hidden natures. Mislabeling someone = reputation event.

## 6. Unknowns
Registers need corpus validation against chapter dialogue (DEBT-011); tide-warning signs unspecified (UNK-018).

## 7. Revision notes
- REV-0002: initial publication; R1/R3/R5/R8 map 1:1 to verified or reconstructed-logic claims; the rest are derived and labeled.
