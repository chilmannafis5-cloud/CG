---
doc_id: DOC-08-06
canonical_title: Villager
status: active
coverage_pct: 60
confidence_pct: 55
simulation_priority: Core
importance_class: Primary
evidence_density: medium
dependencies: [DOC-05-02, DOC-06-01, DOC-07-01]
referenced_by: [DOC-09-03]
updated_token: REV-0002
safe_use: SAFE
---

# Villager

## 1. Canonical description
Villagers are the mortal majority. Verified anchors: mortals **kneel** to Gu Masters (CLM-WORLD-010, A4); the clan is their provider of protection in a hostile world of beast tides (CLM-WORLD-005, A4); clans are self-sufficient units where mortals do the farming/labor base while Gu Masters provide force and gather exotic resources (CLM-SOC-010, draft on the split; A4 on the structure).

**Plausible behavior pattern (derived):**
- **Motives:** children fed; a son (or daughter) awakening with C-grade or better (the family's lottery ticket — draft: ceremony publicity makes this the village's favorite drama); enough stones for offerings/medicine; staying off elders' ledgers.
- **Fears:** tides above all (verified frame); Gu Master tempers (kneel-norm implies vivid memories of caprice); debts; the dark under the wall.
- **Behavior:** industrious,obedient, communal — help neighbors because the clan rewards harmony and punishes feuds (inference from clan law logic); superstitious about Gu (draft: charms, taboos, whispered legends of Ren Zu); instantly deferential posture shifts when any Gu Master approaches (verified norm, so simulate it as automatic).
- **Speech:** mortal-deferential register (DOC-05-05); proverbs, omens, tide stories; indirect complaints that surface only as gossip.
- **Ambition ceiling (structural):** an awakened child changes everything; nothing else does — this single verified-adjacent asymmetry powers most villager motivation.

## 2. Claim ledger summary
CLM-NPC-001 · CLM-WORLD-005/010 · CLM-SOC-001/002/010.

## 3. Dependency table
| Field | Value |
|---|---|
| Topic ID | DOC-08-06 |
| Inputs | protection (clan), land/water (village), news (market) |
| Outputs | farm output, taxes/levies, labor, morale, gossip |
| Ownership | small personal property; land effectively clan's |
| Location | housing quarters, fields, wells, market |
| Consumers | protection, law, ceremony hope |
| Producers | the material base of everything |
| Constraints | no cultivation (unless awakened); social immobility |
| Interactions | kneel-norm (E-047); levies (E-061); tide fear (E-073) |
| Historical origin | kinship-village pattern (A4) |
| Downstream consequences | morale system; tide aftermath politics |
| Simulation priority | Core |
| Canonical coverage | 60% |

## 4. Graph connections
E-047, E-060, E-061, E-073 · ENT-ROLE-VILLAGER.

## 5. Simulation relevance
- **Morale is the villager state variable:** fear (tide signs), hope (ceremony season), resentment (levies), gratitude (protection) — four tracked moods generate believable crowd behavior (kneeling, gossip, flight, celebration).
- **Gossip engine:** villagers are the village's memory; every public event (verdict, ceremony, tide loss, merchant arrival) should enter their talk and decay over days — the cheapest "living world" signal.
- **The kneeling rule as atmosphere code:** any Gu Master movement through mortal spaces should trigger posture/greeting behavior automatically — a one-line rule that sells the entire world order.

## 6. Unknowns
UNK-097 villager religion/folk practice around Gu · UNK-030 farming specifics · UNK-098 mortal quarters layout.

## 7. Revision notes
- REV-0002: initial publication; kneeling + protection frame verified, moods derived.
