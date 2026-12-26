---
doc_id: DOC-07-04
canonical_title: Gu Exchange
status: active
coverage_pct: 55
confidence_pct: 55
simulation_priority: Important
importance_class: Secondary
evidence_density: medium
dependencies: [DOC-03-01, DOC-03-02, DOC-07-01]
referenced_by: [DOC-08-02, DOC-09-01]
updated_token: REV-0002
safe_use: COND
---

# Gu Exchange

## 1. Canonical description
- **Gu as capital (draft canon, canon-consistent):** Gu are bought, sold, inherited, granted as rewards, seized, and lost (CLM-GU-011 draft market claim; CLM-POL-005 Gu-rewards; CLM-SOC-014 lineage Gu draft). Rank mirrors value tiers (CLM-GU-003); very few rank-9 Gu exist (CLM-GU-004, A4).
- **Price logic (inference from verified scarcity facts):** price = f(rank, rarity, path demand, region affinity, food cost). Higher-rank Gu behave like capital assets/inheritances, not commodities (CLM-ECON-010).
- **Trade venues (draft):** village-level secondhand trade is thin (clans are self-sufficient; CLM-SOC-002); real Gu markets live at trade cities (Shang hub, CLM-WORLD-009) and inside clan vaults (grants/loans to members).
- **Risk properties:** Gu are alive — they need food (CLM-GU-005), can die, and can turn on owners (backlash rules, CLM-GU-006/007); a "dead" Gu's materials retain value (refinement loop, CLM-GU-013/017).

## 2. Claim ledger summary
CLM-GU-003..005, 011, 013, 017 · CLM-ECON-010/011 · CLM-WORLD-009.

## 3. Dependency table
| Field | Value |
|---|---|
| Topic ID | DOC-07-04 |
| Inputs | refined Gu supply, wild captures, inheritances, seizures |
| Outputs | loadouts, clan vaults, wealth concentration |
| Ownership | individual/clan; uniqueness at top tier |
| Location | vaults, markets, persons |
| Consumers | cultivators at every rank |
| Producers | refinement; inheritance deaths; confiscation |
| Constraints | rank compatibility; food upkeep; appraisal asymmetry |
| Interactions | stones↔Gu arbitrage; law (theft, path-crimes) |
| Historical origin | venerable-path legacies define categories |
| Downstream consequences | inheritance plots; heist content; lending |
| Simulation priority | Important |
| Canonical coverage | 55% |

## 4. Graph connections
E-021..E-023, E-059, E-070 · ENT-GU-CLASS-*, ENT-MECH-REFINEMENT.

## 5. Simulation relevance
- **Gu = the world's capital goods.** Progression inequality is stock inequality: a clan that can *lend* a rank-2 Gu to a promising student changes a life. Model clan Gu vaults with lending/grant rules — this is where "clan as bank" becomes visible.
- **Appraisal asymmetry = gameplay.** Gu value depends on knowledge (path, food, compatibility); merchants and elders should appraise differently — enabling fraud, windfalls, and the classic "sold the treasure cheap" story beat.
- **Death of owner → Gu recirculation (draft):** inheritance and confiscation are the supply side of the secondhand market; implement estate events (tide casualties!) as market shocks.

## 6. Unknowns
UNK-083 canon sale mechanisms (auctions? brokers?) · UNK-084 Gu lending contracts · UNK-040 Gu death rules · UNK-085 appraisal norms.

## 7. Revision notes
- REV-0002: initial publication; market microstructure deliberately left to design (labeled), only scarcity facts are canon.
