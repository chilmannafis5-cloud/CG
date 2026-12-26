---
doc_id: DOC-06-04
canonical_title: Missions
status: active
coverage_pct: 60
confidence_pct: 55
simulation_priority: Core
importance_class: Primary
evidence_density: medium
dependencies: [DOC-06-01, DOC-07-01, DOC-05-03]
referenced_by: [DOC-07-02, DOC-08-*, DOC-09-01]
updated_token: REV-0002
safe_use: COND
---

# Missions

## 1. Canonical description
- **Draft canon (recall):** the clan posts **tasks** — hunting beasts, gathering materials, guarding perimeters, escorting, and the like — rewarded in **primeval stones or Gu**; students and young Gu Masters are expected to take them; performance feeds standing and further resource allocation (CLM-POL-005).
- **Verified frame around it:** clans "nurture" their clansmen with resources (CLM-SOC-002) — missions are the visible mechanism by which nurturing is *earned*; elders regulate tasks (CLM-POL-002); missions pay stones (CLM-POL-005 → E-070) which are the dual-purpose currency/fuel (CLM-ECON-001..004).
- **Obligation ladder (inference):** stipend (unconditional, small) → mission rewards (conditional, main income) → special grants (aptitude/service rewards, Gu). This matches the verified stone-economy logic where money buys advancement (CLM-ECON-004).

## 2. Claim ledger summary
CLM-POL-002/005 · CLM-ECON-004/012 · CLM-SOC-009.

## 3. Dependency table
| Field | Value |
|---|---|
| Topic ID | DOC-06-04 |
| Inputs | clan needs (food, materials, security), stone budget |
| Outputs | member income, standing, clan capability |
| Ownership | leader/elders own the board |
| Location | mission hall (draft) / elder courtyard |
| Consumers | students, hunters, guards, (rarely) trusted mortals |
| Producers | completed tasks → materials, safety, intelligence |
| Constraints | reward budget; risk policy; who is allowed which tasks |
| Interactions | missions ↔ economy (E-070); law (compliance); education (training) |
| Historical origin | clan nurturing policy |
| Downstream consequences | the core gameplay loop |
| Simulation priority | Core |
| Canonical coverage | 60% |

## 4. Graph connections
E-069..E-071, E-077 · ENT-MECH-MISSIONS, ENT-ROLE-HUNTER/GUARD/STUDENT.

## 5. Simulation relevance
- **The mission board is the game's heart** (draft canon but system-load-bearing): it converts clan needs into individual incentives and is the natural difficulty/progression dial. Recommended simulated mission classes: hunt (risk/income), gather (ecology access), guard (schedule), escort (travel), internal (labor/teaching), special (plot).
- **Rewards in stones or Gu** (draft) create two reward economies: liquid (stones) and capital (Gu) — a mission that pays a Gu is a life event; keep Gu-rewards rare and story-laden.
- **Access policy is political:** who may take high-reward tasks should follow lineage/rank/reputation — this turns the board itself into a fairness battleground (merit rhetoric vs lineage reality, CLM-POL-008).

## 6. Unknowns
UNK-074 canon task examples & reward sizes · UNK-009 stipend numbers · UNK-075 whether outsiders can take clan missions (probably not — self-sufficiency).

## 7. Revision notes
- REV-0002: initial publication; mission system is draft canon — highest-priority verification target after the village anatomy (DEBT-007).
