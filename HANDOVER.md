# HANDOVER - Reverend Engine

Last updated: 2026-12-29 (Phase 3.1 complete — interactive Witness camera & articulated 3D rigs; Phase 3.2 vision & governance truth-pass).

This file is the authoritative state document for the next agent. It describes what exists,
how it fits together, what was decided, what is verified, and what to do next.

---

## 1. What this is

A C++17 + raylib 6.2 real-time dark-xianxia cultivation game engine transitioning from the
frozen legacy 2.5D isometric prototype to **Candidate A (True 3D Witness)**. Working title
**Reverend Engine**, executable `reverend_engine.exe`. Long-term design north star:
`docs/VISION.md` (*The World Does Not Look Back*). Mandatory engineering/git/honesty rules:
`AGENTS.md`.

- Location: `C:\Users\HP\Desktop\MANIM` (git repository, branch `recovery/roadmap`, tag
  `baseline-98-13` at `4d1ad1b`, one verified checkpoint commit per accepted phase/sub-phase;
  never stage `build/` or `OLD-PROJECT/`).
- Toolchain: MSYS2 ucrt64 at `C:\msys64` - GCC 16.2.0, CMake 4.5.2, Ninja 1.13.2, raylib 6.2.
- Build flags: C++17, `-Wall -Wextra -Wpedantic`. The build is **not** warning-free: one
  known pre-existing compiler warning remains in `src/core/batch.cpp::arc()` (unused
  `d0`/`d1`). The former `src/game/game.cpp::beginRun()` warning was eliminated in Phase
  2.0a.
- Windows PowerShell is the shell. Use `cmd /c build.bat ...`.

## 2. Quick start

```bat
cmd /c build.bat               :: configure + build
cmd /c build.bat run           :: launch the legacy 2.5D full-compound game
cmd /c build.bat witness       :: launch the True 3D Witness Proof Slice
cmd /c build.bat smoke         :: headless deterministic test
cmd /c build.bat capture       :: legacy 2.5D screenshots -> build\captures
cmd /c build.bat probe-witness :: Candidate A 3D Witness probes (1-8 & 10)
cmd /c build.bat soak [N]      :: 1-60 day soak (default 15)
cmd /c build.bat clean         :: nuke build\ and rebuild
```

Current verification status:

| Check | Result |
|---|---|
| Build | clean, **0 new warnings** (only pre-existing `batch.cpp::arc()` warning) |
| Boundary audit | **`BOUNDARY_AUDIT_HITS=0`** (`src/sim/*`, `world.hpp`, `world.cpp`, `proof_slice.hpp`) |
| `reverend_engine.exe --smoke` | **98 passed, 0 failed** |
| `build.bat capture` | **13 saved, 0 failed** (legacy 2.5D) |
| `reverend_engine.exe --test-proof-slice` | **11 passed, 0 failed** |
| `reverend_engine.exe --probe-camera-independence` | **7 passed, 0 failed** (`0` diffs / 25,000 steps; hash `44b47371684c6494`) |
| `reverend_engine.exe --probe-witness` (Phase 2.4 frozen baseline) | **11 passed, 0 failed** (Run B; `720p p95=8.85 ms`, `1080p p95=12.25 ms / max=23.03 ms`) |
| `reverend_engine.exe --probe-witness` (Phase 3.1 `3edf2e9`) | **11 passed, 0 failed** (`720p p95=8.58 ms`, `1080p p95=12.51 ms / max=26.88 ms`, Probe 10 `drift=6.6%`) |
| `reverend_engine.exe --soak 15` | **8 passed, 0 failed** (post-2.1 baseline hash **`0x3f2d80fa3cb1f746`**, `463.3 s`) |

Phase 2 Witness Proof Slice is formally **`GO — Candidate A (True 3D Witness)`** — see
`docs/evidence/PHASE2_EVIDENCE.md` §6–8. Run `cmd /c build.bat witness` to launch the
interactive 3D Witness Proof Slice. `--soak 0` exits with code 2.

## 3. Controls

`WASD` move (screen-relative) - mouse aim - `LMB`/`J` slash - `Q` Moonlight Gu -
`RMB` hold to guard (Locked view) - `Shift`/`Space` dodge - `E` offer stones at the
altar, trade with the merchant, donate 1 Primeval Stone at the clan pavilion (if nearby,
treasury not full), villager dialogue - `C`/`Tab` camera toggle - wheel zoom
(0.92-4.4 Locked, 0.55-2.6 RTS) - `Z`/`X` smooth view rotation (also `MMB` drag in
Locked view; `MMB` pans in RTS) - RTS: `RMB` move order - `Esc`/`P` pause - `H`/`F1`
help - `Enter` confirm - `R` restart on end screens - `Q` quit (title/pause/end
screens only).

