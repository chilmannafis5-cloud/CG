# INSANITY — a deterministic world-simulation game

A single-player simulation game inspired by the *Reverend Insanity* premise:
you are a Gu Master in a living world where every action cascades. Kill a
woodcutter and the wood supply drops, city construction stalls, rumors spread,
merchants brand you a **villain**, prices rise or trade is banned — and you
must travel to another region.

Everything is deterministic: same seed + same actions = bit-identical world.

> **Play order:** governance docs first — `GrandPlan.md` (vision) →
> `HANDOVER.md` (current state) → `ENGINE_TASKS.md` (backlog) →
> `CHANGELOG.md` (history).

## Build

Requires MSYS2 UCRT64 (CMake 4.5.2, g++ 16.2, Ninja 1.13.2 — all under
`C:\msys64\ucrt64\bin`).

**Important:** `C:\msys64\ucrt64\bin` must be on `PATH` when compiling —
g++'s internal compiler (`cc1plus.exe`) loads its DLL dependencies from that
directory, and it fails silently otherwise. From PowerShell:

```powershell
$env:PATH = "C:\msys64\ucrt64\bin;" + $env:PATH
cmake -S . -B build -G Ninja `
  -DCMAKE_CXX_COMPILER=C:/msys64/ucrt64/bin/g++.exe `
  -DCMAKE_MAKE_PROGRAM=C:/msys64/ucrt64/bin/ninja.exe
cmake --build build
```

(Or just run everything from an MSYS2 UCRT64 terminal, where PATH is set.)

## Run

**Easiest: double-click `play.bat`** — launches the interactive game.
(Or `play.bat demo` for the scripted story, `play.bat test` for the
determinism check.)

The exe is self-contained (runtime DLLs are bundled into `build\` by CMake),
so it also runs from any terminal. All commands expect the project root as
working directory (they load `data/world.json`):

```
build\insanity            # the game — interactive console REPL (type 'help')
build\insanity demo       # scripted cascade demo: kill → consequences → flee
build\insanity test       # determinism test (double-run hash + golden hash)
build\insanity selftest   # fixed-point + RNG primitive tests
build\insanity hash       # state hash of the freshly loaded world
```

## The cascade you can play

1. `tick 9` — watch the village economy run (caravans, construction).
2. `npcs` — find the woodcutter (Fang, npc 0).
3. `move 12 34` then `kill 0` — strike. Check `reputation` for witnesses.
4. `tick 20` — watch wood reserves drain, the city caravan stop, the wall
   repair halt, and rumors spread until the village brands you a VILLAIN.
5. `buy wood 5` — refused. `travel "Green Rock City"` — trade there instead.

## Layout

```
sim/     deterministic simulation core (headless, zero dependencies)
data/    JSON world definitions — regions are data, not code
app/     console shell: REPL, scripted demo, determinism tests
build/   CMake output (generated)
```
