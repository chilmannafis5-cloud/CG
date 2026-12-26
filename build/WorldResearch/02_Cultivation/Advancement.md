---
doc_id: DOC-02-04
canonical_title: Advancement
status: active
coverage_pct: 80
confidence_pct: 80
simulation_priority: Core
importance_class: Primary
evidence_density: high
dependencies: [DOC-02-01, DOC-02-03, DOC-07-01]
referenced_by: [DOC-06-01, DOC-09-01]
updated_token: REV-0002
safe_use: SAFE
---

# Advancement

## 1. Canonical description
- **Small realms vs large realms.** "It was easy to advance through small realms, they only needed enough time and patience. However, every large realm had a barrier, and the higher you go, the harder it is to cross" (CLM-CULT-011, A4). Ten Extreme Physiques are the verified exception.
- **The verified wall-shatter loop** (DOC-02-03) is the advancement mechanic for all 20 mortal steps.
- **Stones substitute for talent.** "If given enough primeval stones even a Gu Master with a low aptitude has the chance to go beyond their rank's common cultivation bottleneck" (CLM-ECON-004, A4).
- **The rank 5→6 wall (Future Expansion).** Ascension requires balancing heaven/earth/human qi, then surviving earthly calamity + heavenly tribulation; failure = death and soul dissipation; hence most peak Gu Masters deliberately remain mortal (CLM-CULT-012, A4). This verified fact has a mortal-side consequence: **rank 5 peak is a stable career endpoint**, not a waiting room.
- **Lifespans.** Rank increases extend life (recall, approximate — UNK-004); venerables are lifespan-capped by heaven's will (CLM-HIST-008, A4).

## 2. Claim ledger summary
CLM-CULT-002/003/011/012 · CLM-ECON-004 · CLM-HIST-008.

## 3. Dependency table
| Field | Value |
|---|---|
| Topic ID | DOC-02-04 |
| Inputs | time, essence (stones), aptitude, nerve (for ascension only) |
| Outputs | rank/stage transitions, power spikes, role eligibility |
| Ownership | self; funded by clan/economy |
| Location | anywhere cultivation happens |
| Consumers | clan planning (who to invest in) |
| Producers | status changes, succession politics |
| Constraints | barriers harden upward; stone supply; ascension gamble |
| Interactions | economy→progression bridge (E-040) |
| Historical origin | system constant |
| Downstream consequences | clan investment strategies; "eternal rank 3" elder archetypes |
| Simulation priority | Core |
| Canonical coverage | 80% |

## 4. Graph connections
E-039..E-043, E-051 · ENT-MECH-RANKLADDER, ENT-MECH-TRIBULATION (Future Expansion).

## 5. Simulation relevance
- **Two-speed advancement.** Small realms (time + stones) vs large realms (barriers) verified: implement small steps as cheap/automatic and large steps as gated events with failure risk — this alone reproduces the canon's pacing feel.
- **The deliberate plateau.** Verified ascension-fear (CLM-CULT-012) means senior NPCs may *choose* to stagnate — an authentic behavior rule for elder characters (risk-aversion at the top).
- **Investment targeting.** Clans decide whom to fund; with stones substituting for aptitude at bottlenecks, the sim gets a rich allocation problem: spread stones across many students or concentrate on one genius (mirrors Fang Yuan/Fang Zheng dynamic, draft).

## 6. Unknowns
UNK-004 lifespan table by rank · UNK-003 speed multipliers · UNK-033 immortal advancement cadence details beyond verified summary · UNK-039 whether failed small-realm attempts have costs.

## 7. Revision notes
- REV-0002: initial publication.
