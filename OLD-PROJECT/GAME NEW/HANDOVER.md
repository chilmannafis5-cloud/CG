# Engineering Handover

## 1. Project Overview

This repository is the movement, camera, character, and gameplay-context
foundation for a long-term wuxia action RPG. It is not a content-complete game.
It now includes a permanent Character Laboratory alongside the traversal
sandbox and a modular gameplay UI, proving that the character controller,
collision queries, third-person camera, procedural character
builder/presentation, gameplay context data layer, development tooling, and
fixed-step loop can coexist with strict ownership boundaries.

Complete and considered stable for this milestone:

- Fixed 120 Hz character simulation with render interpolation.
- Camera-relative movement intent, ground/air acceleration, sprint, jump,
  coyote time, jump buffering, directional dodge, step-up, platform landing, and
  stair-descent snapping.
- Third-person free-look orbit camera with cursor lock, configurable toggle,
  framing offsets, pitch limits, zoom, follow lag, and collision push-in.
- Static AABB collision world with cylinder overlap, ground probes, vertical
  movement resolution, and swept-sphere ray queries.
- Procedural wuxia character built from reusable generated meshes with smooth
  vertex shading and mathematical idle, walk, sprint, turn, air, dodge, landing,
  combat, impact, balance, and secondary-motion layers.
- A layered combat presentation framework with presentation-only combat intent,
  guard, impact, stagger, momentum, and recovery language.
- A development-only combat preview event source that feeds the same
  presentation interface future combat systems will use.
- Atmospheric courtyard rendering with a desaturated dawn palette and
  distance-based exponential mist.
- A permanent Character Laboratory executable for state previews, turntable
  inspection, hierarchy/joint/axis visualization, balance markers, and motion
  channel readouts, plus a page-based developer inspector
  (mesh/skeleton/animation/performance/validation diagnostics, live property
  editing), session recording, and diagnostic report export.
- A connected-trunk solver that keeps pelvis, spine, rib cage, neck, and head
  in one kinetic chain with documented joint limits, gaze stabilization, and
  upper-body feedback into the torso.
- A documented biomechanics measurement framework (13 metrics with explicit
  frames, units, and tolerances), a Validation page, baseline regression, and
  an unattended `--auto-validate` mode that runs hidden and exits with a code.
- A reusable `CharacterBuilder` driven by structured `CharacterDefinition`
  proportions and mesh-quality settings.
- A gameplay context layer with character, attribute, cultivation, and talent
  data definitions plus a session-level character owner.
- A modular panel UI framework with fifteen gameplay panels, a scrollable
  character sheet, and a developer inspector overlay.
- An engine-level world object model with typed metadata, a stable-id registry,
  a broad-phase spatial index, AABB object collision, and a deterministic
  interaction layer (carry, push, use, containers, ownership) with target
  selection and prompts.
- An engine-level agent foundation: a fixed-capacity agent registry with
  sensory configuration, team tags, and a per-agent bounded memory, plus
  deterministic perception queries - visibility (range, field of view, line of
  sight through static collision) and audibility (radius x loudness from
  interaction events) - and a documented perception/memory measurement
  framework with a Perception laboratory page and hidden automation.
- Unattended automation gates: baseline regression, framebuffer visual diffing,
  and median-CPU performance checks in the laboratory, plus a hidden game
  front-end smoke mode.

Intentionally unfinished:

- Combat mechanics, enemies, lock-on, inventory transactions, quests, NPC AI,
  interaction, networking, save/load, scripting, audio, menus, and gamepad
  support.
- Gameplay systems that populate or mutate the context (cultivation rules,
  talent effects, combat outcomes, equipment changes, faction logic).
- Save/load for context data, UI keyboard navigation (the sheet sidebar now
  steps with Up/Down; text entry and full focus traversal are still open), and
  localization.
- A skeletal animation pipeline, imported art, textures, or dynamic lights.
- An interactive in-lab parameter editor; body definitions are currently edited
  through C++ configuration and rebuilt.
- Automated unit tests and CI (the automation gates are scenario-based
  regression checks, not a unit-test framework).

The code is deliberately organized so those systems can be added without
rewriting the movement controller.

## 2. Build Instructions

### Verified toolchain

- OS/toolchain distribution: MSYS2 UCRT64
- Compiler: GCC 16.2.0 (`C:\msys64\ucrt64\bin\g++.exe`)
- Build system: CMake 4.5.2
- Generator: Ninja 1.13.2
- Graphics library: raylib 6.2.0
- Language standard: C++17 (`CMAKE_CXX_EXTENSIONS OFF`)
- Warning flags: `-Wall -Wextra -Wpedantic`
- MinGW link flags: `-static-libgcc -static-libstdc++ -static`

### Required packages

At minimum: the MSYS2 UCRT64 `gcc`, `cmake`, `ninja`, and `raylib` packages,
plus `pkg-config` for the fallback discovery path. raylib's CMake package target
is preferred; `raylib.pc` is used if the package target is unavailable.

### PowerShell build commands

```powershell
# MSYS2 is required for the build tools, not for running the finished game.
$env:PATH = "C:\msys64\ucrt64\bin;$env:PATH"
cd "C:\Users\HP\Desktop\GAME NEW"

cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
.\build\wuxia_traversal.exe   # game
.\build\character_lab.exe     # Character Laboratory
```

### MSYS2 UCRT64 shell build commands

```bash
cd "/c/Users/HP/Desktop/GAME NEW"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
./build/wuxia_traversal.exe   # game
./build/character_lab.exe     # Character Laboratory
```

### Standalone Windows runtime

The MinGW link flags embed the GCC unwinder, C++ standard library, and
winpthread runtime in `wuxia_traversal.exe`. The remaining dynamically linked
runtime DLLs (`libraylib.dll` and its `glfw3.dll` dependency) are copied next to
the executable by a POST_BUILD step from `WUXIA_MSYS2_UCRT64_BIN`, which defaults
to `C:/msys64/ucrt64/bin`.

Double-clicking `build/wuxia_traversal.exe` or `build/character_lab.exe`
therefore works without adding MSYS2 to the system PATH. The staged DLLs are
part of the runtime package; this is a self-contained folder, not a single-file
executable.

### Build directory layout

- `build/CMakeCache.txt`, `build/build.ninja`, `build/CMakeFiles/` - generated
  build metadata.
- `build/compile_commands.json` - exported for tooling.
- `build/libenggine.a` - engine core static library.
- `build/libenggine_tools.a` - engineering tools static library (laboratory,
  diagnostics, combat sandbox).
- `build/libwuxia_game.a` - project-specific game content library.
- `build/wuxia_traversal.exe` - gameplay client with static GCC/C++ runtime.
- `build/character_lab.exe` - Character Laboratory client (engineering
  environment) with static GCC/C++ runtime.
- `build/libraylib.dll` - staged raylib runtime.
- `build/glfw3.dll` - staged raylib window/input dependency.
- No `libstdc++-6.dll`, `libgcc_s_seh-1.dll`, or `libwinpthread-1.dll` is required
  by either executable; that dependency closure was eliminated by the static
  link flags.

A clean rebuild emitted no compiler warnings. Both front ends launched from
`build/` with no MSYS2 entries in PATH and shut down normally.

## 3. Architecture Overview

### ENGGINE platform layers

The engine is ENGGINE; the wuxia game is a client of it. The build expresses
three reusable layers plus two thin clients:

| Layer | Target | Contains |
| --- | --- | --- |
| Engine core | `enggine` | Math, collision, player/camera, procedural character systems, rendering, UI framework. |
| Engineering tools | `enggine_tools` | Character Laboratory UI and preview, biomechanics metrics, combat sandbox, debug layers, frame profiler, session recorder, orbit camera, property inspector. |
| Game content | `wuxia_game` | Wuxia domain contexts, gameplay panels and sheet UI, traversal courtyard, combat preview. |
| Game client | `wuxia_traversal` | `src/main.cpp` only: assembles a running game from the layers. |
| Engineering client | `character_lab` | `src/CharacterLabMain.cpp` only: hosts the Character Laboratory. |

Rules:

- Engineering functionality belongs to `enggine` or `enggine_tools`, never to
  the game client. The game demonstrates the engine rather than containing it.
- Project-specific content stays in `wuxia_game`; engine libraries must not
  include game headers.
- New tools link `enggine_tools` and are thin clients, following the
  `character_lab` pattern.
- A full physical directory split (`enggine/` versus `games/wuxia/`), a
  standalone ENGGINE editor, and asset-pipeline extraction are long-term
  objectives in `ENGINE_TASKS.md`. They are introduced incrementally when a
  milestone needs them, not as separate detours.

### Ownership summary

