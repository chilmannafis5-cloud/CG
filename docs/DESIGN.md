# Design - from "Manim game engine" to Reverend Engine

This document records the original idea and how the code implements it, so later agents can
tell which parts are load-bearing and which are taste.

## 1. The premise

Manim looks smooth because it is not drawing pictures - it is evaluating math. Three tricks
do most of the work:

1. **Bézier curves** for every shape (a circle is four cubic Béziers).
2. **Easing** (smoothstep and friends) applied to time before interpolating.
3. **Procedural animation** - the animation *is* the parameter change, not a frame sequence.

Reverend Engine applies all three in a real-time loop instead of an offline renderer. There
are no sprite sheets, no textures, no baked animation: every visible thing is a small
function of `(world seed, x, z, time, parameters)` evaluated every frame.

## 2. Layers (the "two engines" intuition)

The original idea described Engine 1 (calculation) and Engine 2 (input), passing messages.
In code this is one process with layers (the current prototype organization; the full
Witness boundary is not implemented - see `docs/WITNESS_CHARTER.md`):

| Layer | Where | Role |
|---|---|---|
| Input | `main.cpp` (`sampleBaseInput`/`sampleEdges`), `game.hpp` `InputFrame` | Reads keyboard/mouse once per fixed step, converts to intent (move axes, aim, pressed edges). |
| Simulation | `src/game/game.cpp`, `src/game/game_village.cpp` | Pure state: core loop, player, enemies, pickups, projectiles, state machine (`game.cpp`); village simulation, clock/schedules, villagers, resources, security (`game_village.cpp`). Fixed 60 Hz step, no rendering. |
| Presentation | `src/game/game_render.cpp`, `src/game/game_ui.cpp`, `src/world/world_render.cpp`, `src/core/batch.cpp` | Reads state, projects to screen, emits triangles through `Painter`, then raylib UI/text. |
| Deterministic state hashing | `src/core/simhash.hpp` | Deterministic state hashing for replay/soak determinism. |
| Verification harness | `src/verify/` (split from `src/main.cpp` in Phase 1.5): smoke, capture, soak entry points; no simulation or rendering logic. |

Screen coordinates never flow back into the simulation; the simulation never calls the GPU.
That separation is what makes `--smoke` deterministic and `--capture` reproducible.

## 3. How the vector rendering works

`Painter` is a thin batched triangle stream on top of `rlgl`:

- Primitives: `triangle`, `quad`, `quadGradient`, `rect`, `line` (thick quad + round caps),
  `polyline`, `strip`, `circle`, `ellipse`, `arc`, `polygon`, `polygonGradient`, `glow`.
- One `rlBegin(RL_TRIANGLES)` / `rlEnd()` per pass keeps thousands of shapes in a handful of
  draw calls. Complex art (trees, houses, altar) is composed from these primitives.
- Two raylib 6.2 gotchas are handled here and must stay handled: the shapes-texture white
  texel UV, and disabling back-face culling for the pass (see `HANDOVER.md` §5).

## 4. Where Bézier and easing actually appear

- **Dodge roll**: a cubic Bézier from the player to the dash target, with easing, followed
  by an invulnerability window sized to the roll duration.
- **Moonlight Gu**: the projectile follows a curved cubic Bézier toward the aim point;
  impact splashes nearby enemies.
- **Telegraphs and altar aura**: arc ribbons whose sweep is driven by a
  `progress` parameter - the Manim `Create`/path-trim idea in real time.
- **World assembly**: props scale/fade in with `easeOutBack` and a creation sweep when a
  chunk streams in - procedural "Create" animation.
- Easing library in `core/math.hpp`: `smoothstep`, `easeOutCubic`, `easeInCubic`,
  `easeOutBack`, `clamp01`, `lerp`, plus `cubicBezier` and vector helpers.

## 5. Infinite world without storing it

The world is not a file; it is a function:

- `terrain(x, z) = colour noise fBm(seed, x, z)` -> biome tile colours.
- Props are decided per chunk from a hash of `(seed, chunkX, chunkZ)`.
- `World::update(camera)` keeps a 9x9 chunk bubble (16x16 units each) around the camera,
  loading new chunks and erasing distant ones; a one-chunk hysteresis ring keeps
  panning along a boundary from thrashing.
- `CHUNK_RADIUS = 4` gives the 9x9 = 81 active chunks; with the one-chunk hysteresis
  ring the memory budget is up to 11x11 = 121 resident chunks. Smoke and soak enforce
  the 121-chunk budget, including after teleporting to (6000, -6000) or (-7200, 4800).

**Floating origin**: world coordinates are `double`; before projection the camera position
is subtracted and the result cast to `float`. The GPU only ever sees small numbers, so there
is no jitter at millions of units.

**Culling**: the ground loop iterates only world tiles covered by the camera's visible half
extent; props are per-chunk in the bubble. Off-screen math is simply never evaluated.

