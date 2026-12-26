# Changelog

All notable changes to Reverend Engine.

## 2026-12-27 - session 20 (v1.2: deterministic engine core)

### Added
- **`core/prng.hpp` — per-system PRNG streams**: `SplitMix64` seed derivation,
  `deriveSeed(worldSeed, systemId, streamTick)`, and `Xoshiro256++` PRNG.
  Every stochastic draw site (terrain, props, enemies, pickups, villagers,
  particles) derives its own seed from `(worldSeed, systemId, streamTick)`,
  so draws are independent of execution order and PRNG state never needs saving.
  System IDs (`SysTerrain`, `SysProps`, `SysEnemy`, `SysPickup`, `SysVillager`,
  `SysParticle`, `SysWeather`, `SysProjectile`, `SysCombat`) are stable ABI.
- **`core/simhash.hpp` — state fingerprinting**: `SimHasher` (FNV-1a 64-bit)
  with `val<T>`, `str`, and `vec` helpers. Any simulation class can produce a
  bit-stable fingerprint of its state for smoke tests, replay verification,
  and determinism regression.
- **`core/scheduler.hpp` — deterministic simulation scheduler**: `SimScheduler`
  registers systems with a stable ID and execution order; `tick(dt)` invokes
  them in fixed order every frame. Simulation is order-independent and
  reproducible regardless of registration order.
- **`Game::stateHash()`**: FNV-1a hash over the full simulation state (world
  seed, day, stones, kills, player, enemies, villagers, world prop/chunk
  count). Same seed + same actions = identical hash.
- **`Game::SimScheduler` integration**: enemy, villager, pickup, projectile,
  particle, and cleanup systems registered in `beginRun()` and ticked in fixed
  order via `simSched_.tick(dt)` in `updatePlaying()`.

### Changed
- `World::generateWildContent()`: replaced the single global `Rng` with three
  per-system `Xoshiro256pp` streams (`SysProps` for terrain props, `SysEnemy`
  for wild enemies, `SysPickup` for primeval stone nodes). Each stream is
  derived from `(seed_, systemId, chunkKey)` via `deriveSeed()`.
- `updatePlaying()`: camera and player remain direct (input-driven); all
  deterministic simulation systems now run through `simSched_.tick(dt)`.

### Verification
- `build.bat smoke`: 98 passed, 0 failed (no regression).
- Determinism: same seed reproduces identical tiles, props, and stateHash;
  different seed produces different world.

### Fixed
- **Character spin bug**: idle player no longer spins to follow the mouse aim
  point. `want` now only changes when blocking (face aim), attacking (face
  attack direction), or moving (face movement direction). When idle and
  stationary, `want = pl.facing` (face is preserved), so moving the mouse no
  longer causes the puppet to rotate uncontrollably.

## 2026-12-27 - session 19 (v1.1: smooth isometric character)

### Added
- **Player visual-facing spring**: `faceVisual` / `faceVel` / `leanAmt` on `Player` (presentation-only, never read by gameplay). A critically damped spring (ported from GAME NEW `MathSmoothing.hpp`) makes the puppet's shown orientation lag slightly behind gameplay facing, so rotation reads as weighted mass instead of a flat paper cutout snapping instantly.
- **Turn banking**: `leanAmt` scales with facing change rate and adds extra roll on the puppet (`f.rot = rot + pl.leanAmt`) when changing direction.
- **Smooth camera-relative facing**: `drawPlayer` now uses `cam_.yaw` to compute `sideFactor` / `frontFactor`, so Fang Yuan shows front / side / back as the view rotates — no longer a fixed sticker facing screen-right.
- **Continuous flip with minimum width**: `f.flip` is now `clamp(sideFactor, -1, 1)` with `minW = 0.24`, so the puppet never vanishes during rotation; `f.sx` scales with `sxMag = max(minW, |flip|)`.
- **Isometric foreshortening**: `f.sy = squash * fore` where `fore = 1 - 0.42 * (1 - |sideFactor|)` — the puppet squashes vertically when seen head-on and keeps full height from the side.
- **Weight sway**: the whole puppet shifts toward the standing leg while walking (`sway * 0.5 * u` on the anchor), and hip offsets follow per-leg stance.
- **Smooth front ↔ profile face crossfade**: eyes and mouth blend continuously between frontal and profile views based on `frontFactor` / `sideFactor`, replacing the hard `faceFront` binary switch.
- **Secondary motion**: hair trailing lock and sash tail now respond to `leanAmt` (turns) and `stepPhase` (walking rhythm) on top of their base sine sway.