| Owner | Owns | Reads | Exposes | Must never modify |
| --- | --- | --- | --- | --- |
| `Player` | `PlayerConfig` copy, simulation state, previous kinematic sample | `PlayerIntent`, `CollisionWorld` | `PlayerRenderSnapshot`, const config | Camera, animation, renderer, collision storage |
| `CameraRig` | `CameraConfig` copy, `Camera3D`, smoothing and spring-arm state | Camera input, player snapshot, `CollisionWorld` | `Camera3D`, yaw, pitch, reset | Player state, collision storage, animation |
| `TraversalEnvironment` | Layout config, `CollisionWorld`, visual descriptors | Nothing at runtime | Const collision world, config, spawn, visual data | Player, camera, renderer state |
| `CharacterPresentation` | `CharacterPresentationConfig` copy, locomotion/combat animation state, impact spring, private `Resources` (procedural meshes/material) | Player snapshot, `CombatPresentationInput`, collision world for shadow grounding | Update/draw/reset operations | Player state, camera, collision storage |
| `CombatPreviewController` | Preview key config, guard toggle, transient action timer, selected impact direction | raylib keyboard, facing yaw | `CombatPresentationInput`, guard state, config | Gameplay state, player, camera, collision |
| `CharacterBuilder` | `CharacterDefinition` copy, generated rig layout | Body proportions and mesh-quality settings | Const layout, CPU meshes | GPU resource lifetime, animation state, gameplay |
| `character_lab` front end | Lab composition: presentation, preview driver, orbit camera, UI toggles, pause, screenshot capture | raylib input, debug frame | Development preview and overlays | Gameplay state, player simulation |
| `OrbitCamera` (lab) | Yaw/pitch/distance targets and damped values, pan offset, smoothed focus | Orbit/pan/zoom deltas, focus point | `Camera3D`, orbit readouts | Character or gameplay state |
| `LabPreviewDriver` (lab) | Preview timers, ramped speed, facing, jump timeline, synthesized pose | State selection, frame delta | `LabPose` (snapshot + combat input), phase label | Gameplay state, player simulation |
| `CharacterLabUi` (lab) | No persistent state | `LabUiModel`, `UiFonts` | Page-based inspector panels, layer rail, help, gizmo, report export | Character, camera, or gameplay state |
| `DebugLayerRegistry` (lab tool) | Layer definitions and enabled flags | Shortcut keys, UI clicks | Enabled state, enumerable layer list | Character, camera, or gameplay state |
| `FrameProfiler` (lab tool) | Per-frame and smoothed CPU section times | Scope timings, mesh build time | `FrameProfile` readout | Rendering or character state |
| `PropertyInspector` (lab tool) | Registered property descriptors that point at values owned elsewhere | Selection/adjust input | Selection, typed values, defaults | The systems that own the edited values |
| `LabSessionRecorder` (lab tool) | Recorded `LabPose` frames and deltas, playback cursor, status text | Poses from the preview driver | Playback poses, duration, progress, status | Gameplay state, camera, presentation |
| `BiomechanicsMetricsSampler` (lab tool) | Metric histories, previous-frame transforms, baseline values | `CharacterDebugFrame`, snapshot, frame delta | Documented metric values/statuses, trunk breakdown, baseline deltas | Character, camera, gameplay |
| `RotationMath` | No state | Euler angles, quaternions, matrices | Documented frame conversions | Anything outside its inputs |
| `AutomationRun` (lab front end) | CLI options, scenario cursor, frame counter, results | Scripted scenario schedule | Reports, screenshots, baselines, exit code | Interactive state when inactive |
| `WorldRegistry` (ENGGINE core) | Fixed-capacity world objects, monotonic id source | Object creation and lookup requests | Stable-id lookup, const access | Rendering, input, gameplay |
| `InteractionSystem` (ENGGINE core) | Bounded event log | Interaction requests, `WorldRegistry`, `Interactor` | Deterministic results with failure taxonomy | Object fields outside the documented request semantics |
| `WorldSandbox` (ENGGINE tools) | Fixtures, script, step results | Interaction API | Script report, 3D fixture drawing | Character, camera, gameplay |
| `AgentRegistry` (ENGGINE core) | Agent records (transform, senses, team, memory), monotonic ids | Sensor and memory configuration | Stable-id lookup, const access | Rendering, input, camera, gameplay |
| `AgentMemory` (ENGGINE core) | Bounded entries, decay/eviction/forgetting counters | Perception observations, fixed-step delta | Entries, mean confidence, counters | Agent senses, world state |
| `PerceptionSystem` (ENGGINE core free functions) | No persistent state | `Agent`, `WorldRegistry`, `CollisionWorld`, sound events | `PerceptionResult`, step statistics | World objects, agents, memory policy |
| `PerceptionMetricsSampler` (lab tool) | Metric histories and statuses | Perception step statistics | Documented metric values/statuses | Agents, sandbox, gameplay |
| `PerceptionSandbox` (ENGGINE tools) | Scenario fixtures, script, report, last step output | Agent/perception API | Script report, 3D visualization | Character, camera, gameplay |
| `GameplayContext` | Registered `CharacterContext` values, player-character id | Character data through const access | Context lookup, player context | Rendering, input, UI layout |
| `CharacterContext` (data aggregate) | Character-scoped domain data | Gameplay-system writes | Const reference to every consumer | Rendering, input, camera, UI |
| `GameplayUi` | UI config, theme, panel registry, active panel, visibility, scroll offsets | `GameplayUiView`, `UiInputState` | Sheet/overlay drawing, input-capture policy | Gameplay context, player snapshot, combat input, presentation state |
| `GameplayPanelRegistry` / panels | Panel descriptors only | `GameplayUiView` | Read-only panel rendering | Any gameplay or presentation state |
| `UiFonts` | Loaded raylib font atlases at the interface text sizes | Text and size requests | `Font` per size | Anything outside its lifetime |
| `UiCanvas` | Per-draw cursor, scroll, and clip state | Theme, fonts, bounds, text | Drawing helpers | Anything outside its draw call |
| `SceneRenderer` | Shaded cube mesh, render material | Environment visual data, `Camera3D` | Background/world/atmosphere drawing | Gameplay state, environment data |
| `MathSmoothing` | No persistent game state; `FixedTimestep` owns only its accumulator | Numeric inputs | Pure helpers, safe normalization, fixed-step clock | Anything outside its own value state |
| `Biomechanics` | No persistent state | `BodyMechanicsInput`, `LocomotionBiomechanicsConfig` | Immutable `BodyMechanicsState`, `MotionChannels` | Character pose, player state, camera, collision |
| `main` | All subsystem instances, input edge buffers, cursor-lock state, fixed-step clock | raylib input, camera yaw for intent interpretation | Program entry point | Subsystem internals other than through public APIs |

### MathSmoothing

Responsibility: reusable, frame-rate-independent scalar, angle, and vector
math; interpolation; damped smoothing; bounded fixed-timestep accumulation.

It owns no gameplay data. `FixedTimestep` owns an accumulator, fixed delta,
maximum catch-up policy, and step count. It exposes pure functions plus a small
clock object. `SafeNormalize` is the shared guard for finite, non-zero direction
vectors. It must remain generic and must never include player, camera, or
environment headers.

### CharacterBuilder

Responsibility: single source of truth for procedural humanoid layout and mesh
recipes.

It owns a `CharacterDefinition` copy and a generated `CharacterRigLayout`. It
reads structured proportions and mesh-quality settings. It exposes const layout
access plus CPU mesh generation for each mesh slot.

`CharacterRigLayout` is the reusable articulated body graph:

- Every `PartDefinition` carries a parent, optional mesh slot, local transform,
  dimensions through mesh scale, color role, and `BodySegmentRole` metadata.
- `BodySegmentRole` classifies segments as Root, Pelvis, Torso, Head, Arm, Hand,
  Leg, Foot, Garment, or Accessory.
- Attachment points provide stable graph anchors for both hands, head, back, and
  hips. Future weapons, equipment, hair, cloth, or IK targets consume these
  anchors rather than searching for mesh names.
- Future systems should consume the graph through const layout access.

It must never own GPU resource lifetime, animation state, gameplay state,
camera state, or collision state. `CharacterPresentation::Resources` owns the
builder and uploads its CPU meshes into presentation-owned GPU resources.

`CharacterDefinition` separates body proportions from topology quality:

- `BodyProportions` - head, neck, shoulder, chest, waist, pelvis, arm, leg,
  hand, foot, joint, and thickness scales.
- `MeshQuality` - limb, torso, cloth, boot, and shadow segments plus sphere
  rings/slices.

Future editor parameters belong in `CharacterDefinition` or a successor
definition structure, not in rendering code.

### Player

Responsibility: deterministic character movement simulation and collision
policy that affects feel.

It owns a `PlayerConfig` copy, all simulation state (position, velocity, facing,
grounded/coyote/buffer/dodge timers, dodge direction), and one previous
kinematic sample for render interpolation. It reads `PlayerIntent` and a const
`CollisionWorld`. It exposes a by-value `PlayerRenderSnapshot` and const config.

It must never read camera state, animation state, input devices, or rendering
state. Camera-relative input conversion happens outside the player.

### Biomechanics

Responsibility: reusable mechanical analysis for character presentation.

It owns no persistent state. It reads an immutable `BodyMechanicsInput`
(local velocity/acceleration, gait phase/wave, stride, sprint, slow, air,
landing, turn, breathing) and a `LocomotionBiomechanicsConfig`. It returns an
immutable `BodyMechanicsState` containing support/swing distribution, weight
shift, vertical load, center-of-mass signals, propulsion, braking,
anticipation, follow-through, recovery, torso twist and motion channels.

The internal solver stages are:

1. Support distribution.
2. Balance.
3. Momentum.
4. Propulsion/braking.
5. Anticipation, follow-through and recovery.
6. Motion-channel assembly.

`BiomechanicsFilter` is a separate temporal-coherence stage. It owns its own
filtered state (held by `CharacterPresentation`), smooths the immutable analysis
outputs with configurable response rates, and returns a new immutable
`BodyMechanicsState`. It never mutates the raw analysis or another subsystem.

`MotionChannels` provides Locomotion, Balance, Momentum, Recovery, Breathing
and Look. They are normalized signals, not poses.

It must never modify the character pose, player state, camera, or collision.
Future combat, weapon, cultivation, and hit-reaction solvers can consume the
same state without replacing the locomotion pipeline.

### CameraRig

Responsibility: third-person free-look orbit and spring-arm presentation.

It owns a `CameraConfig` copy, a `Camera3D`, desired/current yaw and pitch,
desired/current zoom distance, collision distance, and a smoothed pivot. It
reads `CameraInput`, an immutable player snapshot, and const collision geometry.
It exposes the camera view plus yaw and pitch for the input adapter and a reset
entry point for respawn.

Free-look consumes mouse delta continuously while `main` holds the cursor lock.
`CameraConfig` owns the cursor policy, pivot offset, shoulder offset, look-ahead
framing, distance limits, pitch limits, sensitivity, smoothing, and collision
settings. The live cursor-lock boolean is owned by `main`, not by the camera.

It must never write player position, velocity, facing, or any collision box.
It is presentation-only even though its yaw is sampled by the input adapter to
interpret camera-relative movement.

### TraversalEnvironment

Responsibility: own the static traversal test space.

It owns a `TraversalEnvironmentConfig` copy, a `CollisionWorld`, and a
fixed-capacity array of `VisualBox` descriptors. It reads nothing during the
main loop. It exposes const access to collision, config, spawn, and visuals.

It must never own player or camera state, and it must not contain update logic
that depends on either.

### CharacterPresentation

Responsibility: procedural character animation and drawing.

It owns a `CharacterPresentationConfig` copy, presentation smoothing values
(gait phase, locomotion/sprint/slow/air/dodge/landing/turn blends), combat intent
weights, guard pressure/broken blends, a damped impact spring, velocity history,
smoothed acceleration, a `CharacterDebugFrame`, and a private `Resources`
implementation that owns the `CharacterBuilder`, uploaded character meshes, and
material. `Resources` is held by `unique_ptr` and destroyed before
`CloseWindow()` through normal scope exit.

