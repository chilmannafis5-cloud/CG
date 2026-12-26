# HANDOVER.md — Current Project State

> Status report, not a task list. Current work lives in ENGINE_TASKS.md.
> Last updated: 2026-12-24, after Phase 2 completion (v0.3.0).

## Toolchain (validated on this machine)

- CMake 4.5.2 — `C:\msys64\ucrt64\bin\cmake.exe`
- g++ 16.2.0 (MSYS2 ucrt64) — `C:\msys64\ucrt64\bin\g++.exe`
- Ninja 1.13.2 — `C:\msys64\ucrt64\bin\ninja.exe`
- C++20, `-O2 -Wall -Wextra -Wpedantic`, NO fast-math flags.
- Build: `cmake -S . -B build -G Ninja -DCMAKE_CXX_COMPILER=C:/msys64/ucrt64/bin/g++.exe -DCMAKE_MAKE_PROGRAM=C:/msys64/ucrt64/bin/ninja.exe` then `cmake --build build`

**CRITICAL PATH REQUIREMENT:** `C:\msys64\ucrt64\bin` must be on `PATH`
during compilation. g++ spawns `cc1plus.exe` (in `lib\gcc\...`), which loads
its DLL dependencies (libmpc, libisl, ...) from `ucrt64\bin` via PATH.
Without it, compilation fails *silently* (exit 1, no error output) — this
costs debugging time; do not forget it. From PowerShell:
`$env:PATH = "C:\msys64\ucrt64\bin;" + $env:PATH` before running cmake.
(An MSYS2 UCRT64 terminal has PATH set correctly by default.)
RUNNING the exe needs no PATH setup: since v0.2.1 a CMake POST_BUILD step
bundles libstdc++-6.dll, libgcc_s_seh-1.dll and libwinpthread-1.dll next to
`insanity.exe` after every link (source dir derived from
`${CMAKE_CXX_COMPILER}`, no hardcoded paths). Validated with PATH stripped to
System32 only. `play.bat` in the project root is the double-clickable
launcher (it cds to the root so `data/world.json` resolves; args pass through,
e.g. `play.bat demo`). If the toolchain is ever reinstalled/updated, just
rebuild — the bundling step refreshes the DLLs.

## Completed (as of this handover)

**Phase 1 (console cascade demo) COMPLETE — T01–T11 DONE.**
**Phase 2 (reputation depth) COMPLETE — T12–T14 DONE.**
The game is playable end-to-end in the console: kill a woodcutter → witnesses
→ rumors → VILLAIN branding → guard shakedowns/expulsion → trade ban → flee
to another region → rumors follow you there slowly → trade at a premium.
Determinism is enforced by a golden-hash test. Validation results:

- `insanity selftest` — 8/8 PASS (fixed-point + RNG primitives).
- `insanity test` — PASS, golden hash MATCH: `0x6325c30ab70202de`
  (seed 20261224 + runScript in app/main.cpp, 45 days incl. kill/trade/travel).
- `insanity demo` — all story milestones fire in order:
  kill day 10 (3 witnesses) → Outlaw day 11 → shakedowns start day 12 →
  Mill Roof complete day 12 → VILLAIN day 13 → reserve depleted day 16 →
  South Wall HALTED at 7500/10000 day 17 → buy REFUSED day 30 (notoriety
  865) → flee day 35 → city trade OK day 38 (city Suspected 111 via rumors)
  → final report day 45 (village VILLAIN 775+, wanted; city clear).
- 100-day extended check (T12/T13/T14 acceptance): village holds VILLAIN
  (643) past day 100; guard stays wanted ≥600‰ through ~day 106; city drifts
  to Suspected (145), never near ban; player exiled day 55 when shakedowns
  drained gold below the 50g fine.
- REPL smoke tests (piped sessions) — clean; double-print bug found+fixed.

## Engineering decisions (currently valid)

1. **Tick = 1 day.** Fixed system order per tick (7 systems since Phase 2):
   production → trade routes → construction → consumption → reputation →
   rumors → guards. Changing this order changes every result and breaks the
   golden hash.
