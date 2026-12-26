# WorldResearch — Reverend Insanity Canon Research Package

**Package:** WorldResearch v1.0 · **Revision token:** REV-0002 · **Produced by:** Sectoral Research AI #3
**Constitution:** `00_Constitution.md` (binding for all workers) · **Index:** `00_MasterIndex.md`

---

## 1. What this package is

A canon-grounded, machine-usable research foundation for the world of **Reverend Insanity (蛊真人)** by Gu Zhen Ren, built for downstream workers: worldbuilders, NPC designers, engine builders, simulation designers. It explains the world as a **system** — structure, causality, hierarchy, scarcity, history, behavior — not as decorative lore.

## 2. CRITICAL verification notice (read before using any claim)

This is a **Phase-1 package**. Its epistemic status is:

1. **No direct novel chapter text (authority A1/A2) was available** in the project workspace, and chapter-text sources could not be fetched at production time. **No claim in this package is A1/A2-verified yet.**
2. Core structural claims are **corroborated against the Reverend Insanity Wiki (tertiary, authority A4)** — pages: Cultivation, Primeval Stone, Venerable, Killer Move, Southern Border, Gu World History (+ page inventory confirming Aperture, Primeval Essence, Blessed Land, Grotto-Heaven, Immortal Ascension, Demonic/Righteous Path, Lone Cultivators, Inheritance, Ten Extreme Physiques, Ren Zu, Dao Marks, Heaven's Will, Calamities and Tribulations, Variant Humans, Beasts).
3. Remaining claims rest on **model recall of the novel (mark `R`)**. `R` is **not a source**. Recall-based canon claims are usable as *draft canon* for design work but are **pending source verification** and are flagged accordingly.
4. **Top research debt item (`DEBT-001`):** a chapter-text verification pass against A1/A2 sources. Until then, treat every claim's `Auth` and `Use` columns as binding.

## 3. Layer map (fixed output order — Part 3 of the mandate)

| Layer | Contents | Where |
|---|---|---|
| 1. Evidence | Claim ledger, sources, authority, evidence class, confidence | `Claims/ClaimLedger.md` |
| 2. Knowledge | Consolidated canon, structured world model | `01_World/` … `08_NPC/` |
| 3. Dependency | Graph nodes, typed edges, system dependency tables | `Graph/`, dependency tables in every topic doc |
| 4. Simulation | Priorities, game translation, design implications | `09_GameTranslation/`, `sim` fields everywhere |
| 5. Unknowns | Unresolved questions; known-important-but-underdeveloped work | `Unknowns/`, `ResearchDebt/` |
| 6. Revision | Change history, conflicts, archived material | `Revisions/`, `Archive/` |

## 4. File map

- `00_Constitution.md` — binding research constitution (authority ladder, evidence classes, ID schemes, conflict & revision protocol).
- `00_MasterIndex.md` — navigation map, coverage map, terminology lock, priority tables.
- `01_World/` Regions · Geography · Climate · Travel
- `02_Cultivation/` Cultivation · Aptitude · Aperture · Advancement
- `03_Gu/` GuOverview · GuTypes · GuEcology · KillerMoves
- `04_History/` AncientEra · Legends · Timeline
- `05_Society/` Clan · Village · Education · Customs · Speech
- `06_Politics/` Authority · Law · Punishment · Missions
- `07_Economy/` Resources · Trade · SpiritSpring · GuExchange
- `08_NPC/` Guard · Merchant · Elder · Student · Hunter · Villager
- `09_GameTranslation/` SimulationImplications · VillageDesign · NPCBehaviorRules
- `Claims/ClaimLedger.md` — atomic claims (106).
- `Graph/` Nodes · Edges · GraphIndex — normalized knowledge graph.
- `Unknowns/UnknownsRegister.md` — what canon does not yet support.
- `ResearchDebt/DebtRegister.md` — what we know matters and have not finished.
- `Revisions/RevisionLog.md` — append-only change history.
- `Archive/` DeprecatedNodes · DeprecatedTerms.
- `HumanReport/Owner_Report.md` — human-readable report for the project owner (text-only; image tooling returned an invalid credential and web image access was unavailable — stated per mandate).

## 5. ID conventions

| Type | Format | Example |
|---|---|---|
| Document | `DOC-<NN>-<NN>` | `DOC-05-02` |
| Claim | `CLM-<DOMAIN>-<NNN>` | `CLM-CULT-004` (domains: WORLD, CULT, GU, HIST, SOC, POL, ECON, NPC, GAME) |
| Node | `ENT-<TYPE>-<SLUG>` | `ENT-REG-SB`, `ENT-GU-MOONGLOW` |
| Edge | `E-<NNN>` | `E-014` |
| Unknown | `UNK-<NNN>` | `UNK-004` |
| Debt | `DEBT-<NNN>` | `DEBT-001` |
| Revision | `REV-<NNN>` | `REV-0002` |

## 6. How downstream workers should consume this

1. Open `00_MasterIndex.md`, find your topic, note its **simulation priority**, **coverage**, **safe-use**.
2. Read only that topic document (metadata → description → claims → dependencies → graph links → simulation → unknowns → revisions).
3. Pull atomic claims by ID from `Claims/ClaimLedger.md`. **Never** use a `Use: UNSAFE` claim as a foundation; `COND` claims require the noted fallback.
4. Traverse graph links in `Graph/Edges.md` only as far as needed.
5. Check `Unknowns/` before assuming something is known; check `ResearchDebt/` before assuming something is finished.
6. Any change you make: append to `Revisions/RevisionLog.md` (old conclusion → new conclusion → reason → downstream effect). Never rewrite silently.

## 7. Non-negotiables

- Canon / Inference / Hypothesis are never blurred. Weak sources are labeled, never promoted.
- Conflicts are preserved, not merged. Design choices are labeled *design inference*.
- Unknowns are visible as unknowns. No gap-filling with guesses.
- Terminology is locked (see `00_MasterIndex.md` §Terminology). Aliases are recorded once.