### Changed
- `drawPlayer` facing: replaced `screenDir = ux - uz` binary with continuous `sideFactor`/`frontFactor` derived from `pl.faceVisual + cam_.yaw`.
- `Player` struct gains three presentation-only floats: `faceVisual`, `faceVel`, `leanAmt`.
- `drawPlayer` ground decals unchanged; smoke tests unchanged.

### Verification
- `build.bat smoke`: 98 passed, 0 failed (no regression).

## 2026-12-23 - session 18 (H3: district build-out)

### Added
- **District buildings on all three terraces**: the clan pavilion and ancestor shrine moved to the Upper terrace with retainer homes and a watch post; the Lower terrace gains a market row, dorm houses and a tavern. Every building takes an existing simulation role.
- **Grand central avenue** (8 m) from the south gate to the north gate across both stairways, district cross streets and a pavilion spur; street quads follow the terrace height.
- **Eagle-eye camera**: RTS zoom range extended to 0.12-2.6 and a `town` verification capture added (13 captures).

## 2026-12-23 - session 17 (H2: 300 x 225 m core envelope)

### Changed
- **Compound resized** from 66 x 60 m to the playable-scale **300 x 225 m** core (`VILLAGE_HALF_X` 150, `VILLAGE_HALF_Z` 112.5), per the owner's option (B). The wall, gates, plateau flattening and minimap outline all follow the same constants.
- **Tier boundaries moved inside the walls** at z = +-37.5 (`VILLAGE_TIER_EDGE`): Upper (north), Mid (center, the existing village), Lower (south), connected by the grand stairway on the central avenue.
- **Settlement navigation is streaming-independent**: `NavGrid::build` now accepts authoritative static props, so the authored village is baked even where chunks are not loaded (0.75 m cells, 0.45 m agent radius - never slips between walls).
- **Crop plots moved to the lower terrace** (south fields) and are drawn at their terrace height.
- Minimap compound outline is clipped to its panel.

## 2026-12-23 - session 16 (H1: terrace height model)

### Added
- **Gameplay ground height** `World::groundHeight(x, z)`: the village is a terrace on the mountainside - the ground climbs 8 units north of the wall line and falls 8 south, fading east/west, with grand stairways through the north and south gates.
- **Cliff collision**: `blockedCircle` rejects steps taller than 0.6 units, so terraces connect only by stairways; the `NavGrid` bakes the same truth.
- **Height-aware rendering**: terrain tile corners follow the height; every prop records `Prop::baseY` at chunk load; entities project through `Game::worldToScreen`.
- **Camera height focus**: `IsoCamera::focusY` follows the viewed terrace so climbing keeps the subject framed.
- Five validation checks (98 total).

## 2026-12-23 - session 15 (Security #3: gate policy)

### Added
- **Night gate policy**: at nightfall the four gates are barred (planks, cross-brace and a
  red watch lantern) when the guards are paid, and left open when they are unpaid - so an
  empty treasury literally opens the village to the wolf tide.
- **Runtime gate collision**: `Prop::closed` is honoured by the shared collision, and
  `World::setGatesClosed` applies it to every gate in the bubble; gates reopen at dawn.
- **Gate guards stand inside the wall**, not outside it.
- Three validation checks: paid guards bar the gates, unpaid guards leave them open, dawn
  reopens them.
- New `rotated` verification capture (12 captures total).

### Changed
- **The village compound is now rectangular** (half extents 33 x 30) with one gate at the midpoint of each side and corner posts, following the reference map; the terrain plateau and the minimap outline use the same rectangle.