2. **Integer per-mille math everywhere in the sim.** Notoriety and NPC
   knowledge are per-mille (0–1000). Q24 `Fixed` exists for future rate math
   (Gu scaling, Phase F3) but the Phase 1 sim uses integers only.
3. **RNG streams.** `deriveSeed(worldSeed, systemId, streamTick)` seeds an
   Xoshiro256++ per draw-site. System ids: gossip = 1. Gossip draw site for
   NPC n on day d uses streamTick `(day << 32) | n` — order-independent,
   PRNG state never saved.
4. **NPCs/buildings use stable IDs = vector index, never removed.** Dead NPCs
   stay with `alive = false`.
5. **World data is JSON** (`data/world.json`, nlohmann/json v3.11.3 vendored
   in `third_party/`, SYSTEM include). Object iteration = sorted keys →
   deterministic; arrays preserve file order.
6. **State hash** = FNV-1a over simulation state fields only (not the event
   log). Golden hash `0x6325c30ab70202de` is embedded in app/main.cpp; any
   deliberate balance change must re-validate it and update CHANGELOG.md.
   History: v0.1.0 `0x317dc005ddd669cd` → v0.3.0 `0x6325c30ab70202de`
   (Phase 2: directWitness field hashed + rumor/guard systems).
7. **Balance constants live in sim/world.cpp anonymous namespace** with
   comments; data-driven values live in data/world.json. The v0.2.0 balance
   pass tuned: carpenter raw yield → 0, witness knowledge → 800‰, city
   initial wood → 0, wall baseProgress → 250, city Master Wu → quarryman.
   The v0.3.0 pass tuned memory: witness decay 997‰/day, hearsay 985‰/day,
   gossip spread max 500‰/day (995/980/400 failed the day-100 VILLAIN check
   via convergence stall — see CHANGELOG). These constants make the cascade
   story beats fire; changing them changes the demo narrative and the golden
   hash.
8. **Wanted status is derived, not stored**: `isWanted(R)` = any living guard
   of R with knowledge ≥ 600‰. Shakedowns: 20%/day while wanted in-region,
   50g fine or expulsion to a seeded adjacent region. Guards never block
   trade (merchant ban is the trade blocker — preserves the demo beat).
8. **No save/load yet.** Determinism makes it trivial later: save world state
   + seed + tick.

## Known limitations (accepted for Phase 2)

- Combat is instant death (`kill` succeeds if in range). No fights, no Gu use.
- No starvation consequences when food hits 0 (consumption clamps at 0);
  city food reached 0 by day 100 in the extended check — visible but harmless.
- No player death; expulsion is the worst guard outcome. "Held" (expulsion
  with no adjacent region) has no detention system yet — player simply stays.
- No renderer — the game is played in the console REPL.
- Trade routes are fixed data rows, not simulated merchant AI.
- No way to REDUCE notoriety yet (atonement/quests/bribes) — once a region
  brands you VILLAIN it stays that way for a very long time (by design in
  Phase 2; an atonement mechanic is a candidate for Phase 3).
- City rumor equilibrium sits at Suspected/low Outlaw (~270–360) — the world
  eventually learns everywhere; a permanent safe haven does not exist yet.

## Assumptions still valid

- MSYS2 toolchain paths above remain correct on this machine.
- `data/world.json` schema is stable for Phase 1.
- The cascade story (woodcutter → supply → construction → notoriety → ban →
  travel) is the proven core validation target.

## Recommended next direction

Phases 1–2 are closed. Next milestone candidates (pick ONE, add to
ENGINE_TASKS.md first): **F3** Gu system (the fantasy layer — deterministic
generation, aptitude, mastery curves; the determinism infrastructure is
ready) or **F5** save/load (now trivial — world state + seed + tick — and
genuinely useful for long campaigns where notoriety persists for months of
game time). An atonement/notoriety-reduction mechanic is a natural small
companion to either. Renderer (F2) stays deferred until the sim has more
depth — per GrandPlan pillar 1, graphics must not eat the roadmap.