The character hierarchy is a topologically ordered layout of 54 parts generated
by `CharacterBuilder`. Each part owns a parent index, an optional shared mesh
slot, local translation/rotation, mesh scale, and color role. Joint transforms
are composed parent-first; mesh scale is applied only to the drawn mesh so it
never distorts child joints. This is a rigid-part transform hierarchy, not a
skeletal skinning system.

The visible body is a procedural reference mannequin: head, neck, chest with a
rib-cage profile and paired pectoral volumes over a recessed sternum groove,
abdomen overlapping both chest and pelvis for a continuous waist, pelvis,
deltoid shoulder caps, left/right upper arms, forearms, hands, thighs, shins,
feet, and readable elbow/knee/ankle joint caps. The shoulders bridge the torso
and the upper arm through the deltoid slot, the collar forms a clavicle yoke,
and limbs use a capsule-like loft with small end caps.
Proportions live in `BodyProportions`. Broad shoulders, a tapered waist,
defined hips, long legs, and distinct boots establish the silhouette. Clothing
is deliberately minimal: a sash, wrist wraps, short hip layers and panels that
stop well above the knees. No long robe or cone-shaped lower body hides leg
articulation.

`ProceduralMeshBuilder` supplies reusable lofted tubes, ellipsoids, smooth
averaged normals, and baked vertex shading. Mesh resources are constructed once
and shared across parts. The update loop builds only fixed-size pose and matrix
arrays.

Presentation layers are applied in a fixed, explicit order: locomotion,
combat intent, additive breathing/idle, balance, momentum, impact, and secondary
cloth/hair motion. Each layer mutates only the local pose array. Combat intent
weights are damped rather than switched, so guard, attack, evade, recovery, and
stagger preserve inertial continuity.

The locomotion layer first calls `AnalyzeBodyMechanics` and then applies body
roles in causal order: pelvis, chest, head, shoulders, arms, legs, feet. Each
role reads earlier parent rotations where compensation is required. This keeps
the visible motion a consequence of support, weight transfer, momentum and
recovery rather than a selected locomotion pose.

Knee flexion uses an anatomically signed rotation (bending backward), shared by
locomotion, landing, guard, evade, stagger, and impact layers. The air blend
suppresses gait phase advance and arm/leg swing, so a jump does not continue a
running cycle or kick the feet forward. Lower-body clothing is intentionally
minimal so thigh, knee, shin, ankle, and boot articulation remain visible.

After all layers contribute, `ResolveTrunkChain` solves the trunk as one
kinetic chain (pelvis-spine-chest-neck-head): documented per-pair angular
limits are enforced in Local Joint Space with excess rotation redistributed
into the parent (child world orientation preserved exactly), the head's
pitch/roll is stabilized in Character Space against the final orientation, and
the shoulder girdle's rotation reacts back into the torso. Cross-segment
counter-rotations must not be reintroduced inside individual layers: the chain
solver is the single owner of that coherence.

It reads a player snapshot, an optional `CombatPresentationInput`, and const
collision geometry for the contact shadow. It exposes two `Update` overloads,
`Draw`, `Reset`, and a read-only `CharacterDebugFrame` accessor for the
Character Laboratory.

It must never feed animation values back into gameplay. If an animation is
missing or slow, movement must remain unchanged.

### CombatPreviewController

Responsibility: development-only presentation event source.

It owns a `CombatPreviewConfig`, a guard toggle, a transient action timer and
intent, and a selected impact direction. It reads raylib keyboard input and the
current facing yaw, then emits `CombatPresentationInput`. It exposes its input,
reset, guard state, and config.

It replaces a future combat system during iteration but enters the presentation
pipeline at exactly the same interface. It must never include or modify
`Player`, `CollisionWorld`, camera state, damage, stamina, or physics. Its key
bindings are isolated from production gameplay bindings and can be changed
through `CombatPreviewConfig`.

### SceneRenderer

Responsibility: draw the courtyard and screen-space atmosphere.

It owns a shaded cube mesh and material. It reads environment visual
descriptors and the camera. It owns no gameplay, player, or camera-controller
state. Its palette and fog functions are presentation policy.

### main.cpp

Responsibility: composition root and pipeline scheduling. It creates every
subsystem, samples raylib input, owns the live cursor-lock state, converts raw
input into world-space player intent using the current camera yaw, advances the
fixed-step simulation, takes a render snapshot, samples the presentation preview
event source, updates presentation, and draws. Cursor lock is toggled through
`CameraConfig::cursorToggleKey`; the camera never owns the cursor or the window.
Preview controls are sampled separately from gameplay intent and only feed
`CharacterPresentation`.

It must not become an alternate owner of player or camera internals. New
systems should be composed here through public interfaces.

### Character Laboratory

`src/CharacterLabMain.cpp` is the composition root of a separate development
front end linked against the same `wuxia_engine` library as the game. It is an
official engine tool and the permanent workspace for character technology.

The lab is split into focused lab-local modules:

- `OrbitCamera` (`src/OrbitCamera.hpp`) - damped orbit camera with LMB orbit,
  RMB pan, wheel zoom, focus smoothing, a floor-height guard, and six framed
  presets cycled with `V`.
- `LabPreviewDriver` (`src/CharacterLabPreview.hpp`) - owns preview timers,
  ramped speed, damped root rotation, the phased jump timeline, and looping
  combat events. It synthesizes `PlayerRenderSnapshot` and
  `CombatPresentationInput`; this is presentation-input synthesis, not
  gameplay.
- `DebugLayers` (`src/DebugLayers.hpp`) - reusable overlay layer registry with
  stable ids, labels, shortcut keys, and enabled flags. The rail, shortcuts,
  and debug drawing all read the same table.
- `FrameProfiler` (`src/FrameProfiler.hpp`) - CPU section timing through
  scoped timers, smoothed frame/FPS/mesh-build readouts, and a draw-call field
  that reports unavailable when the backend does not expose a count.
- `PropertyInspector` (`src/PropertyInspector.hpp`) - generic typed live-edit
  property list. It edits values owned by the front end (preview time scale,
  orbit speed, marker scale, hierarchy alpha) without owning them.
- `LabSessionRecorder` (`src/LabSessionRecorder.hpp`) - records synthesized
  poses with deltas, replays them, and saves/loads sessions for regression
  comparison.
- `BiomechanicsMetrics` (`src/BiomechanicsMetrics.hpp`) - documented metric
  framework sampled from the debug frame: histories, tolerance classification,
  baseline regression. It owns only measurement state.
- `CombatSandbox` (`src/CombatSandbox.hpp`) - engineering fixtures for combat
  stress: a reactive training dummy (tilt spring, tilt-following AABB), a
  practice staff attached to the right hand with a smoothed two-hand grip
  solve, deterministic scenario scripts, full-shape swept-capsule hit
  detection, an attack-phase preview override, and per-frame combat
  diagnostics. It is not a gameplay system.
- `PerceptionSandbox` (`src/PerceptionSandbox.hpp`) - engineering fixtures for
  sensing and memory: deterministic agent/world/occluder scenes,
  expectation-checked scripts (one command plus one fixed perception step per
  step), a pass/fail report, and 3D visualization of view cones, hearing
  rings, vision lines, and memory markers. It is not a gameplay system.
- `PerceptionMetrics` (`src/PerceptionMetrics.hpp`) - documented
  perception/memory metric framework on the same measurement contract as
  biomechanics: fixed-capacity histories, per-metric descriptors with frames,
  units, and thresholds, and status classification per step.
- `CharacterLabUi` (`src/CharacterLabUi.hpp`) - page-based developer inspector
  (Body, Motion, Skeleton, Animation, Performance, Properties, Session,
  Validation, Combat, World, Perception), layer rail, help bar, orientation
  gizmo, and the markdown report exporter. Pages scroll through the canvas
  offset.

`CharacterLabMain` owns the ground-only collision world, a
`CharacterPresentation`, the preview driver, camera, layer registry, tunables
and property inspector, session recorder, frame profiler, inspector page
selection, and screenshot capture. It reads `CharacterDebugFrame` after
drawing to render hierarchy lines, joint markers, key-joint axes, balance and
center-of-mass markers, a joint bounding box, and a facing arrow.

Debug output is a reusable layer, not ad-hoc code: adding an overlay means
adding a `DebugLayerId` entry and a draw hook. Diagnostics are read-only views
of `CharacterDebugFrame`; the profiler and property inspector never enter the
game target.

Automation mode: `character_lab.exe --auto-validate [outdir]
[--update-baseline]` runs every preview scenario with a fixed 60 Hz timestep in
a hidden window, exports a report and a pipeline-captured screenshot per
scenario, optionally updates the baseline file, and exits with a code (0 = no
failures, 1 = metric/regression/visual/performance failures, 2 = incomplete
export). `--auto-combat [outdir] [--update-baseline]` runs the five active
combat sandbox scenarios the same way, `--auto-world` runs the four world
scripts, and `--auto-perception` runs the four perception scenarios (one
script step per frame, framed from above so the whole sensing layout is in the
capture). All modes share three unattended gates: baseline regressions
(`recordings/baseline.biometrics`), framebuffer image diffs against
`recordings/visual/`, and median process-CPU frame time against
`recordings/baseline.performance`. `--update-baseline` rewrites all three.
None performs key injection or desktop capture, so they never steal focus.
This is the preferred validation path; the interactive window remains the
developer workspace.

The game front end has the same kind of hidden driver:
`wuxia_traversal.exe --auto-smoke [outdir]` runs the real simulation,
presentation, camera, and gameplay UI with scripted input at a fixed 60 Hz,
exercises the sheet's keyboard navigation, captures a pipeline frame, writes
`reports/game/smoke.md`, and exits with a code.

It must never instantiate `Player`, mutate gameplay state, or become a second
simulation. It is a permanent engineering workspace, not a shipping game mode.

### Stabilization invariants

These were established by the v0.9.0 bug-fixing verification pass:

- Each frame clears both color and depth exactly once before drawing. The
  studio backdrop is not a replacement for `ClearBackground`.
- The laboratory performs exactly one preview update and one presentation
  update per frame, inside a single pause gate. The camera and UI update
  outside that gate, so pause freezes the character but not the tool.
- The game front end samples the mouse wheel once and threads it through the
  input adapter; UI routing decides whether it reaches the camera.