### Fixed
- **Buildings are volumetric from every camera angle.** All four wall faces are drawn
  painter-sorted, all four roof slopes are sorted by eave depth, and the facade art (doors,
  windows, columns, steps) is drawn only while its faces point at the camera. Back views no
  longer show hollow shells - the prerequisite for entering them later.

## 2026-12-23 - session 14 (Dialogue and market day)

### Added
- **Villager dialogue**: `E` near a villager makes them speak a line derived from their
  state (hunger, wounds, unpaid wages, loyalty, opinion of the player) or their trade,
  shown as a fading speech bubble anchored above them.
- **Market day**: every third day the square fills - villagers gather at the market,
  guards keep their posts, the peddler discounts his wares, and a banner announces it;
  the market closes at dusk.
- **Five validation checks** (90 total): a clear villager exists, dialogue fires, market
  day starts, the discount applies, the market closes at dusk.

## 2026-12-23 - session 13 (Relationships #2: pairwise bonds)

### Added
- **Pairwise opinion matrix** between villagers (`Game::bonds_`, n*n directional floats).
- **Shared time warms bonds**: villagers standing together at dusk gain mutual opinion.
- **Social clustering**: loitering villagers pick spots around their best-liked neighbour,
  so friend groups form at the tavern and market.
- One validation check (85 total): bonds warm during an evening at the tavern.

## 2026-12-23 - session 12 (Resource Loop #2: grain and hunger)

### Added
- **Grain economy**: farmers work two crop plots (drawn as tilled rows), the granary holds grain (cap 60, starts at 30), and at dawn every able farmer adds 5 grain.
- **Hunger**: at dusk every villager eats a grain. Those who miss a meal are hungry - 20% slower and less loyal, which already ripples into guard duty, academy attendance and merchant prices.
- **Three validation checks** (84 total): the dawn harvest fills the granary, an empty granary leaves the village hungry, a stocked granary feeds it.

### Fixed
- **Pre-existing camera bug in `IsoCamera::snap`**: the `z` parameter shadowed the camera's `z` coordinate, so the zoom argument was overwritten by the camera's z position before clamping. RTS zoom was silently driven by where the camera stood. Renamed the parameter and documented the trap.

## 2026-12-23 - session 11 (Relationships #1: the village remembers)

### Added
- **Opinion ledgers**: every villager tracks `loyalty` (toward the clan) and
  `playerOpinion` (toward Fang Yuan), both continuous -1..1 values.
- **Memory from events**: payroll, academy funding, wolf-tide outcomes, pavilion
  donations and draught purchases all move those opinions.
- **Behavior reads memory**: unpaid guards with loyalty > 0.35 keep their posts; students
  with loyalty > 0.35 attend a halted academy; the peddler's price drops or rises with his
  opinion of the player.
- **Four validation checks** (81 total): unpaid guards lose faith, loyal guards serve
  unpaid, a liked merchant lowers his price, buying warms him to you.

## 2026-12-23 - session 10 (Wolf Tide #1: the first emergent event)

### Added
- **Wolf tide**: every second night a pack of 8 hounds gathers outside the four gates and
  presses into the village. Guards fight at their posts, villagers flee indoors, and the
  existing enemy AI and wall collision do the rest.
- **Dawn resolution**: surviving tide wolves scatter, and a summary reports the wolves
  slain and villagers wounded. The HUD ledger marks `TIDE` while it is active.
- **Proper internal spawn path** `Game::spawnEnemyAt` (the debug hook now delegates to it).
- **Five validation checks** (77 total): the tide begins on the second night, brings a pack
  of 8, presses the village, breaks at dawn, and survivors scatter.

### Changed
- Villager wounds now heal after six in-game hours of rest instead of instantly at dawn -
  a tide wound actually costs the next morning's labour.
- `cleanupEntities` honours the `removed` flag so retreating wolves leave immediately.

## 2026-12-23 - session 9 (Security #2: the village perimeter)

### Added
- **Outer wall**: a deterministic ring of `PropKind::Wall` segments at radius 30 with
  rammed-earth faces, stone plinths and wooden walkways (canon: four doors and outer walls,
  ch. 149).