The HUD top-right shows `YOU` (player), `AIM` (ground point under the cursor), zoom and yaw -
use it to specify exact coordinates for new content.

## 4. Architecture

The codebase is separated by a compile-time enforced simulation/presentation boundary
(`BOUNDARY_AUDIT_HITS=0`):

- **Simulation (`src/sim/`):** standalone `Simulation` (`simulation.hpp/.cpp`) and village
  simulation (`sim_village.cpp`) — zero camera, viewport, UI, or renderer dependencies.
- **True 3D Witness presentation (`src/witness/`):** `witness_camera.hpp/.cpp` (perspective
  Witness follow camera + 9-ray cutout occlusion), `witness_scene.hpp/.cpp` (single GLSL 330
  shader, mist/rain, Proof Slice architecture), `witness_rig.hpp/.cpp` (hierarchical
  articulated 3D player/villager/hound rigs), and `witness_mode.hpp/.cpp` (interactive
  `--witness-slice` loop).
- **Transitional legacy 2.5D presentation (`src/game/`, `src/core/`, `src/world/`):**
  `game.hpp/.cpp` (shell wrapping `Simulation` + input adapter + RTS render cache),
  `game_render.cpp`, `game_ui.cpp`, `world_render.cpp` (intentionally frozen until
  full-compound 3D migration retires it cleanly), `batch.cpp`, and `camera.hpp`
  (`IsoCamera`).

```
src/main.cpp                window setup, fixed-step loop (60 Hz, max 5 steps), input
                            edge-mapping, CLI dispatch: --smoke --capture <dir> --soak [days]
                            --probe-camera-independence --test-proof-slice --witness-slice
                            --probe-witness --help
src/verify/harness.hpp/.cpp shared harness: Script, Checker, renderSmokeFrame, kStep
src/verify/smoke.cpp        runSmoke: 98-check deterministic verification
src/verify/capture.cpp      saveScreenshot, runCapture: 13 named legacy 2.5D screenshots
src/verify/soak.cpp         runSoak: multi-day determinism + invariant checks
src/verify/probe_camind.cpp runProbeCameraIndependence: Phase 2 Probe 9 (25k steps)
src/verify/slice_test.cpp   runProofSliceTest: Phase 2.1 ProofHall standalone self-test
src/verify/probe_witness.cpp runProbeWitness: Phase 2.2+2.3 Probes 1-8 & 10 (vsync off)
src/sim/simulation.hpp/.cpp standalone camera-independent Simulation + SimCommand
src/sim/sim_village.cpp     village simulation, clock/schedules, villagers, resources, security
src/witness/witness_camera.hpp/.cpp Candidate A True 3D Witness camera + 9-ray cutout occlusion
src/witness/witness_scene.hpp/.cpp  lightweight GLSL 330 3D Proof Slice renderer + rain/mist
src/witness/witness_rig.hpp/.cpp    hierarchical articulated 3D character/villager/hound rigs
src/witness/witness_mode.hpp/.cpp   interactive --witness-slice entry point
src/core/math.hpp           V2/D2 vectors, clamp/lerp/easing, cubic Bézier helpers
src/core/theme.hpp          palette `re::pal` ("Vector Manim": ink, parchment, gold,
                            cinnabar, jade, moon, soil, wood, water)
src/core/batch.hpp/.cpp     `Painter` - batched rlgl triangles (legacy 2.5D renderer)
src/core/camera.hpp         `IsoCamera` - legacy 2.5D projection (shell-only)
src/core/audio.hpp/.cpp     procedural PCM synthesis + `Sfx` enum (skipped headless)
src/world/proof_slice.hpp   single source of truth for ProofHall & South Gate geometry
src/world/world.hpp/.cpp    `World` - deterministic chunk streaming, terrain tiles, props,
                            canonical gate state, pure memoized `propsForChunk`, collision
src/world/nav.hpp           `NavGrid` - walkability grid baked from the same collision truth
src/world/world_render.hpp/.cpp frozen legacy 2.5D prop/ground renderer (minimal ProofHall draw)
src/game/game.hpp/.cpp      Game shell over Simulation (IsoCamera, input adapter, RTS render cache)
src/game/game_render.cpp    legacy 2.5D world/character/battlefield presentation
src/game/game_ui.cpp        fonts/text helpers, HUD, minimap, altar marker, overlays
assets/fonts/               Cinzel.ttf, Spectral-{Regular,SemiBold,Italic}.ttf + OFL
```