## 6. The two cameras (legacy prototype isometric presentation)

**Note:** This legacy prototype isometric presentation is superseded by
`docs/WITNESS_CHARTER.md` for Phase 2 Witness proof slice work. The camera described
here is a frozen baseline only.

One `IsoCamera` projection with two behaviours:

- **Locked (ARPG)**, default: camera chases the player with damped smoothing, zoom ~1.28
  (clamped 0.9-1.6) - the Diablo/Path of Exile feel.
- **RTS**: camera pans freely (WASD / middle-drag), zoom ~0.80 (clamped 0.55-1.35),
  right-click issues a move order - the top-down commander feel.

`C`/`Tab` toggles. Projection is a 2:1 isometric diamond: `ISO_X = cos(30°)`,
`ISO_Y = 0.5`, `BASE_SCALE = 30 px/unit`, height drawn straight up. The view can be rotated
smoothly around the camera center (`yaw`, damped like everything else); picking and
screen-relative movement invert the same rotation, so input stays correct at any angle. Zoom
goes from a wide RTS overview to a close-up where the character fills the frame - because
everything is re-evaluated math rather than a bitmap, the shapes stay sharp at any zoom.

## 7. Canon mapping (Reverend Insanity -> prototype)

| Canon (see WorldResearch) | In the game |
|---|---|
| Aperture = primeval sea inside the body | Essence bar + stone offering at the altar ("refine the aperture") |
| Primeval stones = condensed essence, currency and fuel | Pickups; 5 offered to win |
| Gu are refined and housed in the aperture | Moonlight Gu (ranged), Crescent Sabre (melee) |
| Gu Yue Village, Qing Mao Mountain | Starting village: clan pavilion, academy, shrine, market with stalls and well, taverns, inn, bamboo houses, training field, altar |
| Village life (mortals kneel to Gu Masters, packed streets) | Wandering villager puppets in five roles; market merchant trades for stones |
| Rank/stage aperture walls (light/water/stone/crystal) | Visual direction for future aperture upgrades |
| Beast tides / wild Gu Masters | Bloodfang Hound, rogue Gu Master enemies |

Research package: `reference/WorldResearch` (in-repo portable copy; evidence-graded;
respect its `safe_use` fields before treating any claim as canon). The external
`C:\Users\HP\Desktop\WORD BUILDING\WorldResearch` path is optional only.

## 8. Parameters, not objects

The original idea, quoted from the project notes:

> "hypothetically we can just parameter for the either character or lets say building even
> more we can just define parameters for each object so that everything loaded is
> represented as a mathematical equation rather than as baked 3D data or similar formats.
> This makes the system extremely lightweight and ensures that the resulting graphics are
> exceptionally sharp. Even for characters - which typically involve components like bones
> that require specific logic - we only need to define the relevant parameters; for
> instance, a 'rolling' action triggered by pressing the Shift key could simply invoke a
> pre-defined mathematical equation. Furthermore, what if we bypassed the use of
> `std::object` entirely and relied solely on mathematical equations?"

How the engine already embodies it:

- **Every visible thing is a parameter struct plus a pure draw function.** A tree, house or
  lantern is a `Prop` (kind, x, z, yaw, size, style, seed - a few dozen bytes), not a mesh.
  An enemy is position/state/timers; the drawing derives its pose from those numbers.
  The prototype player is a procedural puppet: walk bob is a sine of time, the slash is
  an arc driven by attack progress, the dodge is a Bézier evaluated from `t`.
- **Actions are equations, not clips.** `Shift` does not play a roll animation; it starts a
  Bézier interpolation with easing and an invulnerability window sized to it. The
  Moonlight Gu is a cubic Bézier in flight. There are no animation files, no skeletons.
- **No `std::object` hierarchy.** The simulation uses plain structs and free functions -
  no inheritance, no virtual dispatch for entities. Chunk tiles are a flat
  `std::array<TileInfo, 256>`; props are small vectors inside the chunk bubble.
- **Math is sent, never stored.** Each frame the CPU evaluates the equations into transient
  triangles through `Painter`; nothing is cached to disk and nothing is loaded from a model
  file. The only non-procedural assets in the project are the font TTFs used for text.

The smoke test asserts the same promise: two `World` instances with one seed reproduce
identical tiles and props, and a different seed produces a different world.

A future possibility towards the literal "GPU evaluates the equation" version is a fragment
shader that evaluates Bézier curves per pixel; it is not part of the current plan.

## 9. Legacy visual constitution (superseded by Witness Charter)

**Note:** This legacy visual constitution is superseded by `docs/WITNESS_CHARTER.md`;
it is kept here as history.

"Vector Manim": clarity first, muted earth pigments, clean geometry, restrained cinnabar
accents, gold and jade highlights, no bloom/fog/painterly effects. The palette lives in
`core/theme.hpp` (`re::pal`). Text is Cinzel for display and Spectral for prose. Everything
is procedural - no bitmap art is ever loaded.