- **Four gates**: `PropKind::Gate` arches at the cardinal points. The passage has no
  collision by design - the gates are the perimeter's weak points.
- **Gate guard duty**: gates and watchtowers share `BuildingRole::GuardPost`, so guards are
  assigned across six posts with the existing defense mechanics.
- **Larger plateau**: the village terrain flattening now extends past the wall ring.
- Two smoke checks (72 total): the wall is solid, the east gate is an opening.

### Fixed
- Guards no longer flee from beasts (they were caught by the civilian flee rule); they hold
  their posts and defend. Unpaid guards still stand down.

## 2026-12-23 - session 8 (Security #1: threat pressure and guard response)

### Added
- **Vulnerable villagers**: wilderness beasts choose the nearest vulnerable target (the
  player, or a villager in the open; the player is prioritised within 4 units).
- **Fleeing**: villagers run home (1.55x speed) when a beast is within 7 units and go
  indoors on arrival.
- **Injury**: villagers have 36 HP; a mauled villager is wounded, sent home for the day and
  recovers at dawn, leaving their trade.
- **Guard defense**: guards posted at a tower (and paid) strike nearby beasts for 12 damage
  every 1.1 s; unpaid guards do not defend.
- **Four validation checks** (70 total): villagers flee, guards strike, unpaid guards leave
  the towers undefended, a mauled villager is wounded.

### Changed
- Enemies now consider villagers as targets, which also affects normal play: beasts near
  the village are a real threat to its people, not only to the player.
- The schedule smoke test clears enemies first so schedules are tested in isolation.

## 2026-12-23 - session 7 (Economy #1: stone circulation)

### Added
- **Scarcity pricing**: the merchant's spirit draught costs one stone when the well holds
  three or more, two when the spring is low (`Game::merchantPrice`).
- **Player participation**: `E` at the clan pavilion donates a Primeval Stone to the clan
  treasury; the pavilion prompt shows when the treasury is full.
- **Circulation**: the merchant banks what he is paid, and at dusk his takings are taxed
  into the treasury (a full treasury leaves the coins with him).
- **Five validation checks** (66 total): cheap/dear prices, donation, merchant banking,
  dusk taxation.

### Changed
- `TREASURY_STONE_CAP` moved to `game.hpp` so the HUD and simulation share one number.
- The market verification capture now frames the peddler and shows the live price prompt.

## 2026-12-23 - session 6 (Resource Loop #1: the primeval-stone cycle)

The first closed production loop, per the simulation-first architecture review AR-0001.

### Added
- **Primeval-stone cycle**: the spirit spring condenses stones into the village well
  (regenerating, capped), one elder works as the **spring keeper** carrying up to three
  stones from the well to the **clan pavilion treasury**, and the treasury pays the
  **academy** (lessons at daybreak) and the **guards** (wages at dusk).
- **Scarcity consequences**: an empty treasury halts academy lessons (students sent home)
  and leaves guards unpaid - unpaid guards abandon their towers the next day until paid.
- **Village ledger HUD**: well stock, treasury stock, unpaid guards, halted lessons, plus
  the day/phase clock.
- **Six validation checks** (61 total): keeper deposits, academy paid/halted, unpaid guards
  recorded, unpaid guards abandon towers, paid guards return.

### Changed
- `VillageBuilding` now carries a `stock`, and villagers carry `keeper`/`carry`/`unpaid`
  state - the simulation owns the loop, the renderer only displays it.
- `Game::updateVillage` now composes the resource tick and the villager tick; the debug
  fast-forward drives both, keeping the clock fixed so schedule tests stay deterministic.

## 2026-12-23 - session 5 (simulation-first pivot: navigation, trades, schedules)

The project's governing plan moved to simulation-first: the village is the first complete
vertical slice, and engine work happens only when the simulation requires it.

### Added
- **Navigation layer** `src/world/nav.hpp`: `NavGrid` - a walkability grid baked from the
  same collision truth the player uses, with 8-neighbour A* (no corner cutting), path
  smoothing and nearest-walkable lookup. Settlement-agnostic by design.