The render order in `Game::render()`: `ClearBackground(Ink)` -> `renderWorld()` -> HUD +
altar marker (Playing/Paused) -> Title/Pause/End overlay -> help overlay if open.

## 5. Critical technical decisions (do not regress these)

1. **`Painter` must bind raylib's shapes texture and emit its white-texel UV.**
   In raylib 6.2 the default 2D shader does `vertexColor * texture(...)`. Raw rlgl triangles
   with texture 0 sample nothing and disappear. `Painter::begin()` does
   `GetShapesTexture()`/`GetShapesTextureRectangle()` and `vertex()` writes that UV.
2. **`Painter` disables back-face culling for its pass.** raylib 6.2 enables
   `GL_CULL_FACE` in `rlglInit`, and procedural quads/polygons have mixed winding. Without
   this, terrain tiles were invisible. `end()` restores culling.
3. **Screen capture must flush the batch first.** `rlReadScreenPixels` (inside
   `LoadImageFromScreen`) does not call `rlDrawRenderBatchActive()`; `saveScreenshot` in
   `src/verify/capture.cpp` does it explicitly.
4. **Floating origin.** World positions are doubles; `IsoCamera::project` subtracts the
   camera position before converting to float pixels, so 10-million-unit coordinates stay
   jitter-free.
5. **Deterministic chunks.** `World::floorDiv`/`chunkKey` (handles negative coordinates),
   hash-based tile/prop generation from the world seed. Same seed -> same world.
6. **UI is authored at 1280x720 and scaled** by `uiScale(w,h)` (clamped 0.72..1.40) around
   the viewport centre. Clickable hit-boxes live in `game.hpp` (`pausePanelRect`,
   `pauseResumeRect`, `endPrimaryRect`, `helpPanelRect`, ...) so simulation and rendering
   always agree.
7. **Fonts** load an explicit glyph set (ASCII 32-126, Latin-1 0xA0-0xFF, U+2013/2014/
   2018/2019/201C/201D/2022/2026) with mipmaps + trilinear filtering. Display base 72px,
   body/semi/italic 40px. Add codepoints here if new UI text needs them.
8. **HighDPI is enabled** (`FLAG_WINDOW_HIGHDPI`): framebuffer renders at physical density;
   layout and mouse input stay in logical coordinates. Capture PNGs may therefore be larger
   than 1280x720 on scaled displays.
9. **Runtime DLLs are copied next to the exe** by CMake (`libraylib.dll`, `glfw3.dll`,
   `libgcc_s_seh-1.dll`, `libstdc++-6.dll`, `libwinpthread-1.dll`). raylib 6.x is GLFW-based:
   forgetting `glfw3.dll` makes the exe fail on launch outside the MSYS2 shell. Keep the list
   complete, or the game only runs from an MSYS2 terminal.
10. **NPCs are data, not objects.** A `Villager` is a small POD struct (position, target,
    gait, role, seed); the puppet is derived from those numbers each frame, with no clips,
    sprites or skeletons. Wandering is deterministic (per-villager LCG seeded at spawn).
11. **View rotation lives in `IsoCamera::yaw`.** Every consumer must go through the camera:
    `project` rotates into view space, `groundAt` inverts it for picking, and
    `screenDirToWorld` is now a member (WASD stays screen-relative after rotating). Never
    hand-roll the iso projection elsewhere.
12. **Adaptive tessellation** in `Painter::circle/ellipse/arc`: segment counts grow
    with on-screen radius, which is what keeps close-ups smooth at 4.4x zoom.
13. **Collision has one owner: the world.** `propBlocks`/`blockedCircle` live in
    `world.cpp`; gameplay movement and `NavGrid` both call them, so navigation can never
    disagree with what the player collides with.
14. **The village clock drives every schedule.** `dayClock_` (hours 0-24, 20 real seconds
    per hour) selects a `DayPhase` (Night/Dawn/Day/Dusk), and each villager chooses its
    destination from its occupation + the phase. The clock and all npc choices are
    deterministic, so the smoke test can assert behaviour (night -> home, day -> trades).

