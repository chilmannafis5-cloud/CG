# Research Constitution — Reverend Insanity Project

`DOC-00-00` · status: binding · updated: REV-0002 · safe_use: SAFE

This constitution binds every worker on this project. It implements the project mandate (Parts 1–4) and records the operational decisions made when the mandate met reality (no chapter texts available at production time). It does not describe lore; it describes **how truth is established here**.

---

## 1. Source authority ladder

| Level | Source | Rule |
|---|---|---|
| **A1** | Direct novel chapter (cited chapter number, text in hand) | Strongest. Only level that can stand alone as canon. |
| **A2** | Chapter excerpt / direct quotation | Strong, must quote exactly and cite the chapter. |
| **A3** | Clearly identified secondary reference (author statements, official glossaries) | Gap-filling only; label always. |
| **A4** | Tertiary summaries (wiki, fan compilations) | Weakest usable level; must be labeled; never presented as canon alone. |
| **R** | Model recall of the novel | **Not a source.** May seed candidate claims only; every R claim is *pending verification*. |

**Operational decision (recorded at REV-0002):** at package creation, no A1/A2 text was in the workspace and chapter text was not fetchable. Claims are therefore tagged `A4` (wiki-corroborated) or `R`/`A4+R`. A chapter-text verification pass is registered as `DEBT-001`. This decision is visible, revisable, and does not promote weak evidence.

## 2. Evidence classes (exactly three)

- **Canon** — directly supported by source material. Class ≠ strength: a Canon claim with `Auth: A4` or `R` is *weakly held canon* (draft canon), and its `Cnf` and `Use` fields say so.
- **Inference** — a reasoned conclusion drawn from canon. Must state the canon it reasons from.
- **Hypothesis** — a design assumption, plausible but unproven. Must never be written as world fact.

A **design inference** is an Inference/Hypothesis chosen to unblock design despite unresolved conflict; it must cite the conflict and keep the losing interpretation visible.

## 3. Atomic claim records

Every important claim is one row in `Claims/ClaimLedger.md` with fields: **ID · statement · sources · authority · evidence class · confidence (H/M/L) · conflict note · design implication · safe-use (SAFE/COND/UNSAFE)**. Rules:

- One idea per claim; split anything compound.
- No source dependence buried in prose.
- `SAFE` = build on it. `COND` = build only with the noted fallback/isolation. `UNSAFE` = do not build dependencies; expect revision.
- Weak-evidence canon claims (A4/R) may never be marked `SAFE` unless they are load-bearing and corroborated; default is `COND`.

## 4. Identity system

- Every entity (region, clan, faction, person, Gu, institution, mechanic, resource, role, era, event) gets a stable ID (`ENT-*`) that survives revision.
- Merges/splits/renames are recorded; deprecated nodes go to `Archive/DeprecatedNodes.md`, never deleted silently.
- Terminology is locked in `00_MasterIndex.md` §Terminology; alternates are aliases, recorded once.

## 5. Conflict protocol

- Conflicts are **preserved** as flags on both claims (`Cfl` field) with the stronger source named and why.
- If design must pick one branch, the picked branch is labeled *design inference* and the unpicked branch remains visible in the ledger and unknowns register.

## 6. Registers

- **Unknowns register** (`Unknowns/`): only what canon does not (yet) support. Fields: ID, question, status, source basis, next action. Nothing is "resolved" by guessing.
- **Research debt register** (`ResearchDebt/`): work we know matters and have not finished. States: No/Low/Moderate/High/Critical.
- Unknowns ≠ debt. "Not known" ≠ "known to matter, not done."

## 7. Revision protocol

- `Revisions/RevisionLog.md` is append-only. Every meaningful change records: REV id, affected IDs, previous conclusion, new conclusion, why, downstream design effect.
- Superseded relations and terms are archived, not erased.
- A later source outranking an earlier one triggers a revision of **every affected claim, node, and edge**, with the log entry pointing at all of them.

## 8. Recursion and stopping (mandate Part 3)

- Every discovered major entity becomes a node and is expanded (people, resources, institutions, history, rules attached to it).
- Expand while new material clarifies dependencies, resolves ambiguity, reveals relationships, or changes game-facing rules, NPC behavior, economy, law, ownership, or resource flow.
- Stop when material is decorative, redundant, or too weak to affect design. Record the stop reason in the topic's Unknowns/Revision notes.

## 9. Knowledge graph (mandate Part 3)

- Nodes: stable IDs, canonical names, aliases. No duplicate nodes for one entity.
- Edges: directional, typed (located_in, belongs_to, controls, produces, consumes, requires, depends_on, influences, precedes, causes, inherits_from, conflicts_with, regulates, trades_with, protects, hides, contains, originates_from, transforms_into, used_for, owned_by, associated_with), each with source basis, confidence, class, simulation implication.
- Unplaceable nodes are marked isolated with the missing relationship named.

## 10. Priorities and coverage (mandate Part 3)

- **Simulation priority** (exactly): Core / Important / Optional / Future Expansion.
- **Importance class** (exactly): Primary / Secondary / Support / Peripheral.
- Every topic carries a dependency table (inputs, outputs, ownership, location, consumers, producers, constraints, interactions, historical origin, downstream consequences, priority, coverage).
- Coverage is numeric: coverage %, confidence %, readiness label, debt level, status label.

## 11. Output packaging (mandate Part 4)

- Fixed package tree, fixed document metadata block, fixed internal section order per topic doc: metadata → canonical description → claim ledger summary → dependency table → graph connections → simulation relevance → unknowns → revision notes.
- Fixed layer order for any assembled output: Evidence → Knowledge → Dependency → Simulation → Unknowns → Revision.
- Two deliverable forms: this AI package and the human owner report (`HumanReport/Owner_Report.md`). They are never confused: the package is precise; the report is readable.

## 12. Anti-patterns (explicitly forbidden)

1. Importing tropes from other xianxia/cultivation fiction as if canon.
2. Inventing numbers (prices, populations, percentages) without a source or a Hypothesis label.
3. Presenting wiki text or recall as chapter-verified canon.
4. Silently rewriting a conclusion instead of logging a revision.
5. Merging conflicting sources into false certainty.
6. Decorative lore prose in the AI package (the human report may be prose; the package may not).