- **Semantic buildings**: authored props carry a `BuildingRole` (pavilion, academy, shrine,
  inn, tavern, tea house, market stall, well, altar, guard tower, home); the game registers
  33 of them into a village registry with resolved door positions.
- **Village clock and daily schedules**: `dayClock_` (20 real seconds per in-game hour,
  Night/Dawn/Day/Dusk phases) drives every villager's destination - trades by day, market
  at dawn, tavern at dusk, home at night (villagers indoors are not drawn).
- **Villager occupations**: farmers (well), guards (towers), students (academy), elders
  (pavilion), peddlers (market stalls), plus the trading merchant with a stall, home and
  schedule.
- **Shared collision ownership**: `propBlocks`/`blockedCircle` moved from the game layer to
  the world layer, so gameplay and navigation always agree.
- HUD clock line (`Day 1 · 07:20 Dawn`) in the coordinate panel.
- Six new smoke checks (55 total): semantic buildings, night -> home, day -> trades,
  navigation solid/open, and a field-to-market path.

### Fixed
- Six compiler warnings in `world_render.cpp` (unused variables and an unused helper) -
  the build is warning-clean again.

## 2026-12-22 - session 4 (close-up camera, rotation, coordinates)

### Added
- **Smooth view rotation**: `IsoCamera` now carries a damped `yaw`; projection, picking
  (`groundAt`) and screen-relative movement (`screenDirToWorld`) all rotate with it. `Z`/`X`
  turns the view; middle-drag also rotates in Locked view (in RTS it still pans).
- **Close-up zoom**: Locked zoom range extended 1.6 -> 4.4 (RTS 1.35 -> 2.6), with
  multiplicative wheel steps and a look-ahead that stays constant in pixels.
- **Coordinate readout** in the HUD: player position, cursor ground position, zoom and yaw -
  for dictating exact placements.
- **Adaptive tessellation** in the `Painter` primitives: circles/ellipses/rings/arcs gain
  segments with their on-screen radius, so vector detail stays smooth when zoomed in.
- `closeup` verification capture; smoke checks for rotation and close-up zoom (**49** total).

### Changed
- Help manual, title primer, HUD keycaps and camera toasts document rotation and the new
  guard scheme.

## 2026-12-22 - session 3 (combat depth, village revival, people)

### Added
- **Guard / parry / guard break** (hold RMB in Locked view): blocks frontal hits for 12%
  chip damage and stamina cost, a guard raised within 0.16 s parries (no damage, attacker
  staggered), and a hit the stamina cannot absorb breaks the guard for 0.85 s. Guard slows
  movement and lowers stamina regeneration; it has its own crescent visual and red
  guard-break state.
- **Attack stamina cost**: each sabre swing spends 9 stamina; exhausted swings cut for 60%.
- **Gu Yue Village expansion** (canon-informed from the sagaofgu/Fandom pages): clan
  pavilion, ancestor shrine, academy + hostel, watchtowers, market square with six stalls
  and a well, three taverns, an inn, and a ring of bamboo houses; new `Stall` and `Well`
  prop kinds; market plaza, streets and a ring around the well on the ground layer;
  village radius 25 -> 38.
- **Village population**: 21 wandering villagers in five roles (farmer, guard, merchant,
  student, elder), drawn as parameterised puppets; deterministic wandering on an anchor
  graph with soft separation. A merchant by the market stalls sells a spirit draught
  (45 HP + full stamina) for one Primeval Stone.
- New `market` verification capture (10 captures total).

### Changed
- Enemies are now genuinely lethal: Bloodfang Hound damage 12 -> 16 (recover 0.80 -> 0.74),
  rogue Gu Master 18 -> 26.
- RMB no longer casts Moonlight Gu (that is `Q`); it is the guard. Help, title primer, HUD
  keycaps and toasts updated.
- Darker art direction: terrain pigments deepened, flagstones and plaster dimmed, water
  darkened.
- Smoke test now 47 checks (guard, parry, guard break, villagers, merchant trade).

## 2026-12-22 - session 2 (fork: rendering diagnosis, sharpness, docs)