## 6. Simulation tuning (player/enemy tuning in `simulation.cpp`; village tuning in
`sim_village.cpp`; shared constants in `simulation.hpp`)

| Thing | Value |
|---|---|
| Player | speed 5.3, radius 0.36 |
| Sabre slash | range 3.35, half-arc 1.12 rad, damage 27, cooldown 0.34 |
| Moonlight Gu | essence 15, cooldown 0.55, damage 34, 55% splash within 2.0, range 2.8-12.5 |
| Dodge | stamina 30, cooldown 0.55, 0.36 s along a Bézier over 3.6 units, invulnerable roll+0.05 |
| Essence regen | 8.5/s after 0.9 s |
| Stamina regen | 27/s after 0.70 s |
| Guard (hold RMB) | frontal arc ±66°, chip damage 12%, stamina cost 1.45x damage; parry window 0.16 s (no cost, staggers attacker); guard break 0.85 s |
| Slash stamina | 9 per swing; out of stamina the cut does 60% damage |
| Bloodfang Hound | HP 50, speed 3.55, damage 16, windup 0.50, strike 0.14, recover 0.74, 1 drop |
| Rogue Gu Master | HP 78, speed 2.55, damage 26, windup 0.64, strike 0.16, recover 0.95, 2 drops |
| Merchant draught | 45 HP + full stamina for 1 Primeval Stone |
| Stones needed | 5 (`re::STONES_NEEDED`, `game.hpp`) |
| Village | walled compound 300 x 225 m (half extents 150 x 112.5); Spirit Gu Altar at (15.5, -7.0); spawn at (-0.6, 2.6); market square at x -21..-11, z 9..16 with 6 stalls + well; merchant at (-19.2, 11.2) |
| Population | 21 wandering villagers (5 roles) + 1 merchant, spawned per run |

Player/enemy tuning lives in `src/sim/simulation.cpp`; village tuning (granary, well,
keeper, academy, guard wages, villager HP, guard stats) lives in `src/sim/sim_village.cpp`;
shared constants such as `TREASURY_STONE_CAP` live in `src/sim/simulation.hpp`.

## 7. World & canon notes

- The world is a pure function of `(seed, x, z)`: terrain colour from value-noise fBm,
  props from per-chunk seeded rules, spawn requests when a chunk enters the bubble.
- Canon research lives in the in-repo portable copy `reference/WorldResearch`; the external
  `C:\Users\HP\Desktop\WORD BUILDING\WorldResearch` path is optional only. Respect the
  package's `safe_use` fields before relying on any claim as canon.
  Useful anchors: aperture = primeval sea inside the body, walls light -> water ->
  stone -> crystal by realm; primeval stones are grey condensed essence, currency AND
  cultivation fuel; Gu Yue Village is fortified, clan-run, on Qing Mao Mountain.
- Current visual mapping (stylised, not strict canon): Primeval Stone pickups are warm
  crystal shells with a jade/moon "primeval sea" core; HUD essence bar is teal, stamina
  amber; cinnabar seal + gold accents follow the "restrained red" visual constitution.
- `docs/DESIGN.md` maps the original "Manim game engine" idea to the code.

## 8. Known issues / limitations

- Interactive play was not exercised by an agent (no way to click through a window here);
  the same code path is covered by capture mode, and input mapping is covered by smoke.
- Captures on a scaled display are larger than 1280x720 because of HighDPI; that is
  expected, not a bug.
- Audio is simple procedural synthesis; no music.
- No save/load, no settings menu, no gamepad support.
- One gameplay loop only ("Refine the Aperture"); the world outside the village is
  wilderness without quests.
- **Temporary dual-renderer debt:** Legacy 2.5D (`src/game/game_render.cpp`,
  `src/world/world_render.cpp`, `src/core/batch.cpp`, `IsoCamera`) still serves full-compound
  `build.bat run` and `--capture`, while Candidate A True 3D Witness currently serves only
  the Proof Slice (`--witness-slice`, `--probe-witness`). Per Grand Plan v2 Stage 3
  Decision and `AGENTS.md`, legacy 2.5D must be retired cleanly once full-compound 3D
  migration completes — do not keep permanent dual-renderer debt.
- The village is a first simulation slice, not a completed village: `ProofHall`
  (lower-terrace Tavern seed 715) is the sole building with a physical continuous interior
  so far; other buildings still have no interiors (villagers "enter" them by disappearing
  at night), there is no general economy yet, and villagers only speak state-derived
  dialogue lines.
