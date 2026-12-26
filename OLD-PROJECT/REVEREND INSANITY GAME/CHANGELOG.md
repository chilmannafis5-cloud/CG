# CHANGELOG.md — Engineering History

> Every accepted implementation is recorded here with what changed and why.
> This is the project's historical memory. Newest entries first.

## v0.3.0 — 2026-12-24 — Phase 2: reputation depth (T12–T14)

The proven cascade core now has memory, reach, and enforcement:

- **T12 — Witness memory curves**: new `directWitness` flag on Npc (set at
  kill time, hashed). Direct witnesses retain 997‰/day; rumor-hearers 985‰/day
  (was uniform 990‰). Gossip spread chance raised 400‰ → 500‰ max. Why the
  raise: with slower decays alone, knowledge equalizes across NPCs and 95%
  transfers stop updating (convergence stall) — the first tuning attempt
  (995/980) still decayed to Outlaw 515 by day 100, failing the VILLAIN-past-
  day-100 acceptance. 997/985 + 500‰ spread fixes it: village holds
  **643 (VILLAIN)** at day 100 and guard Tie stays ≥600 (wanted) through
  ~day 106. Fixes the "notoriety fades on long campaigns" limitation.
- **T13 — Inter-region rumors** (`SysRumor = 5`): adjacent regions with
  notoriety ≥ 300 slowly seed knowledge (max 250‰ per exposure, ≤3%/day per
  NPC, seeded per (day, A, B, npc)). Fleeing buys time, not immunity.
  Validated: city reaches Suspected 111 by demo day 44, 145 at day 100 —
  never near the 600 ban. Emergent: city hearers then gossip within the city
  (SysGossip chain), so rumors compound across regions.
- **T14 — Guard reactions** (`SysGuard = 6`): WANTED = any living guard of the
  region knows the player (≥600‰). While wanted in-region: 20% daily
  shakedown — 50g fine or expulsion to a seeded adjacent region. Guards do
  NOT block trade (the merchant ban remains the trade blocker, preserving the
  Phase 1 demo beat). Validated: demo shakedowns days 12–27 in village, none
  in city; 100-day check exiled the player day 55 when shakedowns drained
  gold below the fine.
- Tick order is now 7 systems: production → routes → construction →
  consumption → reputation → rumors → guards. Documented as sacred in
  HANDOVER.md decision 1.
- Shell: `status`/`reputation` show WANTED; `npcs`/`npc` mark witness vs
  hearsay; demo tracks city tier shifts and prints wanted status in the final
  report.
- **Golden hash re-validated**: `0x317dc005ddd669cd` → `0x6325c30ab70202de`
  (intentional divergence: new hashed field + new systems). All suites pass:
  selftest 8/8, double-run determinism, demo beats intact (kill → witnesses →
  Outlaw → VILLAIN 917 → reserve depleted → wall halted → buy REFUSED 865 →
  flee → city trade OK → city Suspected via rumors).

## v0.2.1 — 2026-12-24 — Portability + launcher (T11)

- **Problem**: `insanity.exe` failed with 0xC0000135 (STATUS_DLL_NOT_FOUND)
  outside an MSYS2 terminal — it linked libstdc++-6.dll / libgcc_s_seh-1.dll /
  libwinpthread-1.dll (the last pulled in transitively by libstdc++) from
  `C:\msys64\ucrt64\bin` via PATH only.
- **Fix**: CMake POST_BUILD step copies the three runtime DLLs next to the
  exe after every link, with the source directory derived from
  `${CMAKE_CXX_COMPILER}` (no hardcoded machine paths). Added `play.bat` —
  a double-clickable launcher that cds to the project root (so
  `data/world.json` resolves) and passes args through (`play.bat demo` etc.).
- **Validated**: exe + play.bat run with PATH stripped to System32 only;
  `insanity test` still PASS with golden hash MATCH; selftest 8/8.

## v0.2.0 — 2026-12-24 — Phase 1 balance pass + golden hash + REPL fix

Balance changes (all driven by demo observation — the first cascade run showed
the story beats failing):

- **Carpenter job yields no raw wood** (`kJobYield[Carpenter]` {1,0,0} →
  {0,0,0}). Why: the city carpenter's +1 wood/day let Green Rock City build a
  stockpile, so the South Wall completed (day 26) instead of HALTING when
  village caravans stopped — the core cascade beat was lost. Carpenters now
  express value purely as the +100‰/day construction bonus.
- **Witness knowledge 600‰ → 800‰**. Why: with 600‰ the notoriety peak (665)
  decayed below the 600 ban threshold by day ~28, so the day-30 trade refusal
  never fired. With 800‰ the village peaks near 1000 and stays VILLAIN
  (≥660) through day 45.
- **Green Rock City initial wood 30 → 0**; **South Wall baseProgress 150 →
  250**; **city Master Wu: carpenter → quarryman (stonemason)**. Why: the wall
  must be 100% caravan-dependent so it halts the moment exports stop; the
  higher base pace compensates for losing the city carpenter bonus. Result:
  wall HALTED at 7500/10000 on day 17, exactly as designed.
- **Golden hash embedded**: `0x317dc005ddd669cd` (seed 20261224 + runScript,
  45 days incl. kill/trade/travel). `insanity test` now enforces it. Any
  future balance change must re-validate and update this constant + this file.
- **REPL fix**: action refusals were printed twice (branch print + trailing
  print). Trailing print removed.

Validation: selftest 8/8; test PASS + golden MATCH; demo fires every milestone
in order (kill → witnesses → Outlaw → VILLAIN → reserve depleted → wall
halted → buy refused → flee → city trade OK); piped REPL play session clean.

## v0.1.0 — 2026-12-24 — Project foundation & Phase 1 implementation

- Created governance docs: GrandPlan.md (vision/pillars), HANDOVER.md (state),
  ENGINE_TASKS.md (backlog), CHANGELOG.md (this file), README.md (build/run).
- Toolchain validated: CMake 4.5.2 + g++ 16.2 (MSYS2 ucrt64) + Ninja 1.13.2,
  C++20, no fast-math (determinism requirement). Documented the critical PATH
  requirement (cc1plus DLL deps) after diagnosing a silent compile failure.
- Sim core: `sim/fixed.hpp` (Q24), `sim/rng.hpp` (SplitMix64 + Xoshiro256++ +
  stream seed derivation), `sim/types.hpp`, `sim/world.hpp/.cpp` (regions,
  NPCs, buildings, trade routes, reputation/gossip, economy, player actions,
  FNV-1a state hash). Fixed tick order: production → routes → construction →
  consumption → reputation.
- Data: `data/world.json` — Liu Village (11 NPCs) + Green Rock City (9 NPCs),
  2 buildings, 1 wood caravan route, seed 20261224.
- Shell: `app/main.cpp` — REPL (17 commands), scripted `demo`, `test`
  (double-run determinism), `selftest` (primitives), `hash`.
- Vendored nlohmann/json v3.11.3 single header (SYSTEM include).
- Clean build, zero warnings; determinism verified (identical hashes across
  runs).
