---
doc_id: DOC-06-01
canonical_title: Authority
status: active
coverage_pct: 65
confidence_pct: 60
simulation_priority: Core
importance_class: Primary
evidence_density: medium
dependencies: [DOC-02-01, DOC-05-01, DOC-06-02]
referenced_by: [DOC-06-03, DOC-06-04, DOC-08-01, DOC-09-03]
updated_token: REV-0002
safe_use: SAFE
---

# Authority

## 1. Canonical description
- **Authority = rank + resources + institution.** Verified components: rank-role mapping (rank 3 elder-level, rank 4 patriarch-level, rank 5 behind big clans — CLM-CULT-008..010); clan leadership (draft: leader + elder council — CLM-POL-001/002); mortals kneel (CLM-WORLD-010); the strong travel unhindered (CLM-CULT-009).
- **The protection contract (inference, high confidence):** the clan provides security, law, and cultivation resources; members owe obedience, labor, levies (CLM-POL-006). Authority in the village is less "the law commands" and more "the clan protects, therefore it owns."
- **Above the village (verified):** righteous clans rule the region; the Wu Clan overlordship and thirteen super clans bound local autonomy (CLM-WORLD-008); the Shang Clan's trade city is the neutral-ish economic pole (CLM-WORLD-009).
- **The axis (verified):** righteous vs demonic path labels are politically assigned ("depending on the people's and Heavenly Court's opinion" — W:Venerable) — authority includes the power to *name* (CLM-POL-007).
- **Hidden authority (verified):** secluded immortals — real power that never appears in any hall (CLM-WORLD-007).

## 2. Claim ledger summary
CLM-POL-001/002/006..010 · CLM-CULT-007..010 · CLM-WORLD-007/008/010.

## 3. Dependency table
| Field | Value |
|---|---|
| Topic ID | DOC-06-01 |
| Inputs | rank distribution, stone reserves, Gu strength, legitimacy narratives |
| Outputs | decisions, law enforcement, resource allocation, external posture |
| Ownership | leader/council; nested in regional powers |
| Location | leader's hall; elders' courtyards |
| Consumers | every member; neighbors; caravans |
| Producers | protection, judgment, missions, taxes |
| Constraints | internal lineage politics; tide crises; super-clan ceilings |
| Interactions | authority ↔ law ↔ missions (E-068..E-070, E-077) |
| Historical origin | clan founders; venerable-era power patterns |
| Downstream consequences | succession politics; rebellion/faction content |
| Simulation priority | Core |
| Canonical coverage | 65% |

## 4. Graph connections
E-046/047, E-060, E-068/069, E-077, E-093, E-101 · ENT-ROLE-CLANLEADER, ENT-ROLE-ELDER, ENT-CLAN-WU, ENT-ORG-HEAVENLYCOURT.

## 5. Simulation relevance
- **Authority should be computed, not declared:** an NPC's authority score = f(rank, role, resources, reputation, lineage). Decisions (missions, sentences, stipends) flow from whoever holds authority over the relevant domain — this makes succession and death of leaders mechanically meaningful.
- **Legitimacy is narratable:** "righteous" is a verified *label assigned by opinion* — a sim can model reputation as the currency that lets a clan claim the righteous pole (or lose it).
- **Off-map authority** (overlord clans, secluded immortals) should exist as pressure variables (tax demands, protection offers, rumors) rather than on-screen NPCs — verified structure, cheap to simulate.

## 6. Unknowns
UNK-012 real adjudication cases from the novel (needed to calibrate) · UNK-068 succession rules · UNK-069 inter-clan diplomacy forms (alliances, hostage-marriages) · UNK-070 the exact role of super-clans over small clans (tax? protection? none?).

## 7. Revision notes
- REV-0002: initial publication.