- The stone cycle has no general player control loop (the player cannot draw from the
  treasury); the player can donate 1 Primeval Stone at the clan pavilion with `E` when
  nearby and the treasury is not full, but still cannot draw from it.
- Unpaid guards keep their `unpaid` flag until the next paid dusk; the academy re-checks
  payment only at daybreak.
- Security is one loop, not a system yet: villagers can be wounded but never die, guards
  are assigned to towers and gates and do not patrol; the village is walled with four
  gates, and gate policy (gates close at nightfall when no guard is unpaid, reopen at
  dawn) exists.
- Villagers who flee can overlap buildings: the flee goal uses the same door points but
  the crowd separation ignores indoors villagers only.
- The `game_render.cpp` / `game_ui.cpp` split is done; `world_render.cpp` remains a large
  single translation unit and is intentionally frozen prototype presentation for now.
- Character creation and innate cultivation aptitude are not implemented; the prototype
  still uses "Fang Yuan" placeholder labels. See `docs/DESIGN.md` §12 for the intended
  design.

## 9. Next steps (revised roadmap order)

Governing plan: simulation-first governs simulation scope; `docs/WITNESS_CHARTER.md`
governs presentation and Phase 2. Gu Yue Village is the first vertical slice and every
system must scale to future settlements without redesign.

Done so far: terrain (layer 1), roads + navigation (2), buildings with semantic roles (3,
partial: registered buildings, no interiors), resources (two loops: primeval stones and
grain), occupations (5: five trades + merchant), daily schedules (6: village clock +
phases), economy (7: first circulation - scarcity pricing, merchant tax, player
donation), reputation (8: two ledgers - loyalty and pairwise bonds), security (9: beasts
threaten villagers, paid guards defend, walled perimeter with four gates), emergent events
(wolf tide + market day). See the historical appendix for detail.

Next, in the revised order:
1. **Phase 2 COMPLETE — Formal `GO` (Candidate A: True 3D Witness)**:
   - 2.0a (`d631fef`): compile-time `Simulation` / presentation split.
   - 2.0b (`255b25f`): Probe 9 Camera Independence (`7/0`, `0` diffs across 25,000 steps).
   - 2.1 (`5a1ea95`): `ProofHall` single-source spec, collision, NavGrid, Dusk NPC interior
     rule (fixed `v.target = goalPoint`), standalone slice test (`11/0`).
   - 2.2 + 2.3 (`f61f566`): Candidate A True 3D Witness Proof Slice (`--witness-slice`)
     and Probes 1–8 & 10 (`11/0` Run B on Intel UHD 620).
   - 2.4 (`66ddf21`): refreshed 15-day soak (`8/0`, `0x3f2d80fa3cb1f746`), human review notes,
     and formal `GO` recorded in `docs/evidence/PHASE2_EVIDENCE.md`.
2. **Phase 3.1 COMPLETE (`3edf2e9`)**:
   - Interactive Witness camera polish (`Tab` mouse-look, `MMB` drag orbit, South wall
     clearance lift `4.45 -> 4.80 m`, Defeat/Respawn flow), hierarchical articulated 3D
     character/villager/hound rigs (`src/witness/witness_rig.{hpp,cpp}`), 3D Moonlight Gu
     crescents, and GLSL 330/uniform optimizations (`probe-witness 11/0`, `720p p95=8.58 ms`,
     `1080p p95=12.51 ms / max=26.88 ms`, Probe 10 `drift=6.6%`).
3. **Next — Phase 3 (post-Go, strictly C++17 + raylib, atomic verified slices)**:
   - **3.2 (this pass):** commit `docs/VISION.md`, codify engineering/zero-dead-code/honesty
     rules in `AGENTS.md`, and truth-pass `HANDOVER.md`.
   - **3.3:** expand True 3D Witness renderer to the full compound + horizon world-spine
     landmark + geometry-triggered low-angle beat system, then **cleanly retire legacy 2.5D
     renderer** (eliminate dual-renderer debt).
   - **3.4:** validate **one full causal chain** (e.g., lumberjack -> timber/repair ->
     monster wave consequence) in `Simulation` with deterministic verification.
   - **3.5+:** grounded DS2 combat/movement feel (`InputBuffer 0.25 s`, pivot arc, two-phase
     dodge roll, lock-on), classless equipment/Gu/apparatus capacity, qualitative Rank 1–5
     perception gulf, investigation/tracking Gu, and character creation + innate aptitude
     (`docs/VISION.md`, `docs/DESIGN.md §10 & §12`).
