---
doc_id: DOC-06-02
canonical_title: Law
status: active
coverage_pct: 60
confidence_pct: 55
simulation_priority: Core
importance_class: Primary
evidence_density: medium
dependencies: [DOC-06-01, DOC-05-01]
referenced_by: [DOC-06-03, DOC-08-01, DOC-09-03]
updated_token: REV-0002
safe_use: COND
---

# Law

## 1. Canonical description
There is **no verified universal law code** in the available material. The verified substrate from which legal logic is reconstructed (constitution-compliant Inference):
- **Clan rules (族规)** regulate member conduct with sanctions (draft, CLM-POL-003); leaders and elders adjudicate (CLM-POL-001/002).
- **Enforcement reality:** mortals kneel to Gu Masters (CLM-WORLD-010); rank 4 travels "almost unhindered" (CLM-CULT-009) — enforcement probability scales with the relative power of offender vs enforcer (CLM-POL-010).
- **Criminal classes (verified frame):** demonic-path Gu Masters are a hunted, ostracized class across the world (CLM-POL-007; W:DemonicPath/W:RighteousPath pages) — path label functions as legal status.
- **Jurisdictional fragmentation (inference):** regions run different systems (SB clans; other regions differ — W:GuWorldHistory region frame); cross-region conduct is governed by power and custom, not shared courts (CLM-POL-009).
- **Reconstructed legal logic (design inference, for simulation):** law in a village = (a) clan rules for members (obligations: missions, levies, obedience; prohibitions: theft, betrayal, path-crimes), (b) leader's judgment for disputes, (c) custom for mortals (kneel, tithe), (d) emergency powers during tides. Severity scales with offender rank *downward* and with victim rank *upward* — "strength modifies what is allowed."

## 2. Claim ledger summary
CLM-POL-001..004, 007..010.

## 3. Dependency table
| Field | Value |
|---|---|
| Topic ID | DOC-06-02 |
| Inputs | clan rules, rank facts, faction labels, leader will |
| Outputs | verdicts, sanctions, rights/access differences |
| Ownership | clan (its code); region (custom) |
| Location | leader's hall; gates; patrols |
| Consumers | all NPCs; guards; merchants (contracts) |
| Producers | grievance, fear, order |
| Constraints | enforcer power vs offender power; crisis suspensions |
| Interactions | law ↔ authority ↔ missions (E-065..E-069) |
| Historical origin | clan survival needs; venerable-era norms |
| Downstream consequences | crime/detection gameplay; corruption vectors |
| Simulation priority | Core |
| Canonical coverage | 60% (logic reconstructed, examples missing) |

## 4. Graph connections
E-065..E-067, E-074 · ENT-MECH-CLANLAW, ENT-ROLE-GUARD, ENT-FAC-DEMONIC.

## 5. Simulation relevance
- **Model law as enforcement probability, not rules text:** each offense has a detection chance (patrols, witnesses, killer-move auras), a sanction severity, and a power-weighted override (a rank-4 offender before a rank-3 guard is functionally immune in the village — verified logic direction).
- **Path label as legal status:** checking a Gu Master's righteous/demonic label is a legitimate, cheap legal "query" NPCs can perform — drives hospitality, prices, and alarms.
- **Keep the code small:** the reconstructed four-part code (member obligations / prohibitions / mortal custom / emergency powers) is enough for the first village; expand only with chapter examples (DEBT-008).

## 6. Unknowns
UNK-012 adjudication case examples · UNK-013 codified clan-rule text · UNK-014 cross-clan extradition/feud rules · UNK-071 merchant contract enforcement.

## 7. Revision notes
- REV-0002: initial publication. Law deliberately built as *reconstructed logic* — no invented statute text; conflicts with any future chapter evidence must trigger revision per constitution §7.