## 10. The long-term vision: a post-Phase-2 content backlog

**Note:** This is a post-Phase-2 content backlog rather than immediate next work. The
governing order is: Phase 1 stabilization -> Phase 2 Witness Proof Slice and Go/No-Go
-> content expansion.

The stated goal is to *simulate what it would be like for a real human in a different
world* - not to tell a scripted story. The touchstone is **Kenshi's freedom** without its
thinness: a starting area so packed with things to find, do and learn that exploring 100%
of it takes roughly **two hours** (an aspirational, human-only target).

What the architecture already supports: an infinite deterministic world, chunk streaming,
data-oriented entities, procedural people and props, and a real-time ARPG/RTS camera. What
the vision still needs is **simulation depth and content**, in roughly this order:

1. **Interiors** - enterable academy, taverns, inn, pavilion, houses (a second "interior"
   world or a building state machine).
2. **Named NPCs with dialogue** and 2-3 side quests in the village (herbs for the merchant,
   hound culling for the guard, a missing student).
3. **Secrets and discovery** - hidden caches in the bamboo grove, a gambling den, and the
   spirit-spring cave under the clan pavilion (canon: the Awakening Ceremony descends a
   stone ladder to it).
4. **Economy** - sell drops, buy Gu and aperture upgrades; the merchant is the seed of it.
5. **More foes and elites** so the wilderness stays dangerous past the first loop.
6. **A discovery map / journal** so exploring is legible and completable.

The current build is the engine and the first loop; the 2-hour starting area is a content
target, not a claim.

## 11. Simulation-first architecture (governing plan)

The project has entered a phase where the engine is considered a stable Alpha and the
bottleneck is simulation depth. Simulation-first governs simulation scope; the Witness
Charter governs presentation and Phase 2. The governing rules:

- The village is not temporary content - it is the first complete vertical slice, and every
  system must scale to future settlements without redesign.
- Every mechanic, building, NPC or visual element must participate in at least one
  meaningful simulation loop. No decoration-first features, no placeholder systems.
- A village is "complete" only when its systems stay coherent without scripted
  intervention: routines run, resources circulate, the economy functions, relationships
  evolve, security responds, and the player is not required for the village to continue.
- Every building needs owners, users, stored resources, in/out interactions, maintenance
  and a role in both the economy and the social structure. Every NPC needs a profession,
  home, possessions, routine, needs, dependencies, obligations and relationships.
- Systems must declare what they consume, produce, and what depends on them.

Current status and layer order (Phase 1.4 docs complete; Phase 1.5 verification split
complete; next is the Phase 2 Witness Proof Slice and Go/No-Go decision; content expansion
follows only after a Phase 2 Go decision):

| # | Layer | Status in this build |
|---|---|---|
| 1 | Terrain | done + terraced height model (3-tier village re-scope stage 1) |
| 2 | Roads and navigation | done (street network + `NavGrid` A* over the whole 300 x 225 m settlement, streaming-independent) |
| 3 | Buildings | partial (districts seeded on all 3 terraces, no interiors; one physical interior is required only inside the Phase 2 proof slice) |
| 4 | Resources | two loops (primeval stones: spring → keeper → treasury → academy/guards; grain: fields → granary → meals → hunger → loyalty) |
| 5 | Occupations | done (five trades + merchant) |
| 6 | Daily schedules | done (village clock + phases) |
| 7 | Economy | first circulation: scarcity pricing, merchant tax, player donation |
| 8 | Reputation and relationships | two ledgers (loyalty/player opinion drive behavior; pairwise bonds drive clustering) |
| 9 | Security | first loop + perimeter (beasts threaten villagers, paid guards defend, walled village with four gates) |
| 10 | Emergent events | wolf tide + market day; villagers speak lines derived from their state |

The first proof of the architecture is Gu Yue Village: `BuildingRole` on authored props,
a `NavGrid` baked from shared collision truth, and villagers whose destinations are derived
from occupation + clock phase each frame.

## 12. Character creation (intended; not implemented)

- The current prototype represents the player with the legacy "Fang Yuan" placeholder; there
  is no character creation or aptitude system yet.
- Intended: the player creates a new character, not Fang Yuan, beginning in Gu Yue Village /
  the starting settlement.
- Intended: innate cultivation aptitude is assigned at creation using tiers A/B/C/D and
  percentage weights. Exact grade percentages and roll weights are not fixed; treat them as
  game tuning, not verified canon.
- Difficulty is emergent from the character's innate aptitude and choices, not a selectable
  Easy/Normal/Hard mode.
- Character identity and aptitude should be data-driven, deterministic,
  serializable/migration-friendly, and settlement-agnostic.
- "Replacing Fang Yuan" or timeline selection remains undecided and is not part of this note.
- Implementation is post-Phase 2 work. Neither Phase 1 stabilization nor the Phase 2 Witness
  Proof Slice depends on it.