4. Preserve settlement-scoped, stable-ID, simulation/presentation-independent rules.

## 10. Verification commands

```bat
cmd /c build.bat smoke
cmd /c build.bat capture
cmd /c build.bat test-proof-slice
cmd /c build.bat probe-camind
cmd /c build.bat probe-witness
cmd /c build.bat soak 15
```

Expected: smoke `98/0`, capture `13/0`, slice test `11/0`, probe-camind `7/0`,
probe-witness `11/0`, soak 15 `8/0` (`0x3f2d80fa3cb1f746`).

---

# Historical Implementation Appendix
*The following sections (§11-22) are preserved as a historical record of implementation phases.
For current project status and active priorities, refer to Sections 1-10 above.*

## 22. H3 - district build-out

| Field | Value |
|---|---|
| Upper terrace | Clan pavilion (moved from the old center), ancestor shrine, retainer homes, a watch post near the north gate. |
| Mid terrace | The original dense core: academy, training ground/arena, market square, tea house, well, stalls, hostel. |
| Lower terrace | Market row stalls, dorm houses, a tavern, and the crop-field plots (south fields). |
| Streets | Grand central avenue (8 m) from the south gate to the north gate across both stairways, district cross streets (6 m) on the upper/lower terraces, and a spur to the pavilion. Street quads follow `groundHeight` on the ramps. |
| Camera | RTS zoom range extended to 0.12-2.6 so the eagle-eye view can frame the whole compound (`town` capture). |
| Rule respected | Every added building takes an existing simulation role (Home, GuardPost, MarketStall, Tavern) - no decorative-only buildings. |

Known limits: the interior is still sparse compared with the document's density target, wall height is not yet the 5 m spec, and there are no retaining walls or inner tier gate.

## 21. H1 - the terrace height model (3-tier village, stage 1)

The village now sits on a terraced mountainside instead of flat ground.

| Field | Value |
|---|---|
| Height function | `World::groundHeight(x, z)`: the village terrace is 0; the ground climbs +8 north of the wall line and falls -8 south, with the wall lines as terrace edges and the height fading out east/west. |
| Stairways | The grand stairways pass through the north and south gates (`x` within ±7, a 14-unit ramp either side of the wall line). |
| Collision | `blockedCircle` treats any step taller than 0.6 units as a wall, so cliffs block everyone and only stairways connect terraces. `NavGrid` bakes the same truth. |
| Rendering | Terrain tile corners follow `groundHeight`; every prop stores `Prop::baseY` at chunk load and draws from it; entities project through `Game::worldToScreen`. |
| Camera | `IsoCamera::focusY` follows the viewed terrace (the player in Locked view, the RTS center in free view), so climbing keeps the subject framed. |
| Validation | Five smoke checks: the ground climbs north, the village terrace is level, a cliff away from the stairway, the stairway connects the terraces, a cliff cell is blocked. |

This was stage 1 of the 3-tier town re-scope. Stage 2 (H2) has since grown the compound to the 300 x 225 m core with the tier boundaries at `VILLAGE_TIER_EDGE` = 37.5 (Upper north, Mid center, Lower south) and made settlement navigation independent of streaming (the authored village props are baked into `NavGrid` even where chunks are unloaded, at a 0.75 m cell size). The existing built-up core still occupies the middle terrace; redistributing districts onto the upper/lower terraces is the remaining layout work.

## 20. Security #3 - gate policy

| Field | Value |
|---|---|
| Rule | At nightfall the gates close if `unpaidGuards_ == 0`; if any guard is unpaid they stay open (with a warning toast). Dawn reopens them. |
| Mechanism | `Prop::closed` on gate props, honoured by `propBlocks`; `World::setGatesClosed` applies it to every gate in the loaded bubble. |
| Consequences | Barred gates keep the wolf tide out; unpaid guards let it walk in. Gate guards now stand inside the wall. |
| Validation | Three smoke checks: paid guards bar the gates, unpaid guards leave them open, dawn reopens them. |
| Known limits | Gate state is not persisted per chunk (a reloaded chunk regenerates open); the NavGrid is not rebuilt when gates close (night paths are inside the walls). |

## 19. Dialogue and market day

