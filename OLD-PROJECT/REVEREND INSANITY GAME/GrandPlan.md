# GrandPlan.md — Destination & Philosophy

> Strategic context only. NOT an implementation checklist. For current work see ENGINE_TASKS.md.

## Vision

A single-player, lightweight simulation game inspired by *Reverend Insanity*.
The player is a Gu Master in a deterministic living world where:

- NPCs have jobs and evolve based on their location (village, city, region).
- The player's actions cascade through the economy: kill a woodcutter →
  wood supply drops → city construction stalls → rumors spread → the player is
  branded a **villain** → merchants raise prices or refuse trade → the player
  must travel to another region.
- Gu, cultivation, aptitude, and power scaling are deterministic, data-driven
  simulations — not hardcoded story beats.

## Engineering pillars (the anti-relapse constitution)

The previous incarnation of this project died because the engine, the animation
system, and five regions were attempted before the simulation shipped. These
rules exist so that never happens again:

1. **The simulation is the product. The renderer is a disposable shell.**
   The sim core (`sim/`) has ZERO dependencies on raylib/graphics/windowing.
   It runs headless in a console for its entire lifetime.
2. **All simulation math is integer / fixed-point.** No floating point enters
   the simulation. Ratios are expressed as per-mille integers. `Fixed` (Q24)
   exists for future rate math (Gu power scaling) and is covered by tests.
3. **Regions and content are data, not code.** Adding region 2–5 = JSON data
   rows, not new C++. The world loads from `data/*.json`.
4. **Everything is deterministic.** Same seed + same action log = bit-identical
   world state. Verified by a double-run hash test (`insanity test`).
   - Per-system RNG streams seeded from `(worldSeed, systemId, tick)` — PRNG
     state is never part of save data.
   - Simulation iterates `std::vector`s in stable ID order. Hash maps are
     lookups only, never iterated in sim code.
   - No `-ffast-math` / `-Ofast`, ever.
5. **No custom engine, ever.** When graphics arrive (Phase 3), raylib is the
   thin shell. If it breaks it is replaced in a day because nothing depends on it.

## Target architecture

```
sim/     headless deterministic core (THE product)
data/    JSON world definitions: regions, NPCs, buildings, trade routes
app/     console shell: REPL (the playable demo), scripted demo, tests
render/  (Phase 3, future) raylib low-poly 3D observer — pure viewer of sim state
```

Tick model: 1 tick = 1 in-game day. Fixed system order per tick (see
HANDOVER.md / world.cpp). Actions (move, kill, trade, travel) happen between
ticks and are logged.

## The destination (final shape)

- 5 regions as data (never as code scope creep), each with own economy,
  laws, notoriety state.
- Gu system: deterministic generation `(regionSeed, guId) → kind, grade,
  effect`; aptitude; mastery = f(talent, effort, days).
- Low-poly 3D raylib viewer: simple animated figures (2–3 gait animations),
  day/night tint, player walk/interact. Renderer observes the sim; it never
  drives it.
- Save/load = (world state, seed, tick). Trivial because of pillar 4.

## Scope discipline

A feature belongs in the plan only if it serves: (a) the world simulation,
(b) the deterministic Gu/power fantasy, or (c) the player's ability to see and
feel consequences. Everything else is out of scope, no matter how fun to build.