### Fixed
- **Terrain was invisible.** Root cause: raylib 6.2's `rlglInit` enables back-face culling,
  and the procedural quads fed to the `Painter` have mixed winding, so many valid shapes were
  silently culled (terrain tiles, some props). `Painter::begin/end` now disables culling for
  the pass and restores it afterwards.
- **Texture sampling in the `Painter`.** Raw `rlgl` triangles with texture 0 render nothing in
  raylib 6.2 because the default 2D shader multiplies vertex colour by the sampled texel. The
  `Painter` now binds raylib's shapes texture and emits the UV of its opaque white texel, which
  is exactly what `DrawRectangle`/`DrawPoly` do internally.
- **Fonts.** `LoadFontEx(..., nullptr, 0)` only loads the default 95-glyph ASCII set, so the
  middle dot `·` rendered as `?`, and heavy minification of the 96px/48px atlases made small
  labels mushy. Fonts now load an explicit glyph set (ASCII + Latin-1 + general punctuation),
  with mipmaps and trilinear filtering; base sizes are 72px (display) and 40px (body/semi/
  italic).
- **Pause overlay.** The "Pause menu · the world is frozen while you decide" hint was drawn
  underneath the QUIT GAME button; moved below the button row.
- **Missing `glfw3.dll` at launch.** raylib 6.x is GLFW-based; CMake copied four runtime DLLs
  next to the exe but not `glfw3.dll`, so double-clicking `reverend_engine.exe` failed with
  "glfw3.dll was not found". It is copied now, and the exe was verified to run outside the
  MSYS2 shell (with a minimal `PATH`).
- Capture mode: flush the raylib render batch (`rlDrawRenderBatchActive()`) before reading the
  screen, otherwise pending geometry was missing from saved PNGs.

### Added
- `FLAG_WINDOW_HIGHDPI`: on scaled displays the framebuffer renders at physical pixel density
  (crisper text and vector edges) while layout and mouse input stay in logical coordinates.
- Two determinism checks in the smoke test: same seed reproduces identical world tiles and
  props, and a different seed produces a different world (39 checks total now).
- `README.md`, `HANDOVER.md`, `CHANGELOG.md`, `docs/DESIGN.md`, and `reference/WorldResearch`
  (durable copy of the canon research package).

### Verified
- Clean build with `-Wall -Wextra -Wpedantic` (zero warnings).
- `build.bat smoke`: 37 passed, 0 failed.
- `build.bat capture`: 9/9 screenshots saved and visually reviewed (title, gameplay locked,
  gameplay RTS, combat, altar ready, help, pause, victory, defeat).

## 2026-12-22 - session 1 (initial engine build)

### Added
- CMake + Ninja project for C++17 / raylib 6.2 / MSYS2 ucrt64, `build.bat` wrapper
  (`run | smoke | capture | clean`), warning-clean compile flags.
- `core/`: double-precision math helpers, "Vector Manim" palette (`theme.hpp`), batched
  triangle `Painter` on `rlgl`, isometric camera with floating origin and dual
  locked/RTS behaviour, procedural PCM audio + SFX.
- `world/`: infinite deterministic chunk world (value-noise terrain, per-chunk props,
  spawned pickups/enemies), chunk streaming bubble, prop and ground renderers (trees,
  bamboo, rocks, lanterns, training posts, houses/halls/towers, pavilion ruins, Spirit Gu
  Altar), Gu Yue Village authored set on Qing Mao Mountain.
- `game/`: Fang Yuan simulation (movement, sabre slash, Moonlight Gu Bézier projectile,
  dodge roll, stamina/essence, enemies: Bloodfang Hound and rogue Gu Master), Primeval Stone
  pickups, Spirit Gu Altar offering, victory/defeat, pause/help, HUD, minimap, title and end
  screens, all overlays authored at 1280x720 and scaled by `uiScale`.
- `main.cpp`: fixed-step 60Hz loop with edge-triggered input, CLI (`--smoke`, `--capture`,
  `--help`), deterministic smoke script and capture script.
- Fonts (Cinzel + Spectral, SIL OFL) under `assets/fonts/`.
