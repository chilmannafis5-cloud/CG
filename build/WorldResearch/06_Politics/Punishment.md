---
doc_id: DOC-06-03
canonical_title: Punishment
status: active
coverage_pct: 50
confidence_pct: 45
simulation_priority: Core
importance_class: Secondary
evidence_density: low
dependencies: [DOC-06-01, DOC-06-02]
referenced_by: [DOC-08-01, DOC-09-03]
updated_token: REV-0002
safe_use: COND
---

# Punishment

## 1. Canonical description
No verified punishment catalog was located in the available material. **Reconstructed sanction ladder (Inference from clan-logic + rank norms; treat as design scaffold):**

| Tier | Sanction | Typical trigger (hypothesis) | Cost bearer |
|---|---|---|---|
| 1 | Fine (stones) / restitution | theft, negligence, debt | offender |
| 2 | Compulsory labor / extra missions | shirking levies, minor offenses | offender |
| 3 | Confinement / demotion of role | repeated offenses, insubordination | offender + clan |
| 4 | Expulsion / striking from lineage | betrayal, bloodline crimes | offender (severe — outside the clan is the true punishment) |
| 5 | Execution | murderous betrayal, demonic-path crime in a righteous clan | offender; politics ripple |

**Verified anchors that shape it:** expulsion is existentially dreadful because lone cultivators are a disadvantaged class (W:LoneCultivators page existence; CLM-SOC-002 self-sufficiency ends at the clan gate); execution of the powerful invites feud (power modifies enforcement, CLM-POL-010); demonic-path crime is the cleanest capital category (CLM-POL-007). Punishment of the untouchable is replaced by *politics* — compensation, marriage, mission-juggling.

## 2. Claim ledger summary
CLM-POL-003/004/007/010 · CLM-SOC-002.

## 3. Dependency table
| Field | Value |
|---|---|
| Topic ID | DOC-06-03 |
| Inputs | verdicts (DOC-06-02), offender/victim ranks, clan mood |
| Outputs | sanctions, reputational shifts, feuds, fear |
| Ownership | leader/council executes; guards enforce |
| Location | hall (judgment), gates (exile), village square (public) |
| Consumers | behavioral deterrence sim; gossip engine |
| Producers | martyrs, grudges, precedent |
| Constraints | power symmetry; lineage politics; tide emergencies |
| Interactions | punishment ↔ authority ↔ family honor |
| Historical origin | clan survival law |
| Downstream consequences | NPC deterrence curves; corruption (bought sentences) |
| Simulation priority | Core |
| Canonical coverage | 50% (ladder is hypothesis-grade) |

## 4. Graph connections
E-066/067 · ENT-MECH-CLANLAW, ENT-ROLE-GUARD.

## 5. Simulation relevance
- **Sanctions must hurt differently by tier:** fines hurt the poor; expulsion hurts everyone (social death); execution creates feuds. The deterrence system should track *per-NPC* sensitivity (a branch member fears fines; a core genius barely notices them — canon-aligned inequality inside punishment itself).
- **Public verdicts are content:** judgment scenes generate gossip, martyr stories, and precedent — log every sentence as an event with witnesses.
- **Calibration debt:** all five tiers need chapter examples before final tuning (DEBT-008); until then, treat the ladder as tunable scaffold, not canon.

## 6. Unknowns
UNK-012 real case examples (again — highest-value missing data for this doc) · UNK-072 torture/interrogation norms · UNK-073 amnesty/customs (who can pardon?).

## 7. Revision notes
- REV-0002: initial publication; whole ladder flagged COND (no verified catalog).
