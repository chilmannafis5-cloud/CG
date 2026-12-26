---
doc_id: DOC-05-05
canonical_title: Speech
status: active
coverage_pct: 45
confidence_pct: 45
simulation_priority: Core
importance_class: Secondary
evidence_density: low
dependencies: [DOC-05-01, DOC-05-04, DOC-06-01]
referenced_by: [DOC-08-*, DOC-09-03]
updated_token: REV-0002
safe_use: COND
---

# Speech

## 1. Canonical description
- **Verified substrate:** the kneel-norm (CLM-WORLD-010) proves speech/behavior registers hard-key to rank; the clan's blood hierarchy (CLM-SOC-002) and elder tiers (CLM-CULT-008) supply the rank axis; the missionary-like deference of mortals toward cultivators is a structural, not stylistic, fact.
- **Inference (labeled):** three working registers:
  1. **Mortal-deferential** (mortal → Gu Master): honorifics, no eye contact, kneeling/cupped-fist salutes, indirect refusals ("this little one dares not…"), gratitude-first framing.
  2. **Peer-formal** (Gu Master ↔ Gu Master of near rank): measured courtesy, family-name + role address ("Elder Gu Yue"), obligations named explicitly, face-saving indirection in disputes.
  3. **Power-blunt** (clear superior → inferior): short imperatives, no apology, expectations stated as facts; praise is rare and therefore valuable currency.
- **Draft canon texture (recall):** students address teachers as "teacher/elder"; clansmen address the leader as "clan leader"; merchants adopt flexible registers switching by customer rank; demonic Gu Masters disregard mortal courtesy (consistent with the verified bizarre-dress norm, CLM-SOC-012).
- **Idiom source:** the Legends of Ren Zu supply proverb frames (DOC-04-02).

## 2. Claim ledger summary
CLM-SOC-013 (Inf) · CLM-WORLD-010 · CLM-POL-008 · CLM-GAME-004.

## 3. Dependency table
| Field | Value |
|---|---|
| Topic ID | DOC-05-05 |
| Inputs | relative rank, faction, setting (public/private), stakes |
| Outputs | register selection, address forms, gesture rules |
| Ownership | n/a (norms) |
| Location | everywhere |
| Consumers | dialogue system, NPC animators, writers |
| Producers | perceived status, tension, information leakage |
| Constraints | register violations are themselves events (insult, madness, mockery) |
| Interactions | law (slander/defiance), economy (merchant switching) |
| Historical origin | rank-ordered society |
| Downstream consequences | NPCBehaviorRules (DOC-09-03) |
| Simulation priority | Core |
| Canonical coverage | 45% (substrate verified; registers are inference) |

## 4. Graph connections
E-047 (rank→behavior) · role nodes; no dedicated speech node (norms layer).

## 5. Simulation relevance
- **Register = f(relative rank, faction, audience).** The dialogue system should compute a register before generating any line; violations are logged as social events (a mortal failing to kneel is *canonically* remarkable).
- **Deference asymmetry is content:** the same sentence ("the granary is short") lands as report, complaint, or insolence depending on register — free drama from one rule.
- **Merchant register-switching** is the visible face of the status economy; it also makes merchants natural information brokers (they see all registers).

## 6. Unknowns
UNK-064 exact address forms/titles in canon translation · UNK-065 cursing/slang · UNK-066 literacy rates · UNK-067 naming conventions beyond the founder-name draft (UNSAFE).

## 7. Revision notes
- REV-0002: initial publication; registers explicitly labeled Inference built on verified rank norms.
