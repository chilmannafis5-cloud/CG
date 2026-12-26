---
doc_id: DOC-07-01
canonical_title: Resources
status: active
coverage_pct: 80
confidence_pct: 80
simulation_priority: Core
importance_class: Primary
evidence_density: high
dependencies: [DOC-07-03, DOC-02-01, DOC-03-01]
referenced_by: [DOC-07-02, DOC-07-04, DOC-09-01]
updated_token: REV-0002
safe_use: SAFE
---

# Resources

## 1. Canonical description
The verified resource spine (A4, W:PrimevalStone + W:SouthernBorder):

| Resource | Nature | Verified properties |
|---|---|---|
| **Primeval stones 元石** | condensed primeval essence in matter | form inside **scarce spirit springs**; grey, ≤ duck-egg size; **hard currency** (≈ silver/gold of Earth); consumed in cultivation (replenish essence, fuel refinement); drained stones shrink to **rock powder/dust** (CLM-ECON-001..003) |
| **Immortal essence stones 仙元石** | immortal-tier currency | worth "infinitely higher"; used by Gu Immortals (CLM-ECON-005) |
| **Spirit springs 灵泉** | natural sites | scarce; stones form in them; SB rivers intermittently spawn them; the Red–Jade confluence holds tens of thousands of **unstable** springs (CLM-ECON-001/006) |
| **Gu refinement materials** | flora/fauna/mineral | more are created in essence-rich waters (CLM-ECON-008); consumed by refinement with failure risk (CLM-GU-017, draft) |
| **Gu** | living tools | need food/upkeep (CLM-GU-005, draft); traded, inherited, losable (DOC-07-04) |
| **Beast products** | harvested | implied by hunter economy & materials chain (draft) |
| **Gu food** | per-Gu consumables | upkeep class (draft) |

**The master feedback loop (all verified components):** springs mint stones → stones buy cultivation speed and breakthroughs → power controls springs/sites → sites mint stones (CLM-ECON-012). Wealth concentration is structural, not moral.

## 2. Claim ledger summary
CLM-ECON-001..008, 011, 012 · CLM-GU-005/017.

## 3. Dependency table
| Field | Value |
|---|---|
| Topic ID | DOC-07-01 |
| Inputs | ecology (springs, beasts, materials), labor |
| Outputs | currency, fuel, Gu, food — the four resource classes |
| Ownership | springs/sites: clan-claimed; stones: individual; Gu: individual/clan |
| Location | rivers, mountains, wilds, vaults |
| Consumers | cultivators (stones), refiners (materials), Gu (food), mortals (food/grain, draft) |
| Producers | spirit springs, hunts, farms (draft) |
| Constraints | spring scarcity/instability; stone destruction by use |
| Interactions | E-048..E-052, E-059, E-061 |
| Historical origin | natural endowment; clan claims |
| Downstream consequences | taxes, stipends, missions, trade — all flows below |
| Simulation priority | Core |
| Canonical coverage | 80% |

## 4. Graph connections
E-048..E-061 economic cluster · ENT-RES-* nodes.

## 5. Simulation relevance
- **Money is destroyed by use.** Drained stones turn to dust — the economy has a *built-in sink*: currency must be continuously re-mined from springs. Simulate stone stock as flowing (income − burn), never as static wealth; hoards are power precisely because they decay into cultivation.
- **Four resource classes** (currency/fuel, materials, Gu, food) are enough to run the first village economy; everything else (grain, cloth) can be abstracted to mortal-goods flavor.
- **Site ownership is the real inequality engine.** The verified super-clan behavior (sitting on the confluence) should be mirrored in miniature: whoever controls the local spring/stones controls the village's cultivation budget — the single most important economy-politics coupling to implement.

## 6. Unknowns
UNK-015 stone price scales for goods/Gu · UNK-016 denominations & accounting units · UNK-076 whether SB villages hold taxes to super-clans · UNK-077 grain/agriculture canon (mortal food economy).

## 7. Revision notes
- REV-0002: initial publication; resource spine fully A4-verified.