| Field | Value |
|---|---|
| Dialogue | `E` near a villager (no altar/merchant/pavilion in range) makes them speak; the line is chosen from their state (hungry, wounded, unpaid, loyalty high/low, merchant opinion of you) or their trade. The bubble is UI text anchored to their world position and fades after 3.4 s. |
| Market day | Every third day at Day phase entry the market takes over: villagers gather in the square (guards stay posted), the peddler discounts his wares, a banner announces it. It closes at dusk. |
| Validation | Five smoke checks (90 total): a clear villager exists, `E` talks, market day starts, the discount applies, the market closes at dusk. |

## 18. Relationships #2 - pairwise bonds

| Field | Value |
|---|---|
| State | `Game::bonds_`: an n*n directional opinion matrix between villagers (n fixed at spawn), -1..1 |
| Feeds it | Shared idle time at dusk within 3.2 units (+0.012/s each way) |
| Reads it | Social clustering: when loitering, a villager picks a spot around its best-liked neighbour instead of a random one |
| Validation | One smoke check: bonds warm during an evening at the tavern (max bond > 0.03; observed 0.21) |

The bond matrix is O(n²) memory by design; at hundreds of NPCs it should become a sparse neighbour list. Bonds never decay yet.

## 17. Resource Loop #2 - grain and hunger

| Field | Value |
|---|---|
| Origin | Worked crop plots (`BuildingRole::Field`, drawn as tilled rows south-east of the village) + farmers' labour |
| Production | At dawn: `5 grain x every able (unwounded) farmer` is harvested into the granary (cap 60) |
| Storage | The granary building (`BuildingRole::Granary`, stock on `VillageBuilding::stock`, starts at 30) |
| Consumption | At dusk: every villager eats 1 grain |
| Consequence | A villager who misses a meal is `hungry`: 20% slower and -0.08 loyalty (which feeds guard duty, academy attendance and merchant prices) |
| Depends on | Villager roles, wounds, clock phases, the relationship ledger |
| Depended on by | Loyalty, movement speed, the wolf tide's aftermath |
| Validation | Three smoke checks: dawn harvest fills the granary, an empty granary leaves everyone hungry, a stocked granary feeds the village |

Known abstraction: grain moves from fields to granary without a carrier (the harvest is a dawn settlement), unlike the primeval-stone cycle which has the spring keeper. A grain carrier is future work if the loop needs it.

## 16. Relationships #1 - the village remembers

| Field | Value |
|---|---|
| State | `Villager::loyalty` (opinion of the clan) and `Villager::playerOpinion` (opinion of Fang Yuan), both clamped to -1..1 |
| Feeds it | Payroll at dusk (+0.10 paid / -0.20 unpaid for guards), academy at dawn (+0.08 funded / -0.15 halted for students), the wolf tide outcome (+0.08 - 0.05 per villager wounded), donations at the pavilion (+0.05 loyalty), draught purchases (+0.12 merchant opinion) |
| Reads it | Guard duty (`unpaid` guards only abandon the towers when loyalty <= 0.35), student attendance (same rule when the academy is halted), merchant price (-1 when opinion >= 0.30, +1 when <= -0.30) |
| Validation | Four smoke checks: unpaid guards lose faith, loyal guards serve unpaid, a liked merchant lowers his price, buying warms him to you |

Opinions are continuous memory: the village now carries the consequences of past events, not just their immediate flags. Pairwise villager-to-villager opinions are not implemented yet.

## 15. Wolf Tide #1 - the first emergent event

| Field | Value |
|---|---|
| Trigger | Night phase entry on an even day (`dayNumber_ % 2 == 0`), or `debugStartWolfTide` |
| Pack | 8 hounds spawned outside the four gates (2 per gate, radius 33.5-35.3) |
| Behaviour | The existing enemy AI: wolves target villagers and the player, are blocked by walls, and enter through the open gates |
| Defense | Guards fight at their posts; villagers flee indoors; wounds last six in-game hours |
| End | Dawn phase entry: surviving tide wolves scatter (removed), a summary reports slain wolves and wounded villagers |
| Validation | Five smoke checks: tide begins on the second night, brings a pack of 8, presses the village, dawn breaks it, survivors scatter |

The tide is deterministic: the same seed and clock produce the same pack and the same
outcome. `wolfTide_`, `tideWounds_` and `tideKills0_` are the event state; the HUD ledger
shows `TIDE` while it is active.

## 14. Security #2 - the village perimeter