- Layout is computed once per screen size and cached; repeated calls are
  idempotent.
- Every custom-drawn panel clips its content to its own bounds.
- Temporary diagnostics are removed after they serve their purpose. Permanent
  lab tools (wireframe, inspector, bounding box, screenshot capture) replace
  ad-hoc logging.

### Latest validation pass (v0.17.0)

The mandatory gates ran on a clean build (43 targets, zero warnings):

- `--auto-perception`: 4/4 scenarios exported, 0 failures, exit 0. All 30
  script steps match their expectations (Line Of Sight 5, Field Of View 3,
  Hearing 6, Memory 16). Regression, visual (no stored references yet), and
  performance gates: 0 failures.
- Determinism: two independent runs produced byte-identical
  `## Perception & Memory` report sections for all four scenarios.
- `--auto-validate`: 8/8 exported; only the documented Run foot-slip failure
  remains (13.16 m/s, no foot locking); gates 0. `--auto-combat`: 5/5, 0
  failures. `--auto-world`: 4/4, 65/65 steps. `wuxia_traversal --auto-smoke`:
  360 frames, 17.32 m, PASS.

The perception captures were inspected from the render pipeline: the agent
cone, hearing ring, green sensed lines, red occluded lines, and gold/blue
memory markers read correctly in the top-view framing.

### Validation pass (v0.16.0)

The mandatory gates ran on a clean build (39 targets, zero warnings):

- `--auto-validate`: 8/8 scenarios exported. Seven are clean; Run retains the
  documented foot-slip failure (13.16 m/s, no foot locking in the procedural
  gait) plus its joint-angular-speed and COM-acceleration warnings. Regression,
  visual-diff, and performance gates reported zero failures.
- `--auto-combat`: 5/5 exported, zero failures. Impact Recover now measures
  pelvis pitch 7.00 deg and weapon tip speed 10.88 m/s (previously 23.74 deg
  and 42.12 m/s, both FAIL). Guard Block and Parry engage the two-hand grip
  with 0.00 m grip error.
- `--auto-world`: 4/4 scenarios exported, zero failures; 65/65 script steps
  pass across Core Interactions (20), Multi-Actor Ownership (10), Containers
  (23), and Collision & Index (12).
- `wuxia_traversal --auto-smoke`: 360 hidden frames, 17.32 m displacement,
  6-step sheet keyboard walk, PASS (exit 0).
- Game front-end smoke test: launched the window once, rendered, moved with
  `W`, and exited cleanly on `Esc` (code 0).

The visual references and performance baseline are machine-specific
engineering data, refreshed only with `--update-baseline`.

### Earlier validation pass (v0.11.0)

The mandatory gates ran on a clean build (32/32 targets, zero warnings):

- Deterministic automation run (`--auto-validate`, hidden window, fixed 60 Hz,
  5.5 s settle per scenario): 8/8 scenarios exported, 7/8 with zero failing
  metrics. Trunk metrics stayed within tolerance in every scenario (max trunk
  joint angle 26.9 deg, bone length error 0.00 %, root vertical error 0.00).
  Run retains one failing metric: foot slip at 13.1 m/s, caused by the absence
  of foot locking in the procedural gait; joint angular speed (~1059 deg/s) and
  COM acceleration (~59 m/s2) warn there at sprint cadence.
- Visual validation: pipeline captures of every scenario were inspected;
  the trunk reads as one connected body, no joint separation or shearing was
  observed.
- Game front-end smoke test: launched, rendered the character and courtyard,
  moved with `W`, and exited cleanly on `Esc` (code 0).

Full per-check results are in `CHANGELOG.md` (v0.11.0). Earlier interactive
harness runs occasionally saw the lab window exit cleanly without a
reproducible trigger; automation mode, which avoids key injection, never
showed it.

Not re-verified in this pass: mouse-drag orbit/pan (verified in v0.9.0; the
same camera update path is exercised by presets and the turntable). GPU timing
and draw-call counts remain unavailable from raylib/rlgl. Performance
validation currently consists of the frame timings recorded in every
automation report; no automated frame-time budget gate exists yet.

### SERIUS reference evaluation

`C:\Users\HP\Desktop\SERIUS` was studied as a reference implementation and
source of ideas, not copied.

Adopted:
- Mesh-budget instrumentation (unique meshes, vertices, triangles) in the
  inspector.
- Wireframe inspection for the character.
- The studio layout spirit (preview catalog, inspector, help) and the
  orbit/pan/zoom input convention.

Evaluated and not adopted:
- Its ratio-of-height body model. GAME NEW already has a richer
  `CharacterDefinition` with independent proportion and mesh-quality controls;
  the lab exposes the existing definition instead.
- Its C++ foundation, which is largely placeholder code that cannot compile as
  written and defers verification to the engine team. GAME NEW's
  `CharacterBuilder`/`CharacterPresentation` remain canonical.
- Pose presets (T/A/default) require a bind-pose override in the presentation
  stack; deferred.
- Floor measurement markers beyond the grid are deferred; the grid, joint
  bounding box, and joint-span readout cover the immediate measurement need.

### World Object Framework

`WorldObject` (`src/WorldObject.hpp`) is ENGGINE's engine-level representation
of anything that exists in a world and can be interacted with. It carries a
transform (position, yaw, scale; yaw 0 faces -Z like the character), a local
collision box plus a world AABB helper (yaw ignored in v1, documented), owner
id, durability, material, interaction and activation state, capability tags,
a fixed-capacity typed metadata map (int, float, bool, string, object id) for
project extensions, and fixed-capacity container contents.

`WorldRegistry` owns up to 256 objects with monotonic ids and linear lookup:
stale ids resolve to null instead of a different object, removal is
swap-remove, and `At()` ordering is explicitly not a contract. There is no
heap allocation and no hash-map iteration order, so behavior is deterministic.
It also owns a sorted uniform-grid broad phase (`RebuildSpatialIndex`,
`QueryBounds`) for larger object counts. The index is a cache of positions at
the last rebuild; tools that move objects directly must rebuild it (the
interaction system does so automatically after each successful request).

`MoveObjectWithCollision` resolves object movement axis by axis against other
objects and an optional static `CollisionWorld`, and `ResolveObjectOverlaps`
separates overlapping pairs. Collision remains AABB-only.

It must never contain rendering, input, camera, or gameplay logic.

### Interaction Framework

`InteractionSystem` (`src/Interaction.hpp`) executes typed requests
(Inspect, Approach, Pick Up, Carry, Drop, Push, Use, Activate, Store, Retrieve,
Transfer) against a `WorldRegistry` and an `Interactor` (id, position, yaw,
reach, walk speed, carried id). Capabilities are expressed through object tags
rather than object kinds, so new object types work without changing the
interaction layer. Several interactors may exist; each request names the one
that acts (`WorldSandbox` drives two).

Documented rules: the reach gate applies except to Carry/Drop (held object)
and Approach (closes distance); locked objects refuse state-changing
interactions but allow Inspect; carried objects can be repositioned to the
carry anchor and dropped; pushes displace along the interactor's facing and
respect object/world collision; Use toggles and Activate sets activation;
broken objects refuse Use/Activate; Store moves the carried item into a
container (fixed capacity, owner becomes the container, state Stored) and
Retrieve reverses it; Transfer changes an object's owner id without moving it.
Every request produces an `InteractionResult` with success, an explicit
failure reason, measured deltas (position, activation, carry, container,
ownership, durability, blocked), and is appended to a bounded event log.

Targeting is engine-level too: `SelectInteractionTarget` picks the best object
in the aim cone, `AvailableInteractions` returns the currently valid action
mask, and `BuildInteractionPrompt` turns it into one prompt line. The
interactor is filled by the caller; the system never reads input, camera, or
gameplay state. It must remain reusable by any future game.

### Agent Foundation

`AgentRegistry` (`src/Agent.hpp`) is ENGGINE's engine-level representation of a
sensing, remembering actor - deliberately generic, with no AI decisions,
behavior, dialogue, or gameplay rules. It stores up to 16 `Agent` records in
fixed storage with monotonic never-reused ids, linear lookup, and swap-remove
(storage order is explicitly not a contract; ids are).

Each `Agent` owns:

- A transform: position and yaw (the character's -Z-forward convention).
- A `SensoryConfig`: sight range, full-cone field of view in radians, hearing
  radius, and eye height (the height of the sensing origin above the feet).
- A team/group tag. It is stored and exposed; perception does not filter by it
  yet, so agents cannot sense each other - object sensing is the validated
  scope.
- Its own `AgentMemory`.

It must never contain rendering, input, camera, or gameplay logic.
`AgentRegistry`/`AgentMemory` are deterministic fixed-storage containers: no
heap allocation, no hash-map iteration order, no pointer identity, and memory
ages advance by fixed simulation steps, never wall-clock time.

### Perception & Memory

`src/Perception.hpp` is the deterministic sensory layer on top of the world,
interaction, and collision foundations:

- **Visibility** tests each world object cheapest-first: range (3D distance
  from the eye to the object's world-bounds center), cone (absolute horizontal
  angle against half the field of view), then line of sight
  (`CollisionWorld::Raycast`; a hit closer than `distance - 0.02 m` occludes).
  Stored objects are not candidates.
- **Audibility** is radius x loudness: heard when the distance to the event is
  within `hearingRadius * loudness` (clamped 0..1). `CollectInteractionSounds`
  converts successful `InteractionSystem` log events into sound sources at
  the target object's position using a documented loudness per interaction
  type. Sound ignores walls and the field of view in this foundation.
- **Output** is a bounded, allocation-free `PerceptionResult` (32 entries):
  one entry per object per step (sight takes precedence over sound for the
  same object) with distance, absolute angle, channel, and strength, plus
  occluded/range/cone/dropped counters and the occluded ids used by the
  visualization.
- `StepAgentPerception` runs one fixed step over the registry in a fixed
  order per agent: memory decay and forgetting, one query, then one memory
  observation per sensed object. It fills a `PerceptionStepOutput` with the
  per-agent results and aggregated statistics.

`AgentMemory` is the per-agent bounded store (8 entries, fixed array kept in
observation order, compaction on removal). An entry holds the object id, last
seen/heard position, channel, confidence, age since the last observation (a
relative timestamp advanced by fixed steps), and an observation counter. Two
documented policies make it deterministic:

- **Decay/forgetting**: confidence falls by `decayPerSecond * dt`; entries at
  or below `forgetThreshold` are removed during `Advance` in storage order.
- **Eviction** (only when full and a new object is observed): lowest
  confidence, then largest age, then lowest object id.

Perception owns no decisions: a future NPC behavior layer consumes the same
result and memory. It must never mutate world objects, agent senses, or
presentation state.

### Perception Metrics & Sandbox

`PerceptionMetrics` (`src/PerceptionMetrics.hpp`, ENGGINE tools) complements
the biomechanics measurement framework with the same descriptor contract. Six
metrics - Visible Objects, Occluded Objects, Heard Events, Memory Entries,
Mean Confidence, Evictions - are documented with name, purpose, definition,
frame, unit, sampling and thresholds, stored in the same fixed-capacity ring
histories, and classified per step. Thresholds are capacity guards, not
behavior rules: scripted scenarios check behavior.

`PerceptionSandbox` (`src/PerceptionSandbox.hpp`, ENGGINE tools) is the
engineering fixture: deterministic scenes, expectation-checked scripts where
every step executes one command (Perceive, Interact, RemoveObject,
MoveObject, ClearObjects, SetYaw) followed by exactly one 1/60 s perception
step, and a 3D visualization of view cones, hearing rings, vision lines
(sensed vs occluded), and confidence-scaled memory markers. Expectations are
checked against the primary agent (index 0). Four scenarios cover line of
sight, field of view, hearing, and memory capacity/decay.

### Gameplay Context Layer

Responsibility: own the domain data that future RPG systems populate.

`GameplayContext` (`src/GameplayContext.hpp`) is the session-level owner. It
stores characters by stable id and tracks the locally controlled character. The
player character may not be removed. Adding a character with an existing id
returns the existing context rather than creating a duplicate. Character
storage uses stable-reference storage so adding another character does not
invalidate earlier references; callers still address characters by id.

`CharacterContext` (`src/CharacterContext.hpp`) is the character-scoped
aggregate. It owns:

- Identity: id, name, title, origin, profession, age, description.
- Attributes and vitals: `AttributeSet`, health/qi/stamina, mental state,
  stability, fatigue, injury.
- Cultivation: realm, stage, experience, breakthrough progress/chance, qi
  capacity and recovery, foundation quality, bottleneck, method, dantian,
  meridians.
- Talents: talent records, bloodlines, constitutions, affinity profile.
- Movement and combat context: motion state, speed, stance, guard, posture,
  poise, combo step.
- Equipment and inventory: slot array, weapon context, item entries, capacity,
  spirit stones.
- Relationships, faction membership, reputation, titles, achievements,
  conditions, status effects, traits, techniques, skills, journal, statistics.

The aggregate is pure data. It contains no rendering, input, camera, or UI
types. Gameplay systems will mutate it; UI and tooling receive const
references.

Attribute definitions are centralized in `AttributeContext.cpp`. Each attribute
has a stable enum value, display name, abbreviation, description, category, and
default value. `AttributeSet` stores base, additive, and multiplicative layers
so equipment, talents, and status effects can contribute without replacing the
base value.

The development fixture `SeedDevelopmentCharacter` fills one character with
representative values. It exists to exercise UI and tooling before gameplay
systems exist. It is not a gameplay system and must not be treated as one.

### Gameplay UI

Responsibility: present gameplay context and live debug state without owning
either.

The UI is split into three layers:

1. `UiFramework` - `UiTheme`, `UiFonts`, `UiInputState`, and `UiCanvas`. The
   canvas is a clipped top-down immediate-mode drawing helper. It owns only its
   draw cursor, scroll offset, and clip state. It never polls devices.
   `UiFonts` owns the platform system UI font atlases at the interface text
   sizes and must be constructed after `InitWindow` and destroyed before
   `CloseWindow`.
2. `GameplayPanels` - the panel vocabulary (`PanelId`, `PanelCategory`), panel
   descriptors, the registry, and the fifteen read-only panel renderers.
3. `GameplayUi` - the sheet window layout, sidebar hit testing, scrolling,
   visibility state, and the developer overlay.

`GameplayUiView` bundles a const `CharacterContext&` with optional pointers to
the current `PlayerRenderSnapshot`, `CombatPresentationInput`, and
`CharacterDebugFrame`. Panels can observe live presentation state for debugging
but cannot write back into any subsystem.

The built-in panels are Character, Status, Attributes, Cultivation, Talents,
Inventory, Equipment, Techniques, Skills, Journal, Relationships, Faction,
Statistics, Debug, and Developer Inspector. Categories are Overview,
Progression, Arsenal, World, and Diagnostics. Debug and Developer Inspector are
marked developer-only.

`GameplayUiConfig` owns the sheet toggle key (`Tab`), developer overlay key
(`F3`), initial visibility, preferred window size, and sidebar width. The sheet
releases the cursor and captures gameplay input while open; the overlay does not
capture gameplay input but routes the mouse wheel to its own scroll and
suppresses camera zoom while visible.

## 4. Simulation Pipeline

The implemented order is:

```text
raylib input
    |
    v
Input adapter (raw input + camera yaw -> world-space PlayerIntent)
    |
    v
Fixed-step Player::FixedUpdate
    - buffered intent and timers
    - movement policy / acceleration / dodge / jump
    - horizontal collision + step-up
    - vertical collision resolution
    - transform and grounded-state commit
    |
    v
PlayerRenderSnapshot (interpolated transform, immutable by value)
    |
    +--> CombatPreviewController::Sample (development event source)
    |        |
    |        v
    |    CombatPresentationInput (presentation-only intent/impact)
    |        |
    v        v
CharacterPresentation::Update
    - Biomechanics analysis: BodyMechanicsInput -> BodyMechanicsState
    - Temporal coherence filter: smoothed BodyMechanicsState
    - Segment roles: pelvis -> chest -> head -> shoulders -> arms -> legs -> feet
    - Combat/additive/balance/momentum/impact/secondary layers
    |
    v
CameraRig::Update (free-look, follow, collision spring arm)
    |
    v
Rendering (SceneRenderer world + CharacterPresentation draw)
    |
    v
Gameplay UI (character sheet / developer inspector)
    - reads const CharacterContext and live presentation snapshots
    - draws only; never writes gameplay state
```

Simulation stages: input edge accumulation, player intent, movement policy,
collision resolution, and player transform commit. These run at a fixed
`1/120` second and do not use render time or camera transforms.

Presentation stages: render interpolation, presentation event sampling,
biomechanics analysis, temporal mechanics filtering, segment-role synthesis,
layered procedural animation, free-look camera update, and drawing. They may use frame delta, capped at
`0.05f`, but their outputs never enter the player. The preview event source is
replaceable by future combat without changing the
`CombatPresentationInput` interface.

UI stages: sheet/overlay layout, sidebar hit testing, scroll application, and
panel drawing. They run after the world is drawn, read the immutable context
and the current presentation snapshots, and produce only draw calls plus an
input-capture policy. `main` alone decides whether gameplay input is suppressed
or the mouse wheel is routed to the UI.

The order exists so that presentation observes the newest simulated state, the
camera follows the interpolated character rather than a stale pose, and drawing
happens only after all views for the frame are ready. The input adapter is the
only place where camera orientation informs gameplay intent; this is an input
interpretation policy, not a dependency of the `Player` on the camera.

## 5. Data Flow

Producers:

- `main` produces `FrameInput`, buffered jump/dodge edges, live cursor-lock
  state, and world-space `PlayerIntent`.
- `Player` produces simulation state internally and `PlayerRenderSnapshot`
  externally.
- `CameraRig` produces the `Camera3D` view and yaw/pitch.
- `TraversalEnvironment` produces the collision world and visual descriptors at
  construction.
- `CharacterPresentation` produces only visual animation and draw calls from
  its private resource set.
- `CombatPreviewController` produces only `CombatPresentationInput` from
  developer keyboard input and facing yaw.
- `Biomechanics` produces an immutable `BodyMechanicsState` and
  `MotionChannels` from local motion signals.
- `GameplayContext` produces character contexts (currently seeded by a
  development fixture) and the player-character reference.
- `GameplayUi` produces only draw calls and the input-capture policy consumed by
  `main`.

Consumers:

- `Player` consumes `PlayerIntent` and const collision geometry.
- `CameraRig` consumes the player snapshot and const collision geometry.
- `CharacterPresentation` consumes the player snapshot, `CombatPresentationInput`,
  const collision geometry for shadow placement, and the biomechanics analysis
  it requests for locomotion synthesis.
- Segment-role functions consume `BodyMechanicsState`; later roles read earlier
  parent rotations for compensation.
- `SceneRenderer` consumes environment visuals and the camera.
- The input adapter consumes camera yaw to rotate movement axes into world space.
- `GameplayUi` consumes a const `CharacterContext`, the player snapshot,
  `CombatPresentationInput`, `CharacterDebugFrame`, and `UiInputState`.
- `main` consumes `GameplayUi::CapturesGameplayInput` and
  `GameplayUi::ConsumesMouseWheel` to route input between gameplay and UI.

Observers:

- `SceneRenderer` observes environment and camera but writes no simulation.
- `CharacterPresentation` observes the player snapshot and combat presentation
  input but cannot write either back.
- `CameraRig` observes the player snapshot but cannot write it.
- `CombatPreviewController` observes keyboard input and facing yaw but writes no
  gameplay state.
- `GameplayUi` observes gameplay context and live presentation state but writes
  neither; it owns only its own visibility, selection, and scroll state.

Immutable snapshots are passed by value (`PlayerRenderSnapshot`) or const
reference (`CollisionWorld`, `TraversalEnvironment`). There is no back-channel
from presentation to simulation.

## 6. Configuration

### PlayerConfig

Location: `src/Player.hpp`.

Groups:

- Body and collision: `radius`, `height`, `skinWidth`, `stepHeight`,
  `groundSnapDistance`.
- Locomotion: `walkSpeed`, `sprintSpeed`, `groundAcceleration`,
  `groundDeceleration`, `airAcceleration`, `airDeceleration`.
- Facing: `turnSharpness`, `dodgeTurnSharpness`.
- Jump/gravity: `gravity`, `riseGravityScale`, `fallGravityScale`, `jumpSpeed`,
  `jumpReleaseMultiplier`, `maxFallSpeed`, `coyoteTime`, `jumpBufferTime`.
- Dodge: `dodgeSpeed`, `dodgeEndSpeedScale`, `dodgeDuration`, `dodgeCooldown`,
  `allowAirDodge`.

These values control movement feel and must be tuned here, not embedded in
`Player.cpp`.

### CameraConfig

Location: `src/CameraRig.hpp`.

Groups:

- Projection: `fieldOfView`.
- Distance: `minDistance`, `maxDistance`, `defaultDistance`,
  `zoomSensitivity`, `zoomSharpness`.
- Orbit: `yawSensitivity`, `pitchSensitivity`, `minPitch`, `maxPitch`,
  `initialPitch`, `rotationSharpness`, `invertYaw`, `invertPitch`.
- Framing/follow: `followSharpness`, `pivotOffset`, `shoulderOffset`,
  `lookAhead`.
- Collision: `collisionEnabled`, `collisionRadius`, `collisionPadding`,
  `minimumCollisionDistance`, `collisionPushOutSharpness`.
- Cursor policy: `lockCursorByDefault`, `cursorToggleKey`.

These are presentation tuning values. They must not be read by `Player`.

### CharacterPresentationConfig

Location: `src/CharacterPresentation.hpp`.

It owns primary procedural-animation amplitudes and response rates grouped by:

- Blend and gait response: locomotion/sprint/air/dodge blend sharpness, gait
  radians per meter, sprint gait boost, turn response and reference speed.
- Idle: breathing rate/amplitude and sway.
- Body motion: pelvis bob/sway, torso lean/twist for walk, sprint, air, dodge,
  and landing.
- Arms and legs: swing amplitudes, elbow bend, knee lift, air tuck, landing
  bend, and ankle compensation.
- Cloth: skirt flare/sway, sash swing, and hair swing.
- Contact shadow: radius, opacity, and fade height.

It also contains three nested tuning structures:

- `CultivationMotionConfig` - posture intensity, breathing amplitude, garment
  responsiveness, stride exaggeration, sprint posture, landing recovery, dodge
  pose, idle motion, ready-stance shape, slow-movement style, and secondary
  garment flow.
- `CombatPresentationTuning` - combat intent/action smoothing, guard stance and
  bracing, impact absorption and spring parameters, attack phase thresholds and
  amplitudes, evade/recovery/stagger posture, momentum, balance, and secondary
  impact response.
- `LocomotionBiomechanicsConfig` (declared in `src/Biomechanics.hpp`) - support
  compression, swing clearance, pelvis drive, chest stabilization, head
  orientation, shoulder momentum, arm counterbalance, leg propulsion, foot
  planting, toe-off, heel strike, anticipation, follow-through, recovery,
  momentum/balance response, acceleration and velocity references, cadence
  scaling, idle weight shift, breathing transfer, and temporal response rates
  for support, mechanics, channels, and twist.

`CombatPresentationInput` is the presentation event contract. It carries intent,
guard strength, action phase/intensity, and impact direction, magnitude, guard
pressure, and guard-broken state. It contains no damage, stamina, hit result, or
gameplay authority.

### CharacterDefinition

Location: `src/CharacterDefinition.hpp`, consumed by `CharacterBuilder`.

It is the structured body source of truth:

- `BodyProportions` - head scale, neck length, shoulder width, chest
  width/depth, waist width, pelvis width, arm length/thickness, leg
  length/thickness, hand scale, foot scale, and joint scale.
- `MeshQuality` - radial segments for limbs, torso, cloth, boots, and shadows;
  sphere rings and slices.

`CharacterPresentationConfig::body` owns the active definition. Future editor
parameters belong here or in a successor definition structure. Exact defaults
live in the header.

### CombatPreviewConfig

Location: `src/CombatPreview.hpp`.

It owns the developer-only key map for guard, guard impact, guard break, guard
recovery, guard-to-evade, dodge, stagger, recovery, directional impact,
light/heavy impact, stagger impulse, balance loss, and overlay visibility. It
also owns preview impact magnitudes and transient action durations.

These bindings are intentionally separate from production gameplay input. They
never change player, collision, camera, stamina, damage, or physics state.

### Sensory and memory configuration

Locations: `src/Agent.hpp` (`SensoryConfig`, `MemoryConfig`), and the
per-scenario fixtures in `src/PerceptionSandbox.cpp`.

- `SensoryConfig` - `sightRange` (m), `fieldOfView` (full cone, radians),
  `hearingRadius` (m), `eyeHeight` (m, the sensing origin above the feet).
- `MemoryConfig` - `decayPerSecond` (confidence per second) and
  `forgetThreshold` (entries at or below it are removed). Values are clamped
  to their documented domain when set.
- Composition limits are compile-time: `kMaxAgents` (16), `kAgentMemoryCapacity`
  (8), `kMaxSensedObjects` (32), `kMaxSoundEventsPerStep` (8).

These are engine parameters. A game tunes them per agent; it must not change
the documented policies (decay by fixed step, weakest-first eviction).

### GameplayUiConfig

Location: `src/GameplayUi.hpp`.

It owns the sheet toggle key (`Tab`), developer overlay toggle key (`F3`),
initial visibility flags, preferred window size, and sidebar width. It controls
presentation and input routing only; no gameplay or simulation subsystem reads
it.

### OrbitCameraConfig

Location: `src/OrbitCamera.hpp`.

It owns the field of view, distance limits and default, pitch limits, orbit and
pan sensitivity, zoom sensitivity, damping sharpness values, initial focus
height, and the minimum camera height used as a floor guard. It is consumed only
by the Character Laboratory's `OrbitCamera`.

### LabPreviewConfig

Location: `src/CharacterLabPreview.hpp`.

It owns the walk and run preview speeds, acceleration/deceleration response,
turn amplitude and rates, idle sway, facing sharpness, the jump timeline
(anticipation, rise, apex, fall, landing, recovery, height), and the combat
cycling intervals. It shapes synthesized presentation input only; it never
drives gameplay.

### TraversalEnvironmentConfig

Location: `src/TraversalEnvironment.hpp`.

It controls courtyard extents, floor thickness and tile size, perimeter walls,
ramp lane and geometry, stair lane and geometry, terrace size, narrow-passage
dimensions, and spawn position/yaw. Layout changes should normally happen here
or in `TraversalEnvironment.cpp` construction helpers, never in `Player` or
`CameraRig`.

### Biomechanics metrics

Location: `src/BiomechanicsMetrics.hpp` / `.cpp` (laboratory target).

Measurement methodology: every metric is a deterministic function of one
rendered frame's `CharacterDebugFrame`, the `PlayerRenderSnapshot`, and the
measured frame delta. It never depends on camera orientation, viewport size, or
wall-clock time. Histories are fixed-capacity ring buffers (240 samples); the
per-frame path performs no allocation.

Documented frame conventions:

- World Space - global scene coordinates, y up, ground at y = 0.
- Character Space - the root world transform removed (facing yaw excluded).
- Local Joint Space - relative to the joint's parent.
- Model Space - procedural mesh space before part transforms.

Explicit conversions: `p_char = inverse(rootWorld) * p_world` and
`q_world = q_parentWorld * q_local` (raylib row-vector convention, see
`RotationMath.hpp`).

Every metric records name, purpose, definition, frame, unit, sampling,
expected range, warning threshold, and failure threshold in the descriptor
table in `BiomechanicsMetrics.cpp`. The implemented set:

| Metric | Frame | Unit | Definition |
| --- | --- | --- | --- |
| Pelvis Pitch / Yaw / Roll | Character Space | deg | Absolute Euler XYZ components of the pelvis world orientation relative to the root. |
| Max Trunk Joint Angle | Local Joint Space | deg | Maximum relative angle between adjacent trunk segments (pelvis-spine, spine-chest, chest-neck, neck-head). |
| Max Joint Angular Speed | Local Joint Space | deg/s | Maximum per-frame local rotation change over all joints divided by dt. |
| Max Frame Transform Delta | Local Joint Space | m | Maximum per-frame change of any joint's local translation. |
| Max Bone Length Error | World Space vs Model Space rest | % | Maximum relative error between posed and rest parent-child joint distances (the animated pelvis shift is excluded). |
| COM Lateral Offset | World Space | m | Horizontal distance between the presentation center of mass and the root origin. |
| COM Acceleration | World Space | m/s^2 | Smoothed magnitude of the second finite difference of the center of mass. |
| Foot Slip Speed | World Space | m/s | Maximum horizontal speed of a grounded foot carrying more than 0.55 support share. |
| Foot Penetration | World Space | m | `max(0, -min(bootY))`, a conservative lower bound on ground penetration. |
| Symmetry Error | Local Joint Space | deg | Mean left-right flexion difference of hip, knee, and shoulder pairs; only evaluated in grounded stance. |
| Root Vertical Error | World Space | m/s | Difference between the root's measured vertical speed and the reported snapshot velocity. |

Status classification is `ok`, `WARN`, or `FAIL` against the documented
thresholds. The diagnostic report includes instantaneous values, worst-case
over the retained window, thresholds, status, baseline deltas, and an explicit
warning list.

Baseline regression: `F10` stores the current metric values under the active
scenario name in `recordings/baseline.biometrics`; `F11` reloads it, and
switching preview state loads the matching scenario automatically. A metric is
flagged as regressed when it exceeds its baseline by more than a quarter of its
warning tolerance. Baselines are engineering comparisons, not gameplay data.

Known measurement limits: the COM is the presentation proxy derived from the
mechanics state, not a mass-integrated skeleton COM; foot penetration is a
lower bound because the boot joint is above the sole; and foot slip reports
the true lack of foot locking in the procedural gait rather than an IK error.


The exact authoritative default fields are in the headers. Primary character
motion tuning lives in `CharacterPresentationConfig`; fixed mesh proportions
and color roles live in the rig table in `CharacterPresentation.cpp`. None of
these are gameplay configuration.

## 7. Engineering Constraints

These are part of the engine contract:

- One owner per subsystem. No shared mutable ownership of gameplay state.
- No subsystem directly mutates another subsystem's internal state.
- Cross-subsystem communication uses const references or immutable snapshots.
- Gameplay is independent from rendering.
- Gameplay is independent from camera state. The input adapter may use camera
  yaw to interpret intent, but `Player` must not know about cameras.
- Gameplay is independent from animation.
- Camera is presentation-only.
- Procedural animation is presentation-only.
- Combat presentation is presentation-only. It may visualize intent and impact,
  but it must never determine hit detection, damage, guard outcome, stamina, or
  any combat result.
- The preview framework is an event source, not a gameplay system. Preview
  bindings and events must remain isolated from production input and simulation.
- Presentation layers are additive pose interpreters. A layer may not mutate
  another subsystem's state or write back into the player snapshot.
- Presentation stages exchange immutable data only: biomechanics analysis
  returns `BodyMechanicsState`, and segment roles consume it without mutating
  it.
- Biomechanics is a presentation analysis system. It may not change movement,
  collision, physics, camera behavior, or gameplay state.
- The renderer never owns gameplay state.
- Simulation is deterministic and fixed-step. Do not use render delta or frame
  count in player policy.
- Frame delta entering the loop or any presentation smoother is capped at
  `0.05f`. Do not remove that guard; it prevents catch-up spirals and unstable
  spring-arm behavior after a stall.
- Normalize directions only through `math::SafeNormalize` or an equivalent
  finite, non-zero length check.
- No heap allocations in the main update loop by authored runtime code.
  Persistent subsystems use fixed-size storage or construction-time resources.
- Collision policy that affects feel belongs to `Player`; generic geometric
  queries belong to `CollisionWorld`.
- Presentation caches must be replaceable without changing simulation.
- Presentation tuning belongs in `CameraConfig`, `CharacterPresentationConfig`,
  or dedicated future presentation config structures, not in gameplay headers.
- Procedural mesh generation and vertex shading are presentation utilities; they
  must not enter `Player` or `CollisionWorld`.
- `CharacterBuilder` is the single source of truth for humanoid layout and mesh
  recipes. Do not duplicate a second part table or body-generation path in the
  presentation layer.
- The Character Laboratory is a development front end. It must not instantiate
  gameplay simulation or become a second owner of player state.
- `CharacterDebugFrame` is a read-only engineering view. Debug overlays must not
  mutate presentation or gameplay state.
- Gameplay context is pure domain data. It must never include raylib rendering,
  input, camera, or UI types.
- UI panels are read-only views. They may not mutate `CharacterContext` or any
  subsystem state.
- Gameplay systems own context mutation; the UI owns presentation only.
- Each domain vocabulary has one authoritative definition table
  (`AttributeContext`, `CultivationContext`, `TalentContext`,
  `CharacterContext`). Panels must not duplicate labels or enum meanings.
- No heap allocation occurs while drawing gameplay UI. Word wrapping and text
  composition use fixed stack buffers.
- UI text draws through `UiFonts` and `UiCanvas`; panels must not hardcode a
  font or call raylib text drawing directly.
- `UiFonts` follows the raylib resource lifetime rule: construct after
  `InitWindow`, destroy before `CloseWindow`.
- The UI input-capture policy belongs to `main` and `GameplayUi`; `Player` must
  never know the UI exists.
- New panels register a `GameplayPanelDescriptor` instead of adding branches to
  `GameplayUi`.
- New features should extend interfaces or compose new owners rather than
  reaching into `Player` or `CameraRig` internals.

## 8. Extension Points

- **Gameplay systems on the context layer**: Cultivation, talents, combat,
  equipment, inventory, factions, and quests should become owners that mutate
  `CharacterContext` and publish immutable snapshots or events. They must not
  put rules in UI panels.
- **Save/load for context data**: Serialize `CharacterContext` with stable ids
  and a versioned schema. Rebuild UI from loaded data. Presentation caches are
  never saved.
- **Additional UI panels**: Implement a draw function taking
  `const GameplayUiView&` and `UiCanvas&`, then register a descriptor. No change
  to `GameplayUi` is required.
- **UI widgets and navigation**: Extend `UiCanvas` with tabs, text input,
  sliders, and focus; extend `UiInputState` for keyboard or gamepad. Panels
  remain read-only views.
- **Character editor**: Mount `GameplayUi` in the Character Laboratory or add
  editing widgets around `CharacterDefinition`. Editor state stays in the lab.
- **Combat**: The presentation framework now accepts `CombatPresentationInput`.
  Add a gameplay combat owner that produces that input (intent, action phase,
  impact events) after resolving hit detection and damage. Do not put hit
  detection, weapon state, or combat outcomes in `CameraRig` or
  `CharacterPresentation`.
- **Additional combat presentation layers**: Add a new layer function to the
  fixed stack and extend `CombatPresentationTuning`. Weapon stances, cultivation
  realm auras, elemental techniques, combo states, enemy/boss variants, and
  stance switching can select or weight layers without changing the player
  snapshot contract.
- **Alternative preview sources**: Replace `CombatPreviewController` with a
  recorded event stream, network feed, scripted scene, or AI attack source. All
  of them speak `CombatPresentationInput`, so `CharacterPresentation` remains
  source-agnostic.
- **New biomechanics channels and solvers**: Extend `MotionChannel` and the
  analysis stages for future guard, weapon, cultivation, or hit-reaction loads.
  New systems should contribute mechanical inputs or consume
  `BodyMechanicsState`, not fork the locomotion solver.
- **Additional body-segment roles**: Add roles for hands, weapon anchors, facial
  orientation, or equipment stabilization. The parent-first pose pipeline and
  immutable mechanics state do not need to be redesigned.
- **Lock-on targeting**: Extend the input/targeting layer with a target
  provider and feed a world-space desired facing/movement direction into
  `PlayerIntent`. Extend `CameraRig` with a presentation-only lock-on mode. The
  player must not include camera headers.
- **Animation graphs**: Replace `CharacterPresentation` internals behind the
  snapshot boundary. `ProceduralMeshBuilder` and the part hierarchy can accept
  additional pose providers, IK layers, cloth solvers, or state-machine-driven
  joint outputs without changing `PlayerRenderSnapshot`. Animation inputs must
  remain presentation-owned.
- **Equipment and accessories**: Add mesh slots, part definitions, or attachment
  points to the existing character hierarchy. The scale-isolated joint transform
  rule allows a mesh to grow without distorting child joints.
- **Interactive character editor**: Build controls inside `character_lab` that
  edit `CharacterDefinition`, then rebuild `CharacterPresentation` resources.
  Keep editor state in the lab and out of gameplay.
- **Additional engineering overlays**: Extend `CharacterDebugFrame` and the lab
  renderer with solver outputs, mesh statistics, symmetry views, or per-joint
  contribution displays. Overlays must remain read-only.
- **Character presets and customization**: Generate multiple humanoids from
  different `CharacterDefinition` values, then feed the selected definition into
  gameplay presentation through configuration rather than branching in
  `CharacterPresentation`.
- **NPC AI**: Create independent agents with their own state and intent types.
  They can query the same static collision world. Do not let AI own player state.
- **Interaction systems**: Query environment interaction volumes and emit
  commands. Interaction prompts belong to presentation; interaction state
  belongs to its own domain owner.
- **Inventory and quests**: Keep them as pure domain state with snapshots for
  UI/presentation. Do not couple them to the traversal renderer.
- **Day/night lighting**: Add presentation configuration and renderer
  environment state. It must not alter collision or player movement.
- **Procedural world systems**: Extend `TraversalEnvironment` construction or
  introduce a world/chunk owner. Fixed collision storage is ready to be replaced
  by an arena or streaming pool without changing player queries.
- **Environmental hazards**: Add hazard volumes and a simulation event layer.
  Hazards may emit damage/knockback commands, but should not write player fields
  directly.
- **Networking**: The fixed-step player simulation is the deterministic core.
  Serialize input commands and simulation state, never presentation caches.
- **Save/load**: Save domain simulation state and stable config identifiers.
  Rebuild presentation resources from the loaded state.
- **Audio/UI**: Add presentation listeners that consume snapshots or events.
  They must not become simulation owners.

## 9. Current Controls

- `W / A / S / D` - camera-relative movement.
- `Mouse` - free-look orbit while the cursor is locked. No mouse button is
  required.
- `Alt` (configurable through `CameraConfig::cursorToggleKey`) - toggle cursor
  lock/free mode. Mouse-look is disabled while the cursor is free.
- `Mouse Wheel` - zoom the spring arm in/out.
- `Space` - jump; hold for a higher jump, release for variable jump cut.
- `Left Shift` - sprint while moving.
- `Left Ctrl` or `C` - directional dodge. Direction comes from movement input,
  or current facing when there is no input.
- `R` - instant respawn at the courtyard spawn point. This resets player
  simulation, pending jump/dodge edges, camera spring state, preview state,
  animation blends, and the fixed-step accumulator.
- `Tab` - toggle the gameplay character sheet. While it is open, the cursor is
  released and gameplay input is suppressed.
- `Up / Down` - while the sheet is open, move the sidebar selection with wrap.
- `F3` - toggle the developer inspector overlay. It does not capture gameplay
  input; the mouse wheel scrolls it and camera zoom is suppressed while it is
  open.
- `Escape` - close the window (raylib default exit key).

### Gameplay character sheet

While the sheet is open (`Tab`):

- Click a sidebar entry, or press `Up` / `Down`, to switch panels.
- Mouse wheel over the content area scrolls the active panel.
- Clicking outside the sheet does nothing; it is a modal input capture, not a
  click-through overlay.

### Combat presentation preview

All preview bindings live in `CombatPreviewConfig` and do not affect gameplay:

- `G` - toggle guard.
- `I` - guard impact in the selected direction.
- `O` - guard break.
- `P` - guard recovery.
- `K` - guard to evade.
- `L` - dodge/evade preview.
- `T` - stagger.
- `Y` - recovery.
- Arrow keys - select impact direction (forward/rear/left/right).
- `1` - light impact.
- `2` - heavy impact.
- `3` - guard-break impact.
- `4` - stagger impulse.
- `5` - balance loss.
- `F1` - toggle the preview legend overlay.

Jump and landing presentation remain exercised through the normal `Space`
gameplay jump; preview controls intentionally do not fake simulation state.

### Character Laboratory controls

Run `build/character_lab.exe`:

- `1`..`8` Idle, Walk, Run, Jump cycle, Guard, Guard impact, Stagger, Dodge
- `T` Toggle turntable
- `Space` Pause/resume preview and presentation (camera and UI stay live)
- `P` Save a timestamped screenshot into `screenshots/`
- `B` Bones, `J` Joints, `X` Axes, `C` Balance, `K` Bounds, `F` Facing,
  `G` Ground Contact, `W` Wireframe (debug layer registry)
- `Tab` Cycle inspector page (Body, Motion, Skeleton, Animation, Performance,
  Properties, Session)
- `[` / `]` Select previous/next joint
- `F5` Export diagnostic report to `reports/`
- `F6` Start/stop recording, `F7` play/stop, `F8` save, `F9` load
  (`recordings/session.labrec`)
- `F10` Save biomechanics baseline for the active scenario, `F11` reload it
  (`recordings/baseline.biometrics`)
- `O` Cycle combat sandbox scenario (Passive, Attack Sweep, Guard Block,
  Parry, Evade Out, Impact Recover)
- `,` Toggle the attack-phase preview lock; `.` steps the phase (Shift+`.` steps back)
- `N` Advance one world/interaction script step; `Shift+N` restarts the script;
  `Shift+O` cycles the world script scenario
- `Q` Advance one perception script step (after the script: one free decay
  step); `Shift+Q` cycles the perception scenario
- `PageUp / PageDown / Home` Scroll the developer inspector (the wheel over the
  inspector panel scrolls it too)
- Properties page: `Up/Down` select, `Left/Right` adjust (`Shift` fine),
  `Backspace` reset
- `M` Toggle motion-channel readout
- `I` Toggle developer inspector
- `H` Toggle help
- `U` Hide/show the 2D HUD
- `V` Cycle camera preset
- `R` Reset camera
- `LMB drag` Orbit
- `RMB drag` Pan
- `Mouse Wheel` Zoom
- `Alt` Toggle cursor lock
- `Escape` Quit

No gamepad mapping exists yet.

## 10. Known Limitations

These are intentional scope boundaries and simplifications, not claims that the
current milestone is a finished game:

- The character is a smooth-shaded rigid-part hierarchy, not a skinned mesh,
  animation graph, or IK system.
- Collision is a vertical cylinder against axis-aligned boxes. Rotated visuals
  use approximated axis-aligned collision.
- The west ramp is visually smooth but uses hidden stepped colliders so the
  existing step policy can traverse it.
- Camera avoidance is a swept-sphere push-in without occlusion fading or
  transparency.
- Lighting is approximated with baked face shading and palette choices. There
  are no dynamic lights or shadow maps; the character shadow is a flat, soft
  contact ellipse drawn as layered triangle fans.
- Mist is per-object exponential fog plus screen-space atmosphere, not a
  volumetric fog system.
- The environment is a single static courtyard with fixed-capacity storage.
- No combat mechanics, enemies, lock-on, interaction, inventory transactions,
  quests, AI, networking, save/load, scripting, audio, or menu system. The
  combat presentation framework and preview harness exist, but no gameplay
  combat does.
- The preview controller is a development event source, not a player-facing
  combat mode. Its keys are isolated developer bindings.
- No weapon meshes, aura effects, cultivation gameplay, combo graph, or
  weapon-specific stances are implemented yet. Realm, attribute, and talent
  vocabularies exist as data only.
- The gameplay context is seeded by a development fixture. No gameplay system
  produces, mutates, or persists it yet.
- Cultivation, talents, attributes, equipment, factions, and relationships have
  data definitions only. No rules, effects, transactions, or progression are
  implemented.
- The gameplay UI is mounted in the game front end only; the Character
  Laboratory does not host it.
- The UI is mouse driven apart from the sheet's Up/Down sidebar traversal: no
  gamepad support, tooltips, text entry, or full keyboard focus chain.
- No save/load, localization, or automated UI tests.
- Text wrapping is simple word wrapping over the system UI font; rich text,
  inline icons, and font scaling are not implemented.
- The UI font loads the ASCII glyph set only. Localized CJK or other non-ASCII
  text requires an explicit codepoint set when the font atlases are loaded.
- Font sizes are fixed at 12/14/16/18/22 px; `UiFonts::ForSize` picks the
  nearest loaded size rather than rasterizing a new atlas at runtime.
- The laboratory camera is a free orbit tool camera, not a collision-aware
  gameplay camera; it only guards against dropping below the floor.
- No bind-pose (T/A/default) override exists; every preview runs through the
  animation stack.
- The developer inspector scrolls through the canvas offset (PageUp/PageDown/
  Home or the wheel); its layouts still target the 960x600 minimum window.
- The Character Laboratory HUD is English-only.
- Screenshot capture writes to `screenshots/` relative to the working directory.
- No gamepad support or settings screen. Cursor locking is implemented, but the
  toggle key and look sensitivity are code configuration rather than UI options.
- No foot IK, animation events, cloth simulation, equipment sockets, or
  animation-graph authoring tools.
- The Character Laboratory has state previews, a studio camera, panel UI, and
  debug overlays, but no interactive body editor. `CharacterPresentation::
  Rebuild` is the prepared resource boundary; parameter changes still require an
  editing front end or recompilation. The property inspector now edits lab
  tunables live, but body proportions are not yet registered there.
- The frame profiler measures CPU sections only; GPU timing requires renderer
  timer queries and is tracked in `ENGINE_TASKS.md`.
- Draw-call counts are not exposed by rlgl and are reported as `n/a`.
- The property inspector is keyboard driven; there is no text entry, slider, or
  mouse widget.
- Session playback restores recorded poses and deltas only. It does not restore
  camera, debug-layer, or property state, and the text recording format makes
  no deterministic-replay guarantee across code changes.
- Foot slip during running is real: the procedural gait has no foot locking or
  IK, so the stance foot moves faster than the in-place body. It is tracked as
  a future experiment.
- The COM metric is an unweighted joint-origin centroid, not a
  mass-integrated skeleton COM; foot penetration is a conservative lower
  bound because the boot joint sits above the sole.
- Metric tolerances are calibrated engineering estimates from measured normal
  locomotion; they are documented per metric and should be revisited when the
  gait or body changes substantially.
- Automation mode now covers both front ends: the laboratory's three hidden
  suites and `wuxia_traversal --auto-smoke`. The windowed game smoke test is a
  manual final check, not part of the unattended gates.
- Combat sandbox limits: the dummy's collision stays an AABB that follows its
  tilt; the two-hand grip rotates the shaft toward the left hand but performs
  no hand IK; the practice staff is still a single rigid shaft.
- The performance gate is a coarse net on shared hardware (median process CPU
  time, 33.3 ms budget, 2x regression limit); a tight budget needs a dedicated
  machine. Visual references are machine-specific.
- Surface blending between rigid volumes is not solved: adjacent volumes
  overlap at every major seam, but a continuous surface needs per-part blended
  or skinned meshes.
- The world registry's spatial index is a cache: direct field edits require an
  explicit rebuild (interaction requests rebuild it automatically). World
  collision is AABB-only with yaw ignored.
- The combat dummy now reacts with a tilting spring, but it never falls or
  breaks; weapon collision sweeps the full shaft as a capsule against its
  AABB; the staff is gripped by the right hand and solved toward the left hand
  while guarding, with no physical hold or finger constraints.
- World objects collide with each other and with an optional static collision
  world using AABBs (yaw ignored); targeting and prompt text exist in the
  engine and the World page, but the game front end has no interaction input
  mapping or prompt UI yet; carrying attaches to a fixed anchor with no
  physical hold.
- Perception limits: line of sight is a single center ray per object (no
  partial visibility); the field of view is a horizontal cone only; sound is
  not occluded by walls and loudness is a constant per interaction type rather
  than a propagation model; memory keeps last known positions with one linear
  decay rate; interaction-log sound conversion is only valid while the log has
  not wrapped; agents cannot sense other agents (team tags are stored but not
  used). Perception runs in the laboratory only - the game front end does not
  consume it, and no NPC behavior or decision layer exists.
- No visual references are stored for the perception scenarios yet
  (`--auto-perception --update-baseline` writes them on the target machine),
  and the Perception page was verified by compilation and automation
  rendering, not by an interactive windowed pass.
- A lab-quality mesh rebuild costs about 16 ms. That is acceptable in the
  laboratory and is not a gameplay budget.
- Runtime verification uses engine-side automation: hidden fixed-step runs
  with pipeline frame capture, baseline regression, visual diff, and
  performance gates. The windowed smoke test remains a manual final check.
  The old key-injection harness is no longer the preferred path.
- `CharacterDefinition` currently drives proportions and mesh quality over a
  canonical segment template. Adding entirely new segment types still requires
  `CharacterBuilder` changes.
- Attachment points are part of the body graph but are not yet consumed by
  equipment systems or drawn as debug markers.
- Lab previews are synthesized presentation inputs, not recorded gameplay.
- Debug overlays show the hierarchy, joints, axes, balance markers, and motion
  channels, but not every internal solver contribution.
- Impact and momentum are procedural presentation approximations, not physical
  ragdoll or hit simulation.
- Locomotion biomechanics is a normalized procedural approximation. It does not
  perform inverse kinematics, inverse dynamics, contact solving, or foot locking.
- The standalone Windows package is a folder containing the executable plus
  `libraylib.dll` and `glfw3.dll`, not a single-file executable.
- No automated tests or CI; runtime verification is a clean build plus scripted
  launch, input, and pixel-capture checks.
- Render interpolation of discrete states (dodge, grounded) uses current-state
  flags while only transforms are interpolated, which is sufficient at 120 Hz
  but not a full deterministic replay system.

## 11. Recommended Next Milestone

**Gameplay-context systems, built on the world/interaction foundation.**

The character, world, and automation foundations are in place: a connected
trunk chain with a pelvic budget, a measurable validation framework with
unattended gates, an interaction layer with collision, containers, ownership,
targeting, and prompts, and a combat sandbox whose documented findings are
closed. The remaining character backlog is refinement (surface blending
blocked on the skinned pipeline, attachment visualization, interactive body
editor), tracked in `ENGINE_TASKS.md`.

The next *gameplay* milestone should put rules on the context layer:
cultivation progression, talent effects, and equipment transactions that
mutate `CharacterContext` and publish immutable views to the UI. The world
interaction layer is ready to be driven by that gameplay instead of by tools,
and the agent/perception/memory foundation is ready for a behavior layer that
consumes what agents sense and remember - behavior itself is deliberately not
part of that foundation.

Quality gates:

- The validation suites stay green apart from the documented foot-slip
  limitation, which foot locking should address (tracked under Future
  Experiments).
- New gameplay systems own their state, never put rules in UI panels, and
  never let presentation feed back into simulation.

The interactive body editor, measurement tools, and localization remain open
backlog work in `ENGINE_TASKS.md`.
