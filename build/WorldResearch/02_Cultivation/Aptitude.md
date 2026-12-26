---
doc_id: DOC-02-02
canonical_title: Aptitude
status: active
coverage_pct: 65
confidence_pct: 60
simulation_priority: Core
importance_class: Primary
evidence_density: medium
dependencies: [DOC-02-01, DOC-02-03, DOC-05-03]
referenced_by: [DOC-08-03, DOC-09-01]
updated_token: REV-0002
safe_use: COND
---

# Aptitude

## 1. Canonical description
- **Verified:** "The rank a mortal Gu Master can achieve is primarily dependent on their cultivation aptitude" (CLM-CULT-006, A4). Aptitude is the single most fate-defining personal attribute in the world: it is measured once, publicly, at the Awakening Ceremony (CLM-SOC-005/007, draft canon), and it maps to rank ceilings and speed.
- **Draft canon (recall):** grades A/B/C/D (A rarest/best); the protagonist Fang Yuan tested C grade while his counterpart tested A grade — the classic "genius vs grinder" split that drives village politics. **Grade conversion percentages are NOT verified** and are preserved as unknown (UNK-001).
- **Verified trivia anchor:** ~5 of 10 people have cultivation talent (W:Cultivation) — the base rate for who gets an aperture at all.
- **Verified exception:** Ten Extreme Physiques advance without barriers (CLM-CULT-011) — aptitude's shadow category: extreme bodies with special rules (mechanics unverified; UNK-034).

## 2. Claim ledger summary
CLM-CULT-006/011 · CLM-SOC-005..007 · CLM-GAME-003.

## 3. Dependency table
| Field | Value |
|---|---|
| Topic ID | DOC-02-02 |
| Inputs | birth/creation roll |
| Outputs | rank ceiling, speed, ceremony status shock, clan investment decisions |
| Ownership | innate; clan claims the talented |
| Location | measured at village ceremony |
| Consumers | clan resource allocation, academy streaming, marriage value |
| Producers | status, expectation, jealousy (social fuel) |
| Constraints | one-time public measurement; cannot be hidden in a village setting |
| Interactions | stones partially substitute for aptitude at bottlenecks (CLM-ECON-004) |
| Historical origin | aperture system since first inheritances |
| Downstream consequences | merit-vs-lineage tension (CLM-POL-008) |
| Simulation priority | Core |
| Canonical coverage | 65% (thresholds missing) |

## 4. Graph connections
ENT-MECH-APTITUDE · E-039 (regulates rank ladder), E-044 (produced by ceremony).

## 5. Simulation relevance
- **Aptitude is a social event, not just a stat.** The public ceremony means NPC knowledge of each other's aptitude should be near-perfect inside a village — gossip, investment, jealousy, and matchmaking all key off it.
- **Money vs talent.** Because stones can push low-aptitude masters past bottlenecks (A4), the sim must let wealth partially buy progression — this is the economy-to-progression bridge and a core inequality engine.
- **Calibration guidance (design inference):** keep the ordinal ladder (D<C<B<A) canon-safe; treat numeric conversion rates as a tunable design surface until DEBT-003 resolves them.

## 6. Unknowns
UNK-001 conversion percentages per grade · UNK-034 ten extreme physique mechanics · UNK-035 whether aptitude can be improved/hidden by any canon means · UNK-036 ceremony age & exact term.

## 7. Revision notes
- REV-0002: initial publication. Grade thresholds deliberately left unresolved rather than invented (constitution §5).