| Field | Value |
|---|---|
| Perimeter | A rectangular walled compound, half extents `VILLAGE_HALF_X` 150 x `VILLAGE_HALF_Z` 112.5 (playable-scale re-scope), built from `PropKind::Wall` segments with corner posts, generated deterministically in `villageProps()`. |
| Gates | Four `PropKind::Gate` arches, one at the midpoint of each side; the gate passage has **no collision** while open - gates are the weak points of the perimeter. |
| Guard posts | Watchtowers and gates are both `BuildingRole::GuardPost`; guards are assigned across all six posts, so gate duty and tower duty share one mechanism. |
| Visibility | The wall blocks the player, enemies and the `NavGrid`; villagers path through the gates. |
| Terrain | The plateau is flattened against the wall rectangle (level inside, blending back to mountain terrain 4-18 units outside), so the whole settlement sits on level ground. |
| Validation | Two smoke checks: a mid-wall point is solid, the east gate is an opening. |

Known limits: the gates never close, guards do not patrol between posts, and the wall is
a single ring without ladders, crenellation combat or a wolf tide to test it.

## 13. Security #1 - threat pressure and guard response

The village exists because the outside world is dangerous (owner constraint: walls, gates,
towers, guards and patrols all derive from permanent environmental pressure).

| Field | Value |
|---|---|
| Threat | Wilderness beasts (hounds, rogue Gu Masters) choose the nearest vulnerable target - the player, or a villager in the open (the player is prioritised within 4 units). |
| Villager response | Flee home at 1.55x speed when a beast is within 7 units; on arrival they are indoors. |
| Injury | Villagers have 36 HP. A mauled villager is *wounded*: sent home for the day, removed from the trades, recovers at dawn. |
| Defense | A guard posted at a tower (paid, not wounded, `lastGoal == work`) strikes the nearest beast within 10 units of the tower door for 12 damage every 1.1 s. |
| Failure consequence | Unpaid guards don't defend -> villagers get wounded -> the spring keeper can be lost, stalling stone production -> treasury drains (a possible doom loop). |
| Validation | Four smoke checks: villagers flee, guards strike, unpaid guards don't, a mauled villager is wounded. |

### Architecture invariants in this system
- The simulation owns all state (`hp`, `wounded`, `unpaid`); the renderer only draws it.
- Deterministic: fixed timestep, no wall-clock randomness - the smoke scenario is
  reproducible.
- Guards are stationary defenders for now; patrolling is not implemented (technical debt).

## 11. Resource Loop #1 - the primeval-stone cycle

The first closed production loop. Source, storage, carrier, consumers, scarcity
consequences and validation all exist:

| Field | Value |
|---|---|
| Origin | The spirit spring condenses 1 stone per 90 s into the village well (cap 5). Full well = production stops. |
| Stock | `VillageBuilding::stock`: the well (source) and the clan pavilion (treasury, cap 18). |
| Carrier | The spring keeper (one elder, `Villager::keeper`): well -> pavilion by day, up to 3 stones per trip, carries them visibly. |
| Consumers | The academy (1 stone at daybreak to run lessons) and guards (1 stone wage each at dusk). |
| Depends on | `NavGrid`, building registry, occupations, village clock. |
| Depended on by | Academy lessons, guard attendance, village security. |
| Failure consequence | Empty treasury: the academy halts (students sent home) and guards go unpaid - they abandon the towers the next day until paid. |
| Validation | Six smoke checks: keeper deposits, academy paid/halted, unpaid guards recorded, unpaid guards abandon towers, paid guards return. |

Starting stocks: well 2, treasury 4. Tuning constants live at the top of `game.cpp`
(`WELL_STONE_CAP`, `STONE_REGEN_SECONDS`, `KEEPER_CARRY`, `ACADEMY_COST`, `GUARD_WAGE`);
`TREASURY_STONE_CAP` is in `game.hpp` because the HUD reads it too.

## 12. Economy #1 - stone circulation

| Field | Value |
|---|---|
| Price signal | The draught costs 1 stone when the well holds >= 3, otherwise 2 (`Game::merchantPrice`). |
| Player inflow | `E` at the clan pavilion donates 1 stone to the treasury (if not full). |
| Merchant | Buying a draught banks the paid stones as `merchantEarnings_`; at dusk they are taxed into the treasury (if it has space). |
| Loop | Spring supply -> price -> player purchases -> merchant earnings -> dusk tax -> treasury -> academy/guards -> (unpaid guards -> empty towers). |
| Validation | Five smoke checks: cheap/dear price, pavilion donation, merchant banking, dusk taxation. |

The HUD shows the live ledger (`WELL n · TREASURY n · UNPAID n`); the merchant prompt shows
the current price.
