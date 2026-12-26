# ENGINE_TASKS.md — Authoritative Implementation Backlog

> Every engineering task comes from this file. Complete sequentially, validate,
> then mark DONE here and record in CHANGELOG.md. Do not invent unrelated work
> or start future milestones while open tasks remain.

Status legend: `PENDING` | `IN_PROGRESS` | `DONE` | `BLOCKED`

---

## Phase 1 — Console cascade demo (core validation) — COMPLETE

### T01 — Toolchain scaffold — `DONE`
CMake project (C++20, Ninja, g++ ucrt64) builds `insanity.exe`.
Validated: clean build, no warnings (`-Wall -Wextra -Wpedantic`).
Note: `C:\msys64\ucrt64\bin` must be on PATH during compilation (cc1plus DLL
deps) — documented in HANDOVER.md and README.md.

### T02 — Determinism primitives — `DONE`
`sim/fixed.hpp` (Q24) + `sim/rng.hpp` (SplitMix64 expansion, Xoshiro256++,
`deriveSeed(worldSeed, systemId, streamTick)`).
Validated: `insanity selftest` — 8/8 PASS (round-trips, 1/3 precision, clamp,
negative formatting, 1000-draw reproducibility, seed uniqueness).

### T03 — Sim data model + JSON world load — `DONE`
`sim/types.hpp`, `sim/world.hpp/.cpp`; `data/world.json` (2 regions, 20 NPCs,
2 buildings, 1 trade route); loader with error reporting.
Validated: `insanity status` / `regions` / `npcs` print full world.

### T04 — Tick systems — `DONE`
Fixed order: production → trade routes → construction → consumption →
reputation. Job yield table; caravan reserve; satisfaction = min over inputs;
food clamped at 0.
Validated: demo days 0–9 show steady state (caravans flow, Mill Roof completes
day 12, wall progresses +250/day).

### T05 — Reputation system — `DONE`
Witness capture (Chebyshev ≤ 8, knowledge 800‰), gossip spread (950‰
transfer, seeded per (npc, day)), 1% daily decay, notoriety = min(1000,
Σ/8), tiers Innocent/Suspected/Outlaw/VILLAIN (≥600 ban).
Validated: kill day 10 → 3 witnesses → Outlaw day 11 → VILLAIN day 13;
village notoriety stays ≥ 660 through day 45; city stays 0.

### T06 — Economy — `DONE`
Price = base × supplyFactor (×2 <20, ×1.5 <40) × repFactor ((1000+not×2)/1000);
buy/sell with merchant-alive + ban + stock + gold checks; sell = 60%.
Validated: village wood price 8 → 33 under scarcity+notoriety; buy REFUSED at
VILLAIN (day 30, notoriety 779); city buy succeeds at base price (day 38).

### T07 — Player actions — `DONE`
`move` (0..99 bounds), `kill` (same region, Chebyshev ≤ 3), `travel`
(adjacency only). Deterministic error messages.
Validated: out-of-range/too-far/cross-region refusals; valid actions mutate
state + log. REPL smoke test passed end-to-end.

### T08 — Console REPL — `DONE`
`insanity` → interactive loop, 17 commands (see `help`).
Validated: piped play session — kill → witnesses → ban → flee → city trade —
all commands behave; double-printed refusal bug found and fixed.

### T09 — Scripted cascade demo — `DONE`
`insanity demo` — full story unattended: kill (day 10) → witnesses → Outlaw
(11) → Mill completes (12) → VILLAIN (13) → reserve depleted (16) → wall
HALTED at 7500/10000 (17) → buy REFUSED (30) → flee (35) → city trade OK
(38) → final report + state hash.
Validated: all milestones fire in order; exits 0.

### T10 — Determinism test + golden hash — `DONE`
`insanity test` — double-run hash comparison + golden constant.
Validated: golden hash `0x317dc005ddd669cd` (seed 20261224 + runScript) —
PASS + MATCH across process runs.

### T11 — Portability + launcher — `DONE`
The exe failed with 0xC0000135 (STATUS_DLL_NOT_FOUND) outside an MSYS2
terminal. Fixed by bundling the three runtime DLLs (libstdc++-6,
libgcc_s_seh-1, libwinpthread-1) next to the exe via a CMake POST_BUILD step
(derived from ${CMAKE_CXX_COMPILER} dir — no hardcoded paths), plus a
double-clickable `play.bat` launcher that cds to the project root.
Validated: `insanity hash` / `insanity test` / `play.bat` all run with PATH
stripped to System32 only; golden hash still MATCH.

---

## Phase 2 — Reputation depth (expands old F1) — COMPLETE

Phase 1 is COMPLETE. Phase 2 deepens the proven core: no new systems, no
renderer. Tick order gained two systems at the end:
production → routes → construction → consumption → reputation → **rumors** → **guards**.

### T12 — Witness memory curves — `DONE`
`directWitness` flag on Npc (set at kill time, included in state hash).
Decay: witnesses 997‰/day, hearsay 985‰/day (was uniform 990‰). Gossip spread
chance raised 400‰ → 500‰ max to counter the convergence stall (when all NPC
knowledge equalizes, 95% transfers stop updating and pure decay wins).
Validated: 100-day extended check — village notoriety **643 (VILLAIN)** at
day 100 (acceptance ≥600); guard Tie stays ≥600 through ~day 106 so WANTED
persists; `npcs`/`npc` output distinguishes witness vs hearsay vs dead.
Golden hash re-validated: `0x6325c30ab70202de`.

### T13 — Inter-region rumor spread — `DONE`
`SysRumor = 5`. Each day, for each adjacent pair (A→B) with A.notoriety ≥
300: each living NPC of B has seeded chance (A.notoriety × 30‰ per-mille) to
gain knowledge A.notoriety × 250‰. Stream per (day, A, B, npc):
streamTick = (day << 32) | (A << 24) | (B << 16) | npcId.
Validated: demo — city drifts to Suspected (111) by day 44; 100-day check —
city at 145 (Suspected), never near the 600 ban; village unaffected (city
notoriety < 300 → no back-spread). Emergent bonus: city hearers then gossip
*within* the city (SysGossip chain), so rumors compound.

### T14 — Guard reactions (wanted + shakedowns) — `DONE`
`SysGuard = 6`. Derived state: player is WANTED in region R if any living
guard of R has knowledge ≥ 600. While wanted in-region: 20% seeded daily
chance (streamTick = (day << 32) | regionId) of shakedown — pay 50g fine (to
region ledger) if able, else expelled to a seeded adjacent region (x,y=50,50).
Guards do NOT block trade (merchant ban stays the trade blocker — Phase 1
demo beat intact).
Validated: demo — shakedowns days 12, 13, 17, 18, 22, 27 while in village,
none in city; `status`/`reputation` show WANTED; 100-day check — player
exiled day 55 ("could not pay the fine") after ~10 shakedowns drained gold.

---

## Phase 3+ — FUTURE (do not start while open tasks remain above)

Phase 2 is COMPLETE — the next milestone may now be started. Recommended
order per HANDOVER.md: F3 (Gu system — the fantasy layer; determinism
infrastructure is ready) or F5 (save/load — now trivial and useful for
long campaigns), then F2 (renderer) once the sim has more depth.

- F2 — raylib low-poly 3D observer shell (sim stays headless).
- F3 — Gu system: deterministic generation, aptitude, mastery curves.
- F4 — Regions 2–5 as data; travel map.
- F5 — Save/load (world state + seed + tick).
