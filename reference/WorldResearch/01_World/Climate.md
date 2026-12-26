---
doc_id: DOC-01-03
canonical_title: Climate
status: active
coverage_pct: 30
confidence_pct: 40
simulation_priority: Optional
importance_class: Peripheral
evidence_density: low
dependencies: [DOC-01-01, DOC-01-02]
referenced_by: []
updated_token: REV-0002
safe_use: COND
---

# Climate

## 1. Canonical description
Canon gives **no systematic climate system** in the verified material. What is verified: Southern Border paper is bamboo-based specifically because it suits the region's **moist weather** (CLM-SOC-012, A4) — a small but hard hook implying humid southern conditions consistent with the mountain-forest terrain. Everything else in this document is **Inference/Hypothesis** from geography and must be labeled as such in any build.

Working texture (Hypothesis, design inference): Southern Border = humid, forested highlands with mist; Northern Plains = open grasslands; Western Desert = arid; Eastern Sea = maritime; Central Continent = temperate heartland. These follow region names/geography, not verified text.

## 2. Claim ledger summary
CLM-SOC-012 (bamboo paper / moist weather, A4) — the only verified climate-adjacent claim.

## 3. Dependency table
| Field | Value |
|---|---|
| Topic ID | DOC-01-03 |
| Inputs | geography (DOC-01-02) |
| Outputs | seasonality for farming, travel windows, tide timing (hypothesis) |
| Ownership | n/a |
| Location | per-region texture |
| Consumers | village calendar, farming sim, event scheduler |
| Producers | seasonal modifiers |
| Constraints | almost no direct canon |
| Interactions | climate → travel cost (hypothesis) |
| Historical origin | n/a |
| Downstream consequences | calendar/event pacing for the first village |
| Simulation priority | Optional |
| Canonical coverage | 30% |

## 4. Graph connections
None wired (insufficient canon) — deliberately unanchored to avoid false structure.

## 5. Simulation relevance
- If used, climate should drive **agriculture yields, travel windows, and possibly beast-tide seasonality** — but every such rule is a design hypothesis until chapter evidence is found (DEBT-012).
- Safe minimum: a "wet season" ambient for Southern Border used for atmosphere and bamboo-paper/material flavor only.

## 6. Unknowns
UNK-028 seasonality & calendar · UNK-029 whether beast tides are seasonal · UNK-030 farming cycles.

## 7. Revision notes
- REV-0002: initial publication; explicitly low-coverage topic kept Optional to protect scope.
