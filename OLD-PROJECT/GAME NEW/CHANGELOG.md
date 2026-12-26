# Changelog

## v0.17.0 — Perception, Memory & Agent Foundation — 2026-12-24

### Purpose

The next architectural step after the World Foundation & Interaction
Framework: a reusable, deterministic foundation for sensing and remembering,
built on the existing `WorldRegistry`, `InteractionSystem`, and
`CollisionWorld` layers. Agent records, perception queries, and memory are
engine foundations; no AI decisions, NPC behavior, dialogue, quests, or
gameplay rules were added. The validated character biomechanics baseline is
untouched: no locomotion or presentation code changed.

### Added source files

- `src/Agent.hpp` / `.cpp` (ENGGINE core) - agent representation, sensory
  configuration, bounded decaying memory, fixed-capacity registry.
- `src/Perception.hpp` / `.cpp` (ENGGINE core) - visibility/audibility queries,
  interaction-event sound conversion, one-step aggregation.
- `src/PerceptionMetrics.hpp` / `.cpp` (ENGGINE tools) - documented
  perception/memory measurement framework.
- `src/PerceptionSandbox.hpp` / `.cpp` (ENGGINE tools) - four
  expectation-checked scenarios and 3D visualization.

### Agent representation

- `AgentRegistry` stores up to 16 `Agent` records in fixed storage: monotonic
  never-reused ids, linear lookup, swap-remove (storage order is not a
  contract, ids are). No heap allocation, no hash-map iteration order.
- Each `Agent` owns a transform (position/yaw with the character's -Z-forward
  convention), a `SensoryConfig` (sight range, full-cone field of view,
  hearing radius, eye height), a team/group tag, and its own `AgentMemory`.
- The team tag is stored and exposed but not yet used for filtering;
  agent-vs-agent perception is future work.

### Perception

- `PerceiveAgent` is a deterministic query per agent with three visibility
  gates, cheapest first: range (3D eye-to-object-bounds-center distance), cone
  (absolute horizontal angle against half the field of view), and line of
  sight (`CollisionWorld::Raycast` against static geometry; a hit closer than
  `distance - 0.02 m` occludes).
- Audibility is radius x loudness: an event is heard when its distance is
  within `hearingRadius * loudness`. Interaction events from the
  `InteractionSystem` log are converted into sound sources at the target
  object's position by `CollectInteractionSounds`, with a documented loudness
  per interaction type (Inspect 0.10 ... Push 0.80). Sound ignores walls in
  this foundation (documented limit).
- Results are a bounded, allocation-free `PerceptionResult` (32 entries): one
  entry per object per step (sight takes precedence over sound for the same
  object), with distance, absolute angle, channel, and strength, plus
  counters for occluded, range-rejected, cone-rejected, and dropped.
- `StepAgentPerception` runs one fixed step over the whole registry: memory
  decay and forgetting first, then the query, then one memory observation per
  sensed object.

### Memory

- `AgentMemory` is a bounded per-agent store (8 entries) in a fixed array kept
  in observation order; removal compacts the array, so iteration is stable.
- Entries keep the object id, last seen/heard position, channel, confidence,
  age (time since the last observation, advanced by fixed steps - a relative
  timestamp that needs no clock), and an observation counter.
- Confidence decays linearly at `decayPerSecond * dt`; entries at or below
  `forgetThreshold` are removed deterministically during `Advance`.
- Eviction (only when full and a new object is observed) follows one
  documented policy: lowest confidence, then largest age, then lowest object
  id. Evictions and forgettings are counted cumulatively for measurement.

### Measurement

- `PerceptionMetricsSampler` complements the biomechanics framework with the
  same contract (name, purpose, definition, frame, unit, sampling, expected
  range, warning/failure thresholds) for: Visible Objects, Occluded Objects,
  Heard Events, Memory Entries, Mean Confidence, and Evictions.
- Thresholds are capacity guards (documented as such), not behavior rules:
  behavior is checked by the scripted scenarios. Mean Confidence is
  lower-is-worse and is only classified while memory entries exist; a
  negative threshold means "no threshold".
- The diagnostic report gained a `## Perception & Memory` section: agent
  table, expectation-checked script table (actual vs expected), memory entry
  table with confidence/age/observations, and the metric table. It is
  included only when perception is the subject (its page or its automation
  mode), so existing reports are unchanged.

### Laboratory integration

- New Perception inspector page: scenario/progress/pass-fail, agent table,
  the primary agent's senses, the last step's visible/heard/occluded/rejected
  counts, sensed objects with distance and angle, memory entries with
  confidence bars that fade as they decay, and the metric summary.
- `Q` advances one script step (after the script, one free decay step);
  `Shift+Q` cycles scenarios.
- 3D visualization: view-cone fan and edges, hearing ring, vision lines
  (green = sensed, red = occluded, gray = rejected), and memory markers whose
  radius/alpha follow confidence, colored by channel.

### Automation

- `--auto-perception [outdir] [--update-baseline]`: hidden window, fixed
  60 Hz, one script step per frame, pipeline captures, per-scenario
  expectation checks, and exit codes (0 = pass, 1 = step/metric/gate
  failures, 2 = incomplete export). Automation frames the whole sensing
  layout from above (Top preset, 12 m) instead of the character front view.
- Repeatability: two independent runs produce byte-identical
  `## Perception & Memory` sections for all four scenarios.

### Engineering findings during development

- Positive yaw turns toward -X (forward is -Z rotated by yaw), so aiming at
  +X-side objects needs negative yaw. The first Field Of View script assumed
  the opposite and found one object instead of four; the convention was
  already documented, the expectation was wrong.
- Removing stimulus objects one at a time while more than memory capacity
  remain visible keeps re-observing and re-evicting entries (evictions grew to
  10 and confidence stayed near 1.0). A clean decay demonstration removes the
  whole stimulus set in one step.
- "Occluded" is a persistent per-step state, not an event: an object behind a
  wall is counted every step it is in range and cone, which the first Hearing
  script under-counted.

### Verification

- Clean rebuild: zero warnings with `-Wall -Wextra -Wpedantic`.
- `--auto-perception`: 4/4 exported, 0 failures; 30/30 script steps match
  their expectations (Line Of Sight 5, Field Of View 3, Hearing 6, Memory 16).
  Regression, visual (no stored references yet), and performance gates: 0
  failures. Exit 0.
- Determinism: repeated runs give identical perception report sections.
- `--auto-validate`: 8/8 exported; only the documented Run foot-slip failure
  remains (13.16 m/s); gates 0.
- `--auto-combat`: 5/5, 0 failures. `--auto-world`: 4/4, 65/65 steps.
- `wuxia_traversal --auto-smoke`: 360 frames, 17.32 m, PASS.

### Known limitations

- Line of sight is a single center ray per object: no partial visibility.
- The field of view is a horizontal cone only (the agent model is planar).
- Sound is not occluded and loudness is a constant per interaction type, not
  a propagation model.
- Memory stores last known positions only; decay is a single linear rate.
- Interaction-log sound conversion is only valid while the log has not
  wrapped (scripts stay far below the 128-entry capacity).
- Agents cannot perceive other agents yet (team tags are stored, not used).
- No perception consumers exist in the game front end; this is laboratory
  infrastructure, and no gameplay behavior was added.
- No visual references are stored for the perception scenarios yet, and the
  Perception page was verified by compilation and automation rendering, not by
  an interactive windowed pass.

## v0.16.0 — World Interaction, Combat Fidelity & Automation Gates — 2026-12-24

### Purpose

Close the remaining engineering backlog in four areas: the world/interaction
foundation, combat-sandbox fidelity, modeling polish, and unattended
self-testing. No gameplay, perception, memory, decision-making, NPC behavior,
dialogue, quests, or rules were added. The validated locomotion behavior was
not changed; the one shared change (the trunk chain's pelvic budget) only
activates when a pose exceeds the documented pelvic range.

### World & Interaction

- **Typed metadata**: `ObjectMetadata` entries now carry a type
  (Int/Float/Bool/String/ObjectId) and a fixed-size trivially copyable payload.
  The legacy `Set/Get(key, int)` API keeps its meaning; new typed accessors and
  `FormatMetadataValue` feed reports. No heap allocation and no iteration-order
  dependence.
- **Spatial index**: `WorldRegistry` owns a sorted uniform-grid broad phase
  (2 m cells, AABB-indexed, insertion-sorted). `QueryBounds` binary-searches
  cells, de-duplicates in fixed storage, and filters by exact world bounds.
  Registry capacity was raised from 64 to 256 objects. The index is an explicit
  cache: `RebuildSpatialIndex` after direct field edits, and the interaction
  system rebuilds it after every successful request.
- **Object collision**: `MoveObjectWithCollision` resolves a move axis by axis
  (X, Z, Y) against other objects and an optional static `CollisionWorld`,
  reporting which axes blocked. `ResolveObjectOverlaps` separates overlapping
  pairs along the minimum-penetration axis. Push now uses the collision-aware
  move and reports `blocked` in its result.
- **Targeting and prompts**: `SelectInteractionTarget` scores reach-and-cone
  candidates deterministically, `AvailableInteractions` returns a bit mask for
  the current object/interactor state, and `BuildInteractionPrompt` produces a
  one-line verb prompt (locked/broken states included).
- **Interaction vocabulary**: added Store, Retrieve, and Transfer requests,
  container contents (`ObjectTag::Container`, fixed capacity, Stored state,
  container-owner semantics), request payload/recipient fields, and the
  `ContainerFull`, `ContainerEmpty`, `NotInContainer`, and `StoredTarget`
  failure reasons.
- **Scripts**: the world sandbox now runs four scenarios, all expectation
  checked: Core Interactions (20 steps), Multi-Actor Ownership (10, two
  interactors), Containers (23), Collision & Index (12, including blocked
  pushes and broad-phase queries). 65/65 steps pass.

### Combat fidelity

- **Stagger distribution**: the stagger and guard-break layers now spread bend
  across pelvis, spine, and chest instead of hinging on the spine alone.
- **Pelvic budget**: the connected-trunk solver has a final root budget. The
  pelvis is clamped in Character Space and the removed rotation is reinserted
  into spine and chest while preserving the chest's world orientation. This
  bounds the previously unbounded overflow that peaked at 23.7 deg; Impact
  Recover now peaks at 7.0 deg.
- **Guard-break rise**: the guard-broken blend followed its target with a
  finite response instead of a one-frame step. This was the main weapon-tip
  whip: Impact Recover's peak dropped from 42.12 m/s to 10.88 m/s (warn 12,
  fail 24).
- **Reactive dummy**: the training dummy has a damped angular spring at its
  base. Impacts inject angular velocity, it tilts and settles, and its
  collision AABB follows the tilt (still an AABB approximation).
- **Full weapon-shape collision**: `CollisionWorld::SweepCapsule` sweeps the
  whole shaft segment (alternating-projection segment/box distance,
  substepped then bisected). Attack Sweep uses it instead of a swept tip
  sphere.
- **Two-hand grip**: while guarding and when the hands are close enough, the
  shaft is rotated through the left hand (smoothed blend, right hand stays the
  primary grip, no hand IK). Guard Block and Parry now report grip error 0.00 m
  with the left hand at 76% of the shaft.
- **Attack preview**: `SetAttackPhaseOverride` holds one strike phase for
  inspection; the lab binds `,` (toggle) and `.` (step), also exposed as
  inspector properties.

### Modeling

- Paired pectoral volumes plus a recessed sternum groove, parented to the
  chest; the torso loft gained upper-chest volume and a forward chest bias.
  Part count is now 54.
- Rest-pose proportion audit added to the builder and surfaced in the lab and
  reports: height 1.72 m, 6.35 heads tall, shoulder/hip 1.38, leg/height 0.42,
  arm span/height 0.96. Head scale tuned from 1.00 to 0.90 (mesh-only, no joint
  moves).

### Automation & self-testing

- **Regression gate**: automation now counts baseline regressions as failures
  (skipped only when `--update-baseline` rewrites the baseline intentionally).
- **Visual gate**: framebuffer captures are compared with stored reference
  PNGs (per-channel tolerance 12, differing-pixel ratio limit 0.5%). References
  live in `recordings/visual/` and are written on `--update-baseline`.
- **Performance gate**: median process-CPU frame time per scenario with a
  33.3 ms budget and a 2x-of-baseline regression limit, stored in
  `recordings/baseline.performance`. Median and process CPU time make the gate
  robust to machine load; a tight budget needs a dedicated machine.
- **Automatic scene setup**: automation applies a deterministic front camera
  preset and framing distance, and combat/world fixtures are drawn only for
  their own inspector page or automation mode instead of occluding the
  character.
- **Game front-end automation**: `wuxia_traversal --auto-smoke [outdir]` runs
  hidden at a fixed 60 Hz with scripted movement, jump, strafe, dodge, and a
  sheet keyboard walk; it captures a pipeline frame, writes
  `reports/game/smoke.md`, and exits with a code. No focus is taken.

### Immediate bugs

- The help bar chooses compact hint sets at narrow widths instead of drawing
  unreadable clipped text.
- The developer inspector scrolls (PageUp/PageDown/Home, and the wheel over
  the panel).
- The gameplay sheet sidebar supports Up/Down keyboard focus traversal.

### Findings

- Root-cause of the pelvis spike: the trunk solver hands each pair limit's
  overflow to the parent, and the pelvis is the top of the chain, so it had no
  bound. A root budget plus deliberate layer distribution fixes it.
- Root-cause of the tip spike: an instantaneous guard-broken recoil step, not
  the attack amplitudes. Attack Sweep was already at 7.5 m/s.
- A hard two-hand switch rotated the shaft ~90 deg in one frame (89 m/s tip);
  the grip blend must be smoothed like every other presentation weight.
- Wall-clock frame averages were too noisy on a shared machine; median process
  CPU time is the meaningful unattended signal.

### Verification

- Clean rebuild from an empty `build/` (39 targets): zero warnings with
  `-Wall -Wextra -Wpedantic`.
- `--auto-validate`: 8/8 exported; 1 failure remains, the documented Run foot
  slip (13.16 m/s; the procedural gait has no foot locking). Regression,
  visual, and performance gates: 0 failures each.
- `--auto-combat`: 5/5 exported, 0 failures. Impact Recover: pelvis pitch 7.00
  deg, weapon tip 10.88 m/s (was 23.74 deg / 42.12 m/s).
- `--auto-world`: 4/4 exported, 0 failures, 65/65 script steps pass.
- `wuxia_traversal --auto-smoke`: 360 frames, 17.32 m displacement, 6-step
  sheet keyboard walk, PASS, exit 0.
- Final windowed game smoke test: see `HANDOVER.md` validation record.

### Known limitations

- Run foot slip remains (no foot IK); tracked under Future Experiments.
- The performance gate is a coarse net on shared hardware; the visual
  references are machine-specific and rewritten only with `--update-baseline`.
- Surface blending between rigid volumes is still open: a continuous surface
  needs per-part blended or skinned meshes.
- The UI remains English-only (ASCII font atlases).
- World collision is AABB-only with yaw ignored; the spatial index is a cache
  that must be rebuilt after direct field edits.
- All four world scenario scripts run on one sandbox instance at a time; the
  report describes the active scenario.

## v0.15.0 — World Foundation & Interaction Framework — 2026-12-24

### Purpose

Establish the engineering foundation for a living world: a reusable engine-
level world object model and a deterministic, measurable interaction layer.
No gameplay, perception, memory, decision-making, NPC behavior, dialogue,
quests, or rules were added. Every system is engine-level and reusable by
future projects.

### Added source files

- `src/WorldObject.hpp` / `.cpp` (ENGGINE core) - world object representation
  and registry.
- `src/Interaction.hpp` / `.cpp` (ENGGINE core) - interaction execution and
  event log.
- `src/WorldSandbox.hpp` / `.cpp` (ENGGINE tools) - validation fixture,
  scripted scenario, and 3D object drawing.

### World object framework

- Each object supports transform (position, yaw, scale with the character's
  -Z-forward convention), collision (local AABB plus a world AABB helper; yaw
  ignored in v1, documented), ownership, durability (current/max/broken), a
  coarse material vocabulary, interaction state (Idle/Focused/InUse/Carried),
  activation state (Inactive/Active), capability tags (Interactable,
  Carryable, Pushable, Usable, Activatable, Locked), and a fixed-capacity
  key/int metadata map for project extensions.
- `WorldRegistry` stores up to 64 objects with monotonic ids and linear
  lookup. Ids are never reused, so stale ids resolve to null rather than a
  different object. Removal is swap-remove: `At()` ordering is explicitly not
  a contract, ids are.
- Determinism: fixed arrays, no heap allocation, no hash-map iteration order,
  no pointer-identity dependence.

### Interaction framework

- Eight interaction types: Inspect, Approach, Pick Up, Carry, Drop, Push, Use,
  Activate. Capabilities are required through tags, never object kinds, so new
  object types work with the existing layer.
- The reach gate applies to all interactions except Carry/Drop (already-held
  object) and Approach (which exists to close distance).
- Locked objects refuse state-changing interactions but allow Inspect.
- Carry updates the object to the interactor's carry anchor; Drop releases it;
  Push displaces the object along the interactor's facing; Use toggles and
  Activate sets the activation state; depleted (broken) objects refuse
  Use/Activate.
- An explicit failure taxonomy (no target, out of reach, missing capability,
  locked, already carrying, not carrying, target is carried, depleted,
  unsupported) makes outcomes measurable.
- A bounded 128-entry event log records every request allocation-free.
- The interactor is a plain engine struct (id, position, yaw, reach, walk
  speed, carried id); the game or tool fills it - the interaction system reads
  no input, camera, or gameplay state.

### Laboratory integration

- New World inspector page: interactor state, script progress, pass/fail
  counts, recent step results, and live object states.
- `N` advances one scripted step, `Shift+N` restarts the script.
- Fixture objects are drawn in the 3D scene with collision bounds and an
  activation marker.
- Diagnostic report gained a World & Interaction section: script outcome
  table (step, interaction, target, result, expected, PASS/FAIL), interactor
  state, and an object-state table with position, states, durability, tags,
  and metadata.

### Automation

- `--auto-world [outdir] [--update-baseline]`: hidden, fixed 60 Hz run that
  executes the 18-step script (two Approach steps, six failure-path checks),
  exports a report and a pipeline screenshot, and exits non-zero when any
  step's outcome differs from its expectation.

### Engineering findings during development

- A member function named `Interactor()` hid the type name `Interactor` in
  class scope. Renamed to `Actor()`; documented as a name-lookup pitfall.
- The reach gate incorrectly rejected Approach, the one interaction whose
  purpose is to close distance. Approach is now exempt; the two Approach
  steps and the follow-up Push validate it.
- Chained tag expressions (`Interactable | Carryable | Pushable`) needed an
  `ObjectTags | ObjectTag` overload, not only `ObjectTag | ObjectTag`.

### Verification

- Clean build from an empty `build/`: zero warnings with
  `-Wall -Wextra -Wpedantic`.
- `--auto-world`: 18/18 script steps match their expected outcome (success
  or the exact failure reason); exit code 0. Object states show the expected
  transitions: crate carried/dropped/pushed with durability 35/60, lantern
  used twice (activation on then off), lever active, chest focused but locked,
  dummy pushed after approach with durability 275/300, interactor moved
  0.30 m toward the dummy.
- Repeated runs produce identical World & Interaction sections (deterministic
  fixed-step execution).
- `--auto-validate` and `--auto-combat` unchanged from their accepted
  baselines.
- Game client smoke test: renders and exits cleanly.

### Known limitations

- Collision is an AABB with yaw ignored; objects do not collide with each
  other or the world geometry yet.
- The interaction layer has no UI prompts, targeting/selection, or input
  mapping; tools drive requests directly.
- Carry attaches the object to a fixed anchor; there is no physical hold,
  weight, or two-hand constraint.
- Durability is supported by the object model but no gameplay rule drives it;
  the fixture applies wear on push only to validate transitions.
- Metadata is a small key/int map; richer typed metadata can be added without
  changing the object contract.
- The world script is one comprehensive scenario; more scenarios can be added
  as the interaction vocabulary grows.

## v0.14.0 — ENGGINE Platform Separation (architecture) — 2026-12-24

### Purpose

Begin the architectural transition from a single-game repository to ENGGINE, a
reusable engine and engineering platform, with the wuxia game as a client.
This entry covers the build-level separation only; it changes no runtime
behavior.

### Implemented

- `CMakeLists.txt` now defines three layers:
  - `enggine` - engine core: math, collision, player/camera, procedural
    character systems, rendering, UI framework (`CollisionWorld`, `Player`,
    `CameraRig`, `ProceduralMesh`, `Biomechanics`, `CharacterBuilder`,
    `CharacterPresentation`, `SceneRenderer`, `UiFramework`).
  - `enggine_tools` - the engineering environment: Character Laboratory UI and
    preview, biomechanics metrics, combat sandbox, debug layers, frame
    profiler, session recorder, orbit camera, property inspector. These were
    previously compiled into the `character_lab` executable; they are now
    engine-owned tooling usable by future tools.
  - `wuxia_game` - project-specific content: wuxia domain contexts, gameplay
    panels/sheet UI, traversal courtyard, combat preview.
- `wuxia_traversal` is now a thin game client over `wuxia_game`.
- `character_lab` is now a thin client (`src/CharacterLabMain.cpp` only) over
  `enggine_tools`.
- The former `wuxia_engine` target was renamed to `enggine`.

### Not yet done (kept on the roadmap, not forced into a milestone)

- Physical directory split (for example `enggine/` and `games/wuxia/`) and a
  separate repository/workspace for the engine platform.
- An integrated ENGGINE editor application beyond the Character Laboratory.
- Asset pipeline, world-simulation tooling, and shared resource management
  beyond what exists today.
- These are tracked in `ENGINE_TASKS.md` and will be introduced incrementally
  as milestones require them.

### Verification

- Clean build after the restructure: `libenggine.a`, `libenggine_tools.a`,
  `libwuxia_game.a`, both client executables, zero warnings.
- Preview automation (`--auto-validate`): 8/8 scenarios exported, unchanged
  from the frozen baseline.
- Combat automation (`--auto-combat`): 5/5 scenarios exported.
- Game client smoke test: renders and exits cleanly.

## v0.13.0 — Combat Sandbox (engineering validation environment) — 2026-12-24

### Purpose

Stress-test the procedural character and its supporting systems under combat-
style motion. This is not a gameplay milestone: there are no opponents,
abilities, damage, progression, AI, or rules. The sandbox provides engineering
fixtures, measurable diagnostics, and deterministic scenarios.

### SIMMULATION ENGGINE reference study

Studied `C:\Users\HP\Desktop\SIMMULATION ENGGINE` (lab charter, simulation
targets, determinism prototype).

Adopted (as principles, integrated into this repo's conventions):
- Deterministic, fixed-step scenario execution with the same result every run.
- Verification by measurement and machine-readable reports rather than
  subjective inspection.
- CLI-first harnesses (`--auto-combat`) with automatic shutdown and exit codes.
- Internal tooling treated as a first-class engineering product.

Adapted:
- Its `RESULT key=value` output convention became the existing markdown metric
  tables, which this repo already uses for reports.
- Its "negative control" idea became the Passive fixture and the guard that a
  swing must register exactly one impact.

Rejected with reasoning:
- Fixed-point arithmetic and bit-exact state hashing. The combat sandbox
  validates presentation plausibility on a single machine, not a long-running
  world simulation; float determinism within a build is sufficient and the
  metric reports detect drift.
- Its research-repo structure (isolated prototypes). ENGGINE is the production
  engine; the sandbox lives in `enggine_tools`.

### Added source files

- `src/CombatSandbox.hpp` / `.cpp` - training dummy with a real collision
  volume, practice staff attached to the right hand, deterministic scenario
  scripts (Passive, Attack Sweep, Guard Block, Parry, Evade Out, Impact
  Recover), swept weapon-segment hit detection, impact events, and per-frame
  diagnostics (tip speed and sweep envelope, impulses, response angle,
  recovery time, weapon trail).

### Integration

- New `Combat` inspector page: fixture state, weapon speed and trail, impact
  count/impulse, response angle, recovery time, dummy collision summary.
- Impacts are delivered through the existing `CombatPresentationInput`
  contract, so the validated presentation stack (guard, stagger, impact
  spring, trunk chain) is stressed rather than bypassed.
- The dummy, staff, tip trail, and impact marker are drawn in the 3D scene;
  the dummy collision envelope is shown as a wireframe.
- `O` cycles combat scenarios in the interactive lab.
- `--auto-combat [outdir] [--update-baseline]`: hidden, fixed 60 Hz run of all
  five active scenarios with per-scenario reports and pipeline screenshots.

### Measurable combat diagnostics

Three metrics were added to the existing framework (documented with frame,
unit, and thresholds in `BiomechanicsMetrics.cpp`):

| Metric | Frame | Unit | Definition |
| --- | --- | --- | --- |
| Weapon Tip Speed | World Space | m/s | Speed of the practice staff tip from consecutive frames. |
| Impact Impulse | World Space (event scalar) | 1 | Impulse passed to the presentation when the weapon segment intersects the dummy. |
| Impact Response Angle | Local Joint Space | deg | Peak trunk joint angle within 250 ms after an impact. |

Baseline files now track which metrics are present, so older baselines remain
valid when new metrics are appended.

### Findings from the first validation runs

1. **Attack drove the arm backward.** The shoulder X drive used a negative
   sign for the strike; with a downward-hanging arm that swings the weapon
   behind the body. The weapon tip never passed z = -0.04 and the dummy was
   never struck. Fixed the sign (windup pulls back, strike drives forward).
   Measured after the fix: tip reaches z = -1.38.
2. **Dummy placement must follow the actual strike.** A right-handed staff
   strike lands front-right (tip x about 0.46), so the dummy sits at
   (0.30, 0.92 center, -1.05). After placement, Attack Sweep registers an
   impulse of 0.57 and a 22.7 deg trunk response inside tolerance.
3. **Heavy guard-breaking impact exceeds trunk plausibility.** In Impact
   Recover the pelvis reaches 23.7 deg pitch and the weapon tip whips at
   39 m/s; both metrics flag it. Root cause: stagger lean plus guard-broken
   recoil stack on the spine (about 46 deg at one joint), and the chain
   solver redistributes the overflow into the unbounded pelvis. Required
   improvement: distribute stagger bend across spine, chest, and pelvis by
   design and review the combat amplitudes. Tracked in `ENGINE_TASKS.md`;
   not changed here because locomotion biomechanics is frozen.

### Verification

- Clean build, zero warnings.
- `--auto-combat`: 5/5 scenarios exported; Attack Sweep, Guard Block, Parry,
  and Evade Out have zero failing metrics; Impact Recover has the two
  documented findings above.
- `--auto-validate` preview run: unchanged from the frozen baseline (8/8
  exported; only the documented Run foot-slip failure).
- Visual inspection of the sandbox capture: dummy, staff, trail, and character
  read correctly.

### Known limitations

- The dummy is a static box; it does not react, fall, or absorb momentum.
- Weapon collision is a swept sphere against the dummy AABB, not full weapon
  shape collision.
- Scenarios are scripted fixtures, not combat: there is no hit resolution,
  damage, blocking logic, or opponent.
- The staff follows the hand transform rigidly; there is no grip or two-hand
  constraint.
- Foot slip remains a known limitation from the biomechanics baseline.

## v0.12.0 — Procedural Modeling Polish — 2026-12-24

### Purpose

Improve the procedural human itself - proportions, silhouette, volume
distribution, torso shape, shoulder integration, and surface continuity -
without compromising the validated biomechanics. No gameplay systems were
added. The biomechanics implementation from v0.11.0 is frozen as the baseline;
this milestone changes geometry and layout scales only.

### Modeling changes

- **Capsule-like limb profile.** The shared limb loft is now seven sections
  that taper to a small radius at both ends (0.55) with a rounded shoulder
  (0.92 at +-0.34). Cap discs are small, so arms, forearms, shins, and the neck
  read as rounded volumes instead of tubes with visible flat ends.
- **Deltoid mesh slot.** The standalone shoulder ellipsoid is replaced by a
  dedicated deltoid cap: broad at the top where it merges into the chest,
  tapering into the upper arm below. The shoulder now bridges the torso and
  the arm instead of sitting on top as a ball-and-socket.
- **Rib-cage torso profile.** The chest loft has seven sections: widest and
  deepest at the upper chest, narrowing into the waist below and into the neck
  base above. Chest depth is emphasized so the torso reads as a volume rather
  than a slab.
- **Continuous waist.** The abdomen volume was measurably short: its top ended
  about 1 cm inside the chest coat and its bottom exactly touched the pelvis
  body, producing two hard seams. It now spans 0.30 in height (was 0.18), so it
  overlaps both the chest coat and the pelvis body by several centimeters; its
  profile and the pelvis profile were reshaped to meet smoothly.
- **Clavicle yoke.** The collar loft was widened (scale X 0.10 -> 0.16) so it
  bridges both clavicles over the upper chest instead of reading as a narrow
  tube around the neck.
- **Proportion defaults** moved toward a human silhouette: shoulder span
  0.94 (was 1.0), chest width 1.06 and depth 1.12, waist 1.10, pelvis 1.04,
  arm thickness 1.04, leg thickness 1.06.

### Verification

- Clean build from an empty `build/`: 32/32 targets, zero warnings with
  `-Wall -Wextra -Wpedantic`.
- Mesh diagnostics (laboratory quality): 10 mesh slots, 2171 vertices, 3614
  triangles, 0 degenerate triangles, 0 invalid indices, 0 zero-length normals,
  build time about 4 ms.
- Biomechanics regression: the hidden `--auto-validate` run exports 8/8
  scenarios with the same result as the frozen v0.11.0 baseline - 7/8 with zero
  failing metrics, Run retaining only the documented foot-slip failure. Trunk
  angles, pelvis orientation, bone lengths, and root consistency are unchanged
  in behavior since proportions only scale meshes and lateral joint offsets.
- Visual validation: pipeline captures of Idle and Run inspected; the waist,
  rib cage, and shoulder transitions read as one connected body, with no joint
  separation or intersection in the inspected poses.
- Game front-end smoke test: launched, rendered, moved, exited cleanly.

### Known limitations

- The body is still a rigid-part hierarchy with overlapping volumes, not a
  continuous skinned surface. The remaining primitive reads are the hands
  (mitten ellipsoids), the joint beads at elbow/knee/ankle, and the boot.
- The deltoid and clavicle yoke improve integration but are not a proper
  shoulder deformation system; extreme arm poses can still show the seam.
- Proportion changes affect mesh scale and lateral joint offsets; they do not
  change the joint chain lengths, so foot contact and center-of-mass behavior
  are untouched.
- Further polish items remain queued in `ENGINE_TASKS.md` (sternum definition,
  upper-leg mass distribution, surface blending).

## v0.11.0 — Biomechanics Stabilization & Measurable Validation — 2026-12-24

### Purpose

Stabilize the procedural human as one connected kinetic chain during
high-velocity movement, and make biomechanics quality measurable and
regression-resistant instead of subjective. No gameplay systems were added.
Where measurement revealed a discontinuity, the underlying engineering cause
was fixed rather than masked with offsets or smoothing.

### Root cause analysis (upper-body disconnection at speed)

The pelvis/spine/chest/neck/head hierarchy was already correct
(Root -> Pelvis -> Spine -> Chest -> Neck -> Head; shoulders under Chest). The
disconnection came from how rotations were authored:

1. **Stale, order-dependent counter-rotations.** `ApplyChestRole` cancelled
   `pelvis.rotation.y/z` and part of the spine pitch as they were at
   locomotion time. `ApplyHeadRole` cancelled `spine + chest` pitch/roll from
   the same moment. Later layers (combat, additive, balance, momentum, impact)
   then added more parent rotation that no compensation ever saw, and the
   combat layer applied its own head counter with different factors. The
   trunk's relative angles therefore grew with velocity, by construction.
2. **No relative joint limits.** Each joint could rotate arbitrarily, so
   independent heuristics could shear one joint far beyond plausible human
   range while neighbours stayed still.
3. **Unverified transform-space math.** raylib's `QuaternionFromEuler` does
   not match `MatrixRotateXYZ` (which is `Rz*Ry*Rx` in the row-vector
   convention), and quaternion products map to *reversed* matrix products.
   Any quaternion-based work done with the naive helpers would silently
   reorder rotations.
4. **Step-input landing blend.** `landingBlend_` was assigned directly at
   touchdown, a one-frame step that moved the pelvis by up to 8.5 cm.
5. **Inconsistent reported jump velocity.** The preview's vertical speed came
   from piecewise formulas that disagreed with the actual height curve at
   phase boundaries.

### Implemented solution

- `src/RotationMath.hpp` (new): documented `QuatFromEulerXYZ`,
  `EulerXYZFromQuat`, `QuatAngle`, and `QuatRelative`, verified numerically
  against `MatrixRotateXYZ` over 1000 random triples before use.
- **Connected trunk chain solver** in `CharacterPresentation`:
  - Pelvis -> Spine -> Chest -> Neck -> Head are solved as one chain after
    every layer has contributed.
  - Adjacent-pair angular limits (`TrunkJointLimits`: lumbar, lower thoracic,
    cervical base, upper cervical) are enforced in Local Joint Space. Excess
    rotation is moved into the parent in quaternion space
    (`q_relative = q_excess * q_limited`), which preserves the child's world
    orientation exactly while the bend spreads along the chain.
  - Gaze stabilization damps the head's pitch/roll in Character Space after
    the final orientation is known (vestibulo-collic behavior); limits then
    decide how much the neck and chest share.
  - Shoulder-girdle reaction feeds arm/guard motion back into the torso:
    opposite shoulder pitch reads as torso yaw, common pitch as torso pitch,
    common roll as torso roll, distributed chest/spine/pelvis.
  - The stale counter-rotation heuristics were removed from the chest, head,
    and combat roles. `chestStabilization` was retired from the config.
- Landing absorption now uses a continuous impulse: a fast but finite attack
  (24/s) on a decaying impulse instead of a one-frame assignment.
- `LabPreviewDriver` derives vertical speed from the measured height
  derivative, so reported velocity always matches root motion.
- `CharacterDebugJoint` gained `restLength` (layout offset length) so posed
  bone lengths can be validated against rest.

### Measurement framework

- `src/BiomechanicsMetrics.hpp/.cpp` (new): 13 documented metrics with name,
  purpose, definition, coordinate frame, units, sampling, expected range, and
  warning/failure thresholds. Frames are explicit: World Space, Character
  Space (root-relative), Local Joint Space, Model Space rest comparison.
  Metrics cover pelvis pitch/yaw/roll, trunk relative angles, joint angular
  speed, frame translation discontinuities (second difference), bone length
  error, COM lateral offset and acceleration (skeleton centroid), foot slip,
  foot penetration, stance symmetry, and root vertical consistency.
- Fixed-capacity histories (240 samples) feed trend lines; sampling performs
  no allocation.
- Laboratory **Validation page** (Tab): status-colored metric rows, trunk
  chain breakdown, sparkline trend lines with warning guides, and baseline
  state.
- Diagnostic report extended with the metric table, worst-case window status,
  explicit validation warnings, and baseline deltas.
- Baseline regression: `F10` saves the active scenario's metrics to
  `recordings/baseline.biometrics`, `F11` reloads, switching preview state
  loads the matching scenario automatically. A metric regresses when it
  exceeds its baseline by more than a quarter of its warning tolerance.

### Automation mode

- `character_lab.exe --auto-validate [outdir] [--update-baseline]`: runs all
  eight preview scenarios with a fixed 60 Hz timestep in a hidden window,
  exports a report and a pipeline-captured screenshot per scenario, optionally
  updates baselines, and exits non-zero when a scenario has failing metrics or
  an export fails.
- No simulated keyboard input, no desktop capture, no focus stealing. Frames
  are read back from the raylib framebuffer via `TakeScreenshot`.
- Exit codes: 0 = all scenarios exported and no metric failures, 1 = metric
  failures present, 2 = export incomplete.

### Verification

- Clean build from an empty `build/`: 32 source targets, zero warnings with
  `-Wall -Wextra -Wpedantic`.
- Deterministic automation run (hidden, 60 Hz, 5.5 s settle per scenario,
  longer than the 240-sample history window):
  - 8/8 scenarios exported.
  - 7/8 scenarios with zero failing metrics.
  - Remaining: `Run` - Foot Slip Speed (13.1 m/s) fails; Max Joint Angular
    Speed (~1059 deg/s) and COM Acceleration (~59 m/s2) warn.
  - Trunk metrics across all scenarios: Max Trunk Joint Angle <= 26.9 deg,
    pelvis pitch/yaw/roll within tolerance, bone length error 0.00 %, root
    vertical error 0.00 m/s.
- The validation system caught two of its own regressions during development
  (metric descriptor table order; bone-length metric counting the intentional
  pelvis shift), both fixed and documented.
- Game front-end smoke test: launched, rendered the character and courtyard,
  moved with `W`, and exited cleanly on `Esc` (code 0).

### Known limitations

- Foot slip in Run reflects the absence of foot locking/IK in the procedural
  gait (tracked as a future experiment); it is a true measurement, not a
  threshold artifact.
- COM is an unweighted joint-origin centroid, not a mass-integrated skeleton
  COM; foot penetration is a conservative lower bound (boot joint is above the
  sole).
- Tolerances were calibrated against measured normal locomotion and are
  engineering estimates, recorded in the descriptor table.
- During interactive harness runs the lab window exited cleanly (code 0) a few
  times without a reproducible trigger; it never occurred in direct runs or
  automation mode. The automation mode removes the key-injection path that was
  involved.
- One intermittent metric is left at WARN by design: sprint cadence reaches
  physiologically plausible joint speeds near the warning band.

## v0.10.0 — Engineering Infrastructure: Laboratory Diagnostics Toolchain — 2026-12-23

### Purpose

Improve the engineering infrastructure of the Character Laboratory rather than
the character itself. Every diagnostic added in this milestone is a reusable
tool: a layer registry, a frame profiler, typed mesh/skeleton/animation
diagnostics, a generic property inspector, a session recorder, and a
diagnostic report exporter. Biomechanics, procedural modeling, and body
proportions were not modified.

### Added source files

- `src/DebugLayers.hpp` / `.cpp` - reusable overlay layer registry. Each layer
  has a stable id, label, shortcut key, and enabled flag; the registry
  dispatches shortcuts and enumerates layers for the UI. Adding an overlay is
  one table entry plus one draw hook, not a new boolean in the composition
  root.
- `src/FrameProfiler.hpp` / `.cpp` - per-frame CPU section timing (Update,
  Presentation, Scene 3D, UI) through `ScopedProfileTimer`, plus frame time,
  FPS, mesh build time, and a draw-call field. Values are exponentially
  smoothed for stable readouts; it owns no rendering state.
- `src/PropertyInspector.hpp` / `.cpp` - generic typed live-edit property list
  (float/int/bool) with groups, selection, stepped and fine adjustment,
  clamping, and reset-to-default. The UI renders it; the owning system keeps
  its own values.
- `src/LabSessionRecorder.hpp` / `.cpp` - records synthesized `LabPose` frames
  with their deltas, replays them frame by frame, tracks duration/progress, and
  saves/loads sessions as text. Recordings are presentation inputs, not
  gameplay state.

### Extended engine diagnostics

- `CharacterDebugJoint` now exposes both the local and world transform, so the
  skeleton page can show a joint's local position/rotation and its world
  position.
- `CharacterDebugFrame` gained `CharacterMeshDiagnostics` (mesh/vertex/triangle
  and index counts, degenerate triangles, invalid indices, zero-length
  normals, bounds, build time) and `CharacterAnimationDiagnostics` (state,
  phase, blend weights, guard pressure/break, gait phase, animation time,
  combat intent weights, root position/velocity/facing).
- `CharacterPresentation::AnalyzeMeshes` validates generated topology and
  measures real mesh generation time around `CreateResources`.
- `PartIdName` maps part ids to readable names for reports and the joint page.

### Laboratory UI

- `CharacterLabUi` was rewritten as a page-based developer inspector with seven
  pages: Body, Motion, Skeleton, Animation, Performance, Properties, Session.
  The left rail is generated from the debug layer registry.
- The header shows state, phase, pause, turntable, and FPS. The footer help
  lists every binding including the new developer keys.
- `ExportLaboratoryReport` writes a timestamped markdown report (environment,
  pose, camera, mesh diagnostics, skeleton, animation, performance, layers,
  body definition) into `reports/`.

### Controls added

- `Tab` - cycle inspector page.
- `[` / `]` - select previous/next joint.
- `F5` - export diagnostic report.
- `F6` - start/stop recording.
- `F7` - play/stop recording playback.
- `F8` - save recording to `recordings/session.labrec`.
- `F9` - load that recording.
- Properties page - `Up/Down` select, `Left/Right` adjust (`Shift` fine),
  `Backspace` reset to default.

### Mandatory Smoke Test Validation Pass

Clean build from an empty `build/` directory: 31/31 targets, zero warnings
with `-Wall -Wextra -Wpedantic`. Runtime checks used a scripted PowerShell
harness (`keybd_event` input, client-area screen capture, MD5 hashes of cropped
regions). All 22 checks passed:

| Check | Method | Result |
| --- | --- | --- |
| Launch and character visible | Full-screen capture inspection | Pass - full character in the studio, no sliver/artifact |
| Pause freezes the character | Turntable off, pause, two captures ~0.9 s apart | Pass - identical viewport hashes |
| Bones overlay toggles | `B` on/off, hash comparison | Pass - changes on, restores exactly off |
| Wireframe overlay toggles | `W`, hash comparison | Pass - viewport changes |
| Inspector page switching | `Tab`, panel hash comparison | Pass - panel content changes |
| Joint selection | `]` on the Skeleton page | Pass - selected joint readout changes |
| All seven pages render | Cycle every page | Pass - no crash |
| Camera presets | `V` then `R` | Pass - view changes, reset changes it again |
| Property live editing | Down/Right, then Backspace/Up | Pass - value changes, reset restores identical panel |
| Session recording | `F6` record 2 s, `F6` stop, `F8` save | Pass - `recordings/session.labrec` (14 KB) |
| Session load and playback | `F9` then `F7` | Pass - playback ran without crash |
| Diagnostic report | `F5` | Pass - `reports/lab_report_<timestamp>.md` written |
| Screenshot capture | `P` | Pass - new timestamped PNG |
| No crash | Process still alive after all input | Pass |
| Graceful shutdown | Window close message | Pass - exit code 0 |
| Game regression | `W` movement, `Tab` sheet, `F3` overlay, `Esc` | Pass - all four, exit code 0 |

Note: synthetic arrow-key events require `KEYEVENTF_EXTENDEDKEY`; this is a
harness detail, not an application behavior.

### Verification status

- **Verified**: debug layers, profiler readouts, mesh diagnostics, skeleton
  diagnostics with joint selection, animation diagnostics, property inspection
  and live edit, session recording/save/load/playback, report export,
  screenshot capture, pause stability, camera presets/reset, page cycling, and
  the game front-end regression listed above.
- **Implemented, not verified this pass**: mouse-drag orbit/pan in the lab
  (verified in v0.9.0; this pass exercised the same camera update path through
  presets and the turntable). Draw-call counting reports `n/a` because rlgl
  does not expose it. GPU timing requires timer queries and is tracked in
  `ENGINE_TASKS.md`.
- **Designed only**: a binary/versioned recording format and deterministic
  replay across code changes. The current text recording is a lab regression
  aid, not a replay guarantee.
- **Production Ready**: not claimed. These are development tools in the lab
  front end; none of them ship in the game target.

### Known limitations

- The profiler measures CPU sections only; GPU time is not exposed by
  raylib/rlgl.
- Draw-call count is unavailable from the current backend and is shown as
  `n/a`.
- The property inspector is keyboard driven; there is no text entry or slider
  widget.
- Session playback restores recorded poses and deltas but does not restore
  camera, layer, or property state.
- A full lab-quality mesh rebuild costs ~16 ms (Body page build time); this is
  acceptable in a tool, not in gameplay.
- The developer inspector does not scroll freely; its layout targets the
  960x600 minimum window.

## v0.9.0 — Character Laboratory Studio Overhaul & Stabilization Pass — 2026-12-23

### Purpose

Turn the Character Laboratory into a practical engineering studio for
developing, inspecting, debugging, and validating character technology. This
milestone is tooling and presentation only: no gameplay systems, combat logic,
progression rules, talents, quests, or world content were added.

### Added source files

- `src/OrbitCamera.hpp` / `.cpp` - reusable engineering orbit camera with
  damped orbit/pan/zoom, framed presets, focus smoothing, and a ground-height
  guard.
- `src/CharacterLabPreview.hpp` / `.cpp` - preview state machine that
  synthesizes `PlayerRenderSnapshot` and `CombatPresentationInput` with ramped
  speed, damped root rotation, a phased jump timeline, and looping combat
  events.
- `src/CharacterLabUi.hpp` / `.cpp` - panel-based laboratory HUD: preview
  catalog, inspection toggles, camera readout, developer inspector, help bar,
  and orientation gizmo.

`src/CharacterLabMain.cpp` is now a composition root rather than a monolithic
prototype.

### Laboratory presentation

- Replaced the flat plane + `DrawGrid` with a studio floor: 1 m minor grid,
  5 m major grid, colored X/Z axes, staged measurement rings, and a soft
  horizon glow.
- Added a vertical gradient backdrop and a restrained vignette.
- Raised lab mesh quality above gameplay defaults (limb 24, torso 28, cloth 14,
  sphere 22/30, boots 18, shadow 32) because the laboratory is an inspection
  surface, not a performance target.
- Added a supported minimum window size of 960x600 and responsive panel
  layouts (compact inspector and tool rail under constrained height).

### Camera

- `OrbitCamera` owns yaw/pitch/distance targets and exponentially damped
  current values, a world-space pan offset with vertical limits, and a smoothed
  focus.
- Orbit with LMB drag, pan with RMB drag, zoom with the wheel.
- Six framed presets (Three-Quarter, Front, Right, Back, Left, Top) cycled with
  `V`; `R` resets.
- Camera height is clamped above the floor; the focus follows the character's
  jump height with damping.
- Auto-orbit turntable remains available through `T`.

### Preview motion

- Speed now ramps toward each state's target with separate acceleration and
  deceleration responses instead of snapping.
- Root rotation is damped toward a turning target: walk/run sweep through a
  turning arc, idle sways subtly, and every state transition keeps inertia.
- Jump is a phased timeline: anticipation, rise, apex, fall, landing, recovery.
  Vertical speed is synthesized so the existing landing blend receives a real
  descent velocity.
- Guard impact, stagger, and dodge cycle continuously so sustained previews
  keep exercising the combat presentation.
- Motion state, phase label, speed, facing, and grounded state are exposed to
  the UI.

### Laboratory UI and tools

- Panel layout: header with state/phase/turntable/FPS, left tool rail, right
  developer inspector, center viewport, footer help.
- Preview catalog with active-state highlighting.
- Inspection toggles: bones, joints, axes, wireframe, balance, channels,
  inspector, help.
- Developer inspector: joint count and span, unique-mesh budget (meshes,
  vertices, triangles), body proportions, mesh quality, motion state, support
  distribution, center of mass, locomotion phase, motion channels, and camera
  readouts.
- `Space` pauses the preview and presentation updates while the camera and UI
  remain live; changing preview state resumes.
- `P` saves a timestamped screenshot into `screenshots/` (creates the directory
  if missing).
- `U` hides the 2D HUD for an unobstructed character view.
- `W` toggles wireframe rendering for the character only.
- Orientation gizmo shows world X/Z relative to the camera.
- System UI typography through `UiFonts`; a 12 px atlas was added for compact
  panel text.

### Debug visualization

- Bone lines and joint markers use a continuous blue-to-gold gradient across
  the body hierarchy.
- Axes are drawn only at key joints (root, pelvis, chest, head, hands, feet) to
  keep the view readable.
- Balance view adds a support-center marker, a center-of-mass plumb line, and a
  ground projection point.
- Joint-space bounding box visualizes the posed skeleton extents.
- Ground facing arrow visualizes root orientation.
- `BodyMechanicsState` support, center of mass, locomotion phase, and all six
  motion channels are exposed through the inspector.

### SERIUS reference evaluation

Studied `C:\Users\HP\Desktop\SERIUS` (Three.js character laboratory plus a C++
foundation).

Adopted:
- Mesh-budget readouts in the inspector (unique meshes / vertices /
  triangles).
- Wireframe inspection toggle.
- The studio layout spirit (preview catalog, inspector, help) and the
  orbit/pan/zoom input convention.

Adapted rather than copied:
- SERIUS expresses proportions as ratios of a single body height. GAME NEW
  already has a richer `CharacterDefinition` with independent proportion
  multipliers and mesh quality, so the ratio model was not adopted; the lab
  exposes the existing definition instead.
- SERIUS's C++ foundation is largely placeholder code that cannot compile as
  written and defers verification to the engine team. GAME NEW's
  `CharacterBuilder`/`CharacterPresentation` remain canonical.

Deferred:
- T-pose/A-pose/default pose presets require a presentation bind-pose override.
- Floor measurement markers beyond the grid; the grid, joint bounding box, and
  joint-span readout cover the immediate measurement need.

### Bug-fixing verification pass

| Issue | Root cause | Fix | Verification |
| --- | --- | --- | --- |
| Character rendered as a thin, fragmented sliver | The rewritten lab draw path dropped `ClearBackground`; the 2D backdrop writes color but not depth, so every frame was depth-tested against the previous frame | Clear color and depth at the start of every frame before the backdrop | Running lab renders the full character; pause-frame pixel hashes are stable |
| Pause behavior unverified | Preview and presentation updates were unconditional | One gated update block; camera and UI update outside it | Paused viewport hashes identical over 1.2 s; camera drag changes the hash while paused; resuming changes it again |
| Wheel sampled twice in the game loop | UI input sampling was added on top of the existing `SampleInput` wheel read | `SampleInput` receives the already-sampled wheel delta | Game builds clean; wheel zoom still works in the running game |
| Cursor label could disagree with effective state | HUD read the lock preference while the sheet forces the cursor free | Draw the HUD from the effective lock state | Code-path review; the sheet covers the HUD, so not separately visible |
| Layout recomputed twice per frame | `HandleInput` and `Draw` each called `UpdateLayout` | Layout cached by screen size and recomputed only on resize | Lab and game still lay out correctly; resize test at 1000x600 |
| Inspector content clipped at smaller windows | Fixed row metrics and no scrolling | Compact typography under 540 px canvas height; redundant camera rows removed; tool rail compacted; minimum window size 960x600 | Resize test at 1000x600 shows all inspector sections |
| Left panel could draw outside its panel | No clipping on the custom-drawn rail | Scoped scissor around rail content | Default and compact captures |
| Help text could spill into the inspector | No clipping on the help bar | Scoped scissor around the help bar | Default and compact captures |
| Overlay wheel scrolling depended on hover while the cursor was locked | A locked cursor reports a virtual position, so hover hit-testing could never reach the overlay | A visible overlay consumes the wheel directly; camera zoom is suppressed while it is open | Overlay scrolls in the running lab |
| Attribute summary clipped with proportional font | Fixed character-count wrapping | Wrap by measured text width using `UiCanvas::MeasureText` | F3 overlay shows all attributes across two lines |
| Screenshot files overwritten between runs | Per-run counter only | Timestamped filename plus counter; `screenshots/` created on demand | `P` produced a timestamped file in the running lab |
| Dead camera state/accessors and model fields | Iterative refactors left `OrbitCamera::focus_`, `Focus()`, and `LabUiModel::cameraFocus` unused | Removed | Clean `-Wall -Wextra -Wpedantic` build |
| Experimental diagnostic code | Temporary cube/axes/markers, `LABDBG`/`LABPROJ` logs, and a `materialBrightness` experiment were used to isolate the depth bug | Fully removed; brightness experiment reverted | Grep finds no diagnostic identifiers; clean build |
| Unused vignette warning during isolation | Vignette temporarily disabled | Re-enabled after the root cause was found | Clean build |

### Verification summary

- Clean MSYS2 UCRT64 GCC 16.2.0 build with CMake, Ninja, and raylib.
- `-Wall -Wextra -Wpedantic`: zero compiler warnings.
- Character Laboratory launched and inspected by direct screen capture:
  - Full character renders in the studio.
  - Preview states were exercised with no crash; jump, guard, dodge, and
    camera presets were visually inspected.
  - Camera presets, orbit, pan, and zoom work.
  - Pause freezes the character while camera and UI remain responsive (pixel
    hash comparison).
  - Wireframe and all inspection toggles work.
  - Inspector shows live joint, mesh-budget, proportion, motion, support,
    center-of-mass, channel, and camera data.
  - Screenshot tool writes a timestamped capture.
- Game front end re-checked: `Tab` sheet, wheel zoom, and `W` movement still
  work after the input and layout cleanup.

### Known limitations

- No interactive body-proportion editor UI yet; `CharacterPresentation::Rebuild`
  exists as the prepared resource boundary.
- No bind-pose (T/A/default) override; previews use the animation stack.
- No floor measurement markers beyond the grid, bounding box, and span readout.
- The UI is mouse driven for panel selection; no keyboard focus navigation.
- The developer inspector has no free scrolling; it is sized for the supported
  minimum window.

## v0.8.0 — Gameplay Context Layer & Modular UI Framework — 2026-12-23

### Purpose

This milestone establishes the permanent gameplay context framework that
future RPG systems will populate: character data, attributes, cultivation,
talents, equipment, relationships, factions, conditions, and developer
inspection. It adds no gameplay mechanics, combat logic, cultivation rules,
talent effects, quests, or progression calculations. The UI framework presents
context data; it does not own or mutate it.

### Added source files

- `src/GameplayTypes.hpp` / `.cpp` - shared domain ids and elemental vocabulary.
- `src/AttributeContext.hpp` / `.cpp` - attribute enum, metadata table, layered
  attribute values, vitals, and mental state.
- `src/CultivationContext.hpp` / `.cpp` - realm ladder, stages, bottlenecks,
  experience, cultivation method, dantian, and meridian data.
- `src/TalentContext.hpp` / `.cpp` - talent categories and records, bloodlines,
  constitutions, and affinity profiles.
- `src/CharacterContext.hpp` / `.cpp` - full character aggregate and enum name
  helpers.
- `src/GameplayContext.hpp` / `.cpp` - session-level character ownership and the
  development fixture.
- `src/UiFramework.hpp` / `.cpp` - theme, injected input state, and clipped
  immediate-mode canvas helpers.
- `src/GameplayPanels.hpp` / `.cpp` - panel catalog, registry, and the fifteen
  built-in panel renderers.
- `src/GameplayUi.hpp` / `.cpp` - character sheet window, sidebar navigation,
  scrolling, and the developer inspector overlay.

### Gameplay context

- Added stable domain ids (`CharacterId`, `FactionId`, `ItemId`, `TalentId`,
  `TechniqueId`, `StatusEffectId`) with `kInvalidGameplayId`.
- Added the shared `ElementId` vocabulary.
- `GameplayContext` owns registered characters in stable-reference storage and
  tracks the locally controlled character. The player character cannot be
  removed; adding a duplicate id returns the existing context.
- Added `SeedDevelopmentCharacter`, an explicit development fixture. It fills
  one character with representative data so every panel and inspector can be
  exercised before real gameplay systems exist. It is sample content, not
  gameplay logic.

### Character context

- `CharacterContext` aggregates identity, attributes, vitals, cultivation,
  talents, movement, combat, equipment, inventory, relationships, faction,
  reputation, titles, achievements, conditions, status effects, traits,
  techniques, skills, journal, statistics, dantian, and meridians.
- `AttributeSet` layers base values with additive modifiers and multipliers:
  `(base + additive) * (1 + multiplier)`, clamped to zero.
- Attribute metadata (display name, abbreviation, description, category,
  default value) lives in one table; UI never hardcodes attribute labels.
- Realm, stage, bottleneck, meridian, dantian, talent, affinity, equipment,
  relationship, condition, and trait vocabularies each have a single name
  helper.
- The aggregate is pure data: no rendering, input, simulation, or UI code
  enters the context layer.

### UI framework

- Added `UiTheme` with palette, font sizes, spacing, and row metrics.
- Added `UiInputState`; the canvas never polls input devices.
- Added `UiCanvas`, a clipped top-down drawing helper with headings, sections,
  dividers, rows, progress bars, list items, and allocation-free word wrapping.
- Panels are registered as `GameplayPanelDescriptor` entries with id, title,
  category, developer-only flag, and a draw function. Panels receive an
  immutable `GameplayUiView` and a canvas; they cannot own or mutate gameplay
  state.
- Added fifteen panels: Character, Status, Attributes, Cultivation, Talents,
  Inventory, Equipment, Techniques, Skills, Journal, Relationships, Faction,
  Statistics, Debug, and Developer Inspector, grouped into Overview,
  Progression, Arsenal, World, and Diagnostics.
- `GameplayUi` renders the character sheet with header summary, categorized
  sidebar, scrollable content, scrollbar, and footer hints.
- Added the standalone `F3` developer inspector overlay with cultivation, qi,
  attribute, status-effect, talent, equipment, motion, combat, and condition
  readouts. It is separately scrollable and suppresses camera zoom while
  visible.

### Typography

- Added `UiFonts`, a construction-time owner for the platform system UI font at
  the four interface text sizes (14/16/18/22 px). It prefers Segoe UI on
  Windows, SF Pro on macOS, and Noto Sans/Inter/Roboto/DejaVu Sans on Linux,
  with a raylib default-font fallback when no system face is present.
- All gameplay UI, HUD, preview legend, and Character Laboratory text now draw
  through `DrawTextEx` with the system font instead of raylib's default bitmap
  font.
- Attribute-summary wrapping now breaks by measured text width so proportional
  font metrics cannot clip the last column.
- Layout, panel behavior, key bindings, and gameplay are unchanged.

### Integration

- `main` owns `GameplayContext` and `GameplayUi` alongside the existing
  subsystems.
- `Tab` toggles the character sheet; `F3` toggles the developer overlay.
- Opening the sheet releases the cursor and suppresses gameplay input; closing
  it restores the previous cursor-lock preference.
- UI draws after world and HUD rendering and reads the current
  `PlayerRenderSnapshot`, `CombatPresentationInput`, and `CharacterDebugFrame`.
- No subsystem gained a back-channel from UI to gameplay.

### Verification

- Clean MSYS2 UCRT64 GCC 16.2.0 build with CMake, Ninja, and raylib.
- `-Wall -Wextra -Wpedantic`: zero compiler warnings.
- Launched `wuxia_traversal.exe` and verified by direct screen capture:
  - `Tab` opens and closes the character sheet.
  - Sidebar clicks switch panels; the wheel scrolls panel content.
  - Every one of the fifteen panels rendered without a crash.
  - `F3` renders the developer inspector overlay.
  - The Debug panel shows the live player snapshot, combat presentation
    input, and movement/combat context.
  - The Developer Inspector shows realm, stage, attributes, qi, status
    effects, talents, equipment, motion state, combat state, and conditions.
  - Closing the sheet and holding `W` still moves the character, so the input
    capture policy does not leak into normal gameplay.
  - System-font typography verified in the character sheet, HUD, preview
    legend, F3 overlay, and Character Laboratory.

### Known limitations

- The context is populated by a development fixture; no gameplay system yet
  produces or mutates it.
- Cultivation, talents, attributes, and equipment have data definitions only;
  no rules or effects are implemented.
- The UI is mouse driven. Keyboard panel navigation is not implemented.
- The UI font loads the ASCII glyph set only; localized CJK or other non-ASCII
  text needs an explicit codepoint set.
- The UI is mounted in the game front end only; the Character Laboratory does
  not yet host it.
- No save/load, localization, or automated UI tests.

## v0.7.0 — Character Technology Platform & Lower-Body Correction — 2026-12-23

### Purpose

This milestone treats the Character Laboratory as an official engine tool and
the Character Builder as the permanent humanoid graph for all future character
technology. It also corrects lower-body presentation so the legs and boots are
visible and the airborne pose no longer continues a running gait.

### Platform architecture

- Added `BodySegmentRole` metadata to every part definition: Root, Pelvis,
  Torso, Head, Arm, Hand, Leg, Foot, Garment, or Accessory.
- Added an `AttachmentPoint` graph with stable IDs for both hands, head, back,
  and hips, ready for weapons, hair accessories, cloth anchors, or equipment.
- `CharacterRigLayout` now owns both the articulated part array and attachment
  points, making it a reusable body graph rather than a mesh list.
- `CharacterBuilder` assigns roles and attachment points after applying body
  proportions.
- The Character Laboratory is now documented and structured as a permanent
  development front end rather than a prototype.

### Lower-body readability

- Removed the remaining long hip panels and hem mesh from the visual body.
- Kept only the short hip wrap and waist sash around the pelvis.
- Increased contrast between trousers, joint wraps, and boots.
- Boots now use a warm leather tone distinct from the dark trousers.
- Knee and ankle wraps are visually lighter so joint locations read clearly.

### Knee and jump mechanics fix

- Corrected knee flexion sign so knees bend backward under load and swing
  instead of hyperextending forward.
- Applied the corrected flexion direction to locomotion, landing, ready,
  guard, evade, stagger, guard-break, and impact poses.
- Suppressed locomotion gait advance while airborne.
- Suppressed arm and leg gait swings as the air blend rises.
- Replaced asymmetric airborne hip offsets with a balanced tuck.
- Suppressed support/swing foot-roll terms while airborne.
- The jump now presents a coherent takeoff/air/landing shape rather than a
  running cycle with feet kicked forward.
- Replaced the scaled-cylinder contact shadow with flat, layered triangle-fan
  ellipses. The shadow now has no side volume, uses a smaller default radius and
  lower opacity, and fades completely with air height.
- Removed the obsolete shadow mesh from `CharacterBuilder`/`Resources`; shadow
  segments remain configurable through `MeshQuality`.

### Build verification

- Clean MSYS2 UCRT64 GCC 16.2.0 build with CMake, Ninja, and raylib.
- `-Wall -Wextra -Wpedantic`: zero compiler warnings.
- Both `wuxia_traversal.exe` and `character_lab.exe` launched without a MSYS2
  PATH override and shut down cleanly.
- Runtime logs contained no raylib warnings or errors.

## v0.6.0 — Character Laboratory & Procedural Body Builder — 2026-12-23

### Purpose

This milestone promotes the character from a one-off player implementation to
a permanent Character Laboratory and a reusable procedural humanoid builder.
Gameplay movement, collision, physics, input interpretation, camera behavior,
and combat logic are unchanged.

The character presentation budget is intentionally raised from ultra-minimal to
a medium-weight production target: smoother procedural meshes, more articulated
detail, and engineering visualization take priority over premature triangle
minimization.

### Added source files

- `src/CharacterDefinition.hpp` - structured body proportions and mesh-quality
  parameters.
- `src/CharacterBuilder.hpp` / `src/CharacterBuilder.cpp` - single source of
  truth for the humanoid part layout and procedural mesh recipes.
- `src/CharacterLabMain.cpp` - dedicated Character Laboratory front end.

### Character Builder

- Moved the stable semantic part contract, mesh slots, color roles, and rig
  layout out of `CharacterPresentation.cpp` into `CharacterBuilder`.
- Added `CharacterDefinition` with editable proportions for head, neck,
  shoulders, chest, waist, pelvis, arms, legs, hands, feet, joints, and limb
  thickness.
- Added `MeshQuality` controls for limb/torso/cloth/boot/shadow segments and
  sphere rings/slices.
- `CharacterBuilder` now generates both the part layout and every procedural
  mesh. `CharacterPresentation` consumes the builder instead of owning a
  hardcoded body table.
- Proportion adjustments preserve ankle ground reach while stretching the leg
  chain.

### Character Laboratory

- Added a separate `character_lab` executable and a shared `wuxia_engine`
  static library used by both the game and the laboratory.
- The lab provides:
  - Idle, walk, run, jump, guard, guard-impact, stagger, and dodge previews.
  - Automatic turntable and free orbit camera.
  - Body hierarchy lines, joint markers, body axes, center-of-mass/support
    visualization, and motion-channel readouts.
  - Toggleable engineering overlays and help.
- Added `CharacterDebugFrame`, filled during presentation draw and exposed as a
  read-only engineering view. It contains joint world transforms, parent links,
  body mechanics state, center-of-mass marker, and foot support markers.
- The lab is presentation-only and does not instantiate gameplay simulation.

### Presentation improvements

- Increased mesh topology through structured quality parameters while keeping
  shared procedural mesh types.
- Preserved the articulated mannequin foundation: distinct head, neck, chest,
  abdomen, pelvis, upper arms, forearms, hands, thighs, shins, feet, and joint
  caps.
- Lower-body articulation remains visible with short clothing layers.
- Debug overlays consume presentation transforms without reaching into private
  animation state.

### Build architecture

- Split the build into:
  - `wuxia_engine` static library containing shared engine/presentation code.
  - `wuxia_traversal` gameplay front end.
  - `character_lab` development front end.
- Warning policy applies to the library and both executables.
- Static GCC/C++ runtime linkage and raylib/glfw DLL staging apply to both
  executables.

### Build verification

- Clean MSYS2 UCRT64 GCC 16.2.0 build with CMake, Ninja, and raylib.
- `-Wall -Wextra -Wpedantic`: zero compiler warnings.
- Both `wuxia_traversal.exe` and `character_lab.exe` launched from `build/`
  without a MSYS2 PATH override and shut down cleanly.
- Runtime logs contained no raylib warnings or errors.

## v0.5.0 — Procedural Reference Body — 2026-12-23

### Purpose

This milestone establishes the permanent articulated presentation body. It is a
modeling milestone only: locomotion, combat presentation, animation polish,
gameplay, collision, physics, input, and camera behavior were not changed.

### Character modeling improvements

- Expanded the rigid-part hierarchy to 51 parts with separate geometry for:
  - Head, neck, chest, abdomen, and pelvis.
  - Left/right upper arms, forearms, hands, thighs, shins, and feet.
  - Readable elbow, knee, and ankle joint caps.
  - Distinct shoulder masses and hip articulation.
- Added dedicated `Abdomen` and `PelvisBody` lofted meshes.
- Reworked the chest volume for broad shoulders and a tapered waist.
- Reworked the pelvis and abdomen as separate volumes rather than one continuous
  torso mass.
- Increased lower-body limb thickness, knee/ankle readability, and boot size.
- Widened shoulders while narrowing the waist and keeping the hips defined.
- Removed the long flared skirt/cone and wide sleeve volumes from the body.
- Replaced lower-body coverage with short hip bands and cloth panels that end
  well above the knees, leaving thighs, knees, calves, ankles, and boots visible.
- Shortened hair and sash elements so they do not dominate the mannequin.
- Added warm joint wraps and wrist wraps to separate adjacent segments visually.
- Removed unused mesh slots and the primitive sleeve/cone generation paths.

### Architecture

- `CharacterPresentation` remains the sole owner of the body hierarchy,
  procedural mesh resources, and presentation state.
- Added body parts as static hierarchy entries; no animation formulas were
  added or refined in this milestone.
- Reused the existing `ProceduralMeshBuilder`, shared mesh slots, scale-isolated
  joint transforms, and `BodyMechanicsState` boundary.
- No new gameplay or camera dependencies were introduced.

### Build verification

- Clean MSYS2 UCRT64 GCC 16.2.0 build with CMake, Ninja, and raylib.
- `-Wall -Wextra -Wpedantic`: zero compiler warnings.
- Standalone runtime launch/shutdown and runtime log checks were repeated after
  the modeling changes.

## v0.4.0 — Locomotion Biomechanics Foundation — 2026-12-23

### Purpose

This presentation-only milestone replaces the locomotion layer's direct gait
formulas with a reusable body-mechanics analysis and segment-role synthesis
pipeline. Gameplay simulation, movement rules, collision, physics, input
interpretation, and camera behavior are unchanged.

### Locomotion presentation improvements

- Added continuous support distribution between legs, swing/support weights,
  vertical load, weight shift, center-of-mass signals, propulsion, braking,
  anticipation, follow-through, and recovery.
- Slow movement, normal traversal, and sprint now emerge from continuous
  mechanical loads and blends rather than discrete pose switches.
- Movement initiation produces anticipation, stopping preserves follow-through
  before recovery, and gait cadence scales between slow and sprint styles.
- Idle retains breathing, weight shift, and a cultivation-ready posture.

### Biomechanics architecture additions

- Added `src/Biomechanics.hpp` / `src/Biomechanics.cpp`.
- Introduced immutable stage data:
  - `BodyMechanicsInput` for local velocity, acceleration, gait, posture and
    breathing signals.
  - `BodyMechanicsState` for normalized center-of-mass, support, swing,
    momentum, anticipation, recovery and twist outputs.
  - `MotionChannels` for Locomotion, Balance, Momentum, Recovery, Breathing and
    Look.
- Added reusable solver stages for support distribution, balance, momentum,
  propulsion/braking, anticipation/follow-through/recovery, and channel
  assembly.
- Added `BiomechanicsFilter`, a temporal-coherence stage that owns its own
  filtered mechanics state and smooths support, swing, center of mass,
  propulsion, braking, anticipation, follow-through, recovery, torso twist, and
  motion channels without mutating the raw analysis.
- Added mechanical body roles in `CharacterPresentation`:
  - Pelvis: movement driver and weight transfer.
  - Chest: posture stabilization and pelvis compensation.
  - Head: orientation preservation and motion damping.
  - Shoulders: momentum distribution.
  - Arms: counterbalance and momentum absorption.
  - Legs: propulsion, support and swing clearance.
  - Feet: ground interaction, toe-off and heel strike.
- Roles consume the immutable `BodyMechanicsState`; parent rotations are read by
  later roles so compensation propagates through the body.

### Configuration additions

- Added `LocomotionBiomechanicsConfig` under `CharacterPresentationConfig` for:
  - Pelvis drive, chest stabilization, head orientation, shoulder momentum,
    arm counterbalance and leg propulsion.
  - Foot planting, toe-off, heel strike, support compression and swing clearance.
  - Anticipation, follow-through, recovery, momentum and balance response.
  - Acceleration/velocity references, balance and momentum weighting.
  - Slow/sprint cadence scaling, idle weight shift and breathing transfer.
  - Support, mechanics, channel, and twist temporal response rates.

### Architectural changes

- `CharacterPresentation` no longer treats locomotion as one monolithic formula.
  It performs biomechanics analysis, role synthesis, then existing combat,
  additive, balance, momentum, impact and secondary-motion layers.
- `Biomechanics` owns no persistent state and cannot modify character or
  gameplay state. It consumes immutable input and returns immutable analysis.
- The same `BodyMechanicsState` and motion channels can be consumed by future
  combat, weapon, cultivation or hit-reaction solvers without replacing the
  locomotion architecture.

### Build verification

- Clean MSYS2 UCRT64 GCC 16.2.0 build with CMake, Ninja and raylib.
- `-Wall -Wextra -Wpedantic`: zero compiler warnings.
- Standalone launch from `build/` with no MSYS2 PATH override: window opened and
  shut down gracefully.
- Runtime log: no raylib warnings or errors.

## v0.3.0 — Layered Combat Presentation & Preview Framework — 2026-12-23

### Purpose

This presentation-only milestone extends `CharacterPresentation` into a
layered combat presentation framework and adds a development preview event
source. Gameplay movement, collision, physics, input interpretation, camera
behavior, damage, AI, and networking are unchanged.

### Presentation improvements

- Added a cultivation-inspired ready stance with sunk hips, open torso, lead
  and rear arm asymmetry, and continuous breathing.
- Added explicit presentation layers in this order:
  1. Base locomotion.
  2. Combat intent.
  3. Additive pose (breathing and idle micro-motion).
  4. Balance.
  5. Momentum.
  6. Impact.
  7. Secondary cloth/hair motion.
- Added procedural guard, guard impact, guard break, guard recovery,
  guard-to-evade, attack anticipation/follow-through, evade, recovery, and
  stagger postures.
- Added velocity- and acceleration-driven balance offsets, hip
  counter-shifting, torso lean, head stabilization, and ankle compensation.
- Added a damped impact spring driven by impact direction and magnitude.
  Guard absorption, guard-broken recoil, airborne state, and stagger intent
  change how the same impact is expressed.
- Extended cloth, sleeve, sash, and hair response with impact and velocity
  influence.

### Combat intent model

- Added `CombatIntent`: Ready, Guard, Attack, Evade, Recovery, Stagger.
- Added `CombatPresentationInput` with guard strength, action phase, action
  intensity, and an `ImpactPresentation` event.
- The model is presentation-only. Future gameplay combat can feed it, but it
  cannot determine combat outcome.

### Preview framework

- Added `src/CombatPreview.hpp/.cpp` with `CombatPreviewController`.
- The preview controller replaces a future combat system only for visual
  iteration. It emits the same `CombatPresentationInput` interface and never
  touches `Player`, `CollisionWorld`, camera, or gameplay state.
- Configurable preview keys cover guard toggling, guard impact, guard break,
  guard recovery, guard-to-evade, dodge, stagger, recovery, directional impact,
  light/heavy impact, stagger impulse, balance loss, and overlay visibility.
- Added a developer overlay showing the active preview bindings and guard
  state.

### Configuration additions

- Added `CultivationMotionConfig` under `CharacterPresentationConfig` for
  posture intensity, breathing, garment responsiveness, stride exaggeration,
  sprint posture, landing recovery, dodge pose, idle motion, ready-stance shape,
  and locomotion style scaling.
- Added `CombatPresentationTuning` for intent/action smoothing, guard bracing,
  attack phase shaping, evade/recovery/stagger amplitudes, impact spring
  parameters, momentum, balance, and secondary motion.
- Added `CombatPreviewConfig` for isolated developer key bindings, impact
  magnitudes, and action durations.

### Architectural changes

- `CharacterPresentation` now owns combat intent weights, impact spring state,
  guard pressure/broken blends, velocity history, and smoothed acceleration in
  addition to locomotion and indexical animation blends.
- Added a second `Update` overload that accepts `CombatPresentationInput`.
  Existing callers still compile through the original overload.
- `CombatPreviewController` is owned by `main` and acts as a temporary event
  source; `CharacterPresentation` does not know whether events came from
  preview, future combat, AI, or networking.
- Layer functions remain presentation-only free functions operating on a fixed
  pose array. No gameplay header or state is introduced into the layer stack.

### Build verification

- Clean MSYS2 UCRT64 GCC 16.2.0 build with CMake 4.5.2, Ninja 1.13.2, and
  raylib 6.2.0.
- `-Wall -Wextra -Wpedantic`: zero compiler warnings.
- Standalone launch from `build/` with no MSYS2 PATH override: window opened,
  ran, and shut down gracefully.
- Runtime log: no raylib warnings or errors.

## v0.2.0 — Character Presentation & Free-Look Camera — 2026-12-23

### Purpose

This milestone upgrades presentation only. Gameplay rules, movement mechanics,
collision behavior, environment geometry, environment lighting, and fixed-step
simulation are unchanged. The goal is a more readable, better-animated
third-person wuxia character and a modern free-look camera while preserving the
simulation/presentation boundary.

### Added source files

- `src/ProceduralMesh.hpp` / `src/ProceduralMesh.cpp` - reusable indexed mesh
  builder with lofted elliptical surfaces, ellipsoids, smooth averaged normals,
  and baked hemisphere shading. It owns no game state and produces raylib meshes
  at construction time only.

### New presentation systems

- `CharacterPresentation` now assembles a hierarchy of 49 transform nodes and
  nine shared procedural mesh types plus a contact-shadow disc instead of
  stacking raylib primitives.
- Smooth-shaded character surfaces come from shared indexed topology and
  per-vertex averaged normals. Vertex colors bake a soft hemisphere light so the
  default raylib shader shows curvature without a heavy custom shader.
- The character silhouette now includes a proportionally scaled head, layered
  hair cap and topknot bun, silver hairpin, hair tail, high collar, crossed
  lapels, tapered torso, waist sash with knot and ribbons, layered skirt and
  coat panels, wide articulated sleeves, cuffs, hands, articulated leg chains,
  shin geometry, and readable boots.
- Mesh reuse is intentional: head/hair/hands share an ellipsoid, limbs share a
  tapered spindle, sleeves share a flared tube, and clothing panels share a
  cloth strip. Future clothing and accessories can add mesh slots or parts
  without changing the animation contract.
- `CharacterPresentationConfig` now owns the primary idle, locomotion, air,
  dodge, landing, turn, skirt, sash, hair, and contact-shadow tuning.

### Procedural animation

- Idle breathing and weight shift.
- Walk and sprint gait with velocity-dependent phase.
- Counter-rotating torso, arm swing, elbow bend, hip swing, knee lift, and
  ankle compensation.
- Turn response derived from facing-angle change, without reading gameplay
  internals.
- Airborne tuck and sleeve lift.
- Landing squash and knee compression derived from the previous vertical
  velocity at the grounded transition.
- Dodge lean, sleeve sweep, skirt trail, and sash motion.
- All animation state remains local to `CharacterPresentation`; no animation
  value is written to `Player`.

### Camera improvements

- Free-look mouse input is captured continuously while the cursor is locked;
  holding a mouse button is no longer required.
- Cursor lock is enabled by default and can be toggled with a configurable key
  (`CameraConfig::cursorToggleKey`, default Left Alt).
- Initial cursor-lock mouse delta is discarded to prevent a startup camera
  snap.
- `CameraConfig` now includes pivot offset, shoulder offset, look-ahead
  framing, collision enablement, cursor policy, and the existing distance,
  pitch, sensitivity, smoothing, and collision parameters.
- The spring arm still pushes in immediately on obstruction and eases back out.

### UI

- The control hint now reflects free-look, the cursor toggle and lock state,
  jump, sprint, dodge, respawn, and quit.

### Architectural decisions

- Character rendering resources are hidden behind a private
  `CharacterPresentation::Resources` implementation owned by `unique_ptr`.
  Resource allocation happens during construction, not in the update loop.
- Procedural mesh generation is a reusable presentation utility, not a
  character-specific implementation detail.
- Animation drives joint rotations and cloth transforms through the existing
  parent-before-child hierarchy. Production gameplay still consumes only
  `PlayerRenderSnapshot`.
- The cursor lock state is presentation/input state owned by `main`, configured
  by `CameraConfig`; it never enters `Player`.

### Build verification

- Clean MSYS2 UCRT64 GCC 16.2.0 build with CMake 4.5.2, Ninja 1.13.2, and
  raylib 6.2.0.
- `-Wall -Wextra -Wpedantic`: zero compiler warnings.
- Runtime log check: no raylib warnings or errors after startup.
- Standalone launch from `build/` with no MSYS2 entries in PATH: window opened,
  remained responsive, and shut down normally.
- The executable still imports only Windows system libraries plus
  `libraylib.dll`; `glfw3.dll` and `libraylib.dll` remain staged beside it.

### Known limitations intentionally left

- The character remains a procedural rigid-part hierarchy, not a skeletal rig,
  animation graph, or IK system.
- Smooth shading is baked per vertex; there are no dynamic character lights.
- No equipment attachment sockets, cloth simulation, or animation events yet.
- No combat, targeting, interaction, inventory, AI, networking, save/load, or
  audio systems were added.

## v0.1.1 — Standalone Windows Runtime & Stability Hardening — 2026-12-23

### Purpose

This entry fixes the Windows double-click launch failures caused by missing
MinGW runtime DLLs (`glfw3.dll`, `libstdc++-6.dll`, `libgcc_s_seh-1.dll`, and
`libwinpthread-1.dll`) and hardens the runtime against invalid frame data and
direction vectors.

### Changed

- `CMakeLists.txt` now adds `-static-libgcc -static-libstdc++ -static` for MinGW
  executables. The GCC unwinder, C++ standard library, and winpthread runtime
  are linked into `wuxia_traversal.exe` instead of being loaded from PATH.
- Added a configurable `WUXIA_MSYS2_UCRT64_BIN` CMake cache path (default
  `C:/msys64/ucrt64/bin`) and a POST_BUILD staging step for the remaining
  dynamically linked runtime DLLs: `libraylib.dll` and `glfw3.dll`.
- `MathSmoothing.hpp` now provides `SafeNormalize`, which rejects zero-length
  and non-finite vectors before normalization.
- `Player` and `main` use `SafeNormalize` at every camera-relative or dodge
  direction normalization site. `CollisionWorld::Raycast` rejects non-finite
  direction lengths.
- Frame delta is capped at `0.05f` in the main loop, camera, procedural
  animation, and the fixed-timestep driver. This prevents a stalled frame from
  producing unbounded simulation catch-up or camera/spring instability.
- Added `R` as an instant respawn hotkey. `Player::Reset` restores the spawn
  transform and snaps to the courtyard ground, `CameraRig::Reset` reinitializes
  the spring arm, and `CharacterPresentation::Reset` clears animation blends.

### Verified

- Clean rebuild with MSYS2 UCRT64 GCC 16.2.0, CMake 4.5.2, Ninja 1.13.2, and
  raylib 6.2.0: zero warnings with `-Wall -Wextra -Wpedantic`.
- The executable's PE import table now contains only Windows system libraries
  plus `libraylib.dll`. `libraylib.dll` needs `glfw3.dll`; both are staged next
  to the executable. No GCC, libstdc++, or winpthread DLL imports remain.
- Standalone launch test from `build/` with no MSYS2 entries in PATH: the window
  opened, remained responsive, and closed normally.

## v0.1.0 — Movement & Camera Foundation — 2026-12-23

### Purpose

This milestone establishes the movement, collision, third-person camera, and
presentation foundation for a long-term wuxia action RPG. The goal is not a
playable game loop with content, but a deterministic traversal sandbox whose
interfaces can survive future combat, AI, networking, and save systems.

The milestone intentionally contains no combat, enemies, inventory, quests,
RPG progression, networking, save/load, scripting, or menu systems.

### Added source files

- `CMakeLists.txt` - C++17 build definition, raylib discovery with pkg-config
  fallback, warning policy, source ownership, and Windows DLL staging.
- `src/MathSmoothing.hpp` - reusable interpolation, exponential smoothing, angle
  damping, spring damping, vector helpers, and a bounded fixed-timestep clock.
- `src/CollisionWorld.hpp` / `src/CollisionWorld.cpp` - fixed-capacity static
  AABB storage plus cylinder overlap, ground probing, vertical movement
  resolution, and swept-sphere ray queries.
- `src/Player.hpp` / `src/Player.cpp` - data-driven character controller,
  simulation state ownership, coyote time, jump buffering, sprinting, dodging,
  stair stepping, platform collision, and interpolated render snapshots.
- `src/CameraRig.hpp` / `src/CameraRig.cpp` - spring-arm third-person camera with
  orbit damping, pitch limits, zoom smoothing, collision push-in, and smooth
  pull-out.
- `src/TraversalEnvironment.hpp` / `src/TraversalEnvironment.cpp` - immutable
  courtyard layout, collision construction, visual descriptors, ramps, stairs,
  platforms, narrow passages, camera-test obstacles, and atmospheric props.
- `src/CharacterPresentation.hpp` / `src/CharacterPresentation.cpp` -
  procedural wuxia character built from raylib meshes and a transform hierarchy,
  with mathematical idle, walk, sprint, air, dodge, and landing animation plus a
  grounded contact shadow.
- `src/SceneRenderer.hpp` / `src/SceneRenderer.cpp` - courtyard rendering with
  vertex-shaded stone, distance-based exponential mist, dawn sky treatment, and
  a restrained vignette.
- `src/main.cpp` - composition root, input sampling, camera-relative intent
  conversion, fixed-step simulation loop, render interpolation, and the explicit
  simulation/presentation pipeline.

### Implemented gameplay systems

- Camera-relative movement intent is converted to a world-space direction in the
  input adapter. The `Player` consumes only world-space intent and never reads
  camera state.
- Ground and air acceleration/deceleration with separate tuning.
- Walk and sprint speed targets.
- Directional dodge with a speed curve, cooldown, and configurable air-dodge
  policy.
- Jump with buffering, coyote time, variable jump height, and separate rise/fall
  gravity scaling.
- Automatic step-up for stairs and small ledges.
- Vertical platform landing, ceiling collision, and stair-descent ground snap.
- Smooth facing through shortest-path angle damping.
- Fixed 120 Hz simulation with render interpolation.

### Implemented engine and presentation systems

- Bounded fixed-timestep accumulator that drops excess catch-up time rather than
  spiraling.
- Immutable `PlayerRenderSnapshot` boundary between simulation and presentation.
- Fixed-capacity collision storage with no per-frame heap allocation.
- Sphere-cast spring arm for camera obstacle avoidance.
- Procedural character animation driven only by snapshot data and presentation
  smoothing.
- Atmospheric palette and fog treatment without external textures or heavy
  shader pipelines.

### Architectural decisions introduced

- Simulation and presentation are separate stages in `main.cpp`: fixed-step
  player updates happen first; interpolation, procedural animation, camera
  update, and rendering happen afterward.
- The camera is presentation-only. It may read the player snapshot and collision
  world, but cannot write gameplay state.
- Procedural animation is presentation-only. It reads a snapshot and maintains
  its own visual smoothing state.
- Gameplay code does not include camera, animation, or renderer headers.
- `TraversalEnvironment` owns the collision world and visual layout data.
  Consumers receive const access.
- Runtime containers are fixed-size arrays. Persistent objects own their
  storage so future arena or pool allocators can replace construction-time
  storage without changing gameplay code.
- Collision policy that affects feel (step-up, ground snap) lives in `Player`,
  while generic geometric queries live in `CollisionWorld`.

### Configuration structures added

- `PlayerConfig` - capsule dimensions, speeds, acceleration, gravity, jump,
  coyote time, buffering, step height, ground snap, dodge, and facing response.
- `CameraConfig` - FOV, distance limits, zoom and look sensitivity, pitch
  constraints, follow lag, shoulder offset, collision radius, padding, and
  push-out response.
- `TraversalEnvironmentConfig` - courtyard scale, floor and perimeter settings,
  ramp and stair dimensions, terrace size, narrow-passage geometry, and spawn.

### Build verification

- Configured with CMake and Ninja in the MSYS2 UCRT64 environment.
- Clean rebuild completed successfully with `-Wall -Wextra -Wpedantic`.
- Compiler warning check: zero warnings.
- Runtime smoke test: the executable created its window, ran for two seconds,
  and then shut down normally through a window-close message with exit code 0.

### Toolchain used

- MSYS2 UCRT64
- GCC 16.2.0
- CMake 4.5.2
- Ninja 1.13.2
- raylib 6.2.0
- C++17

### Known limitations intentionally deferred

- No combat, enemies, lock-on, interaction, inventory, quests, NPC AI,
  networking, save/load, or scripting.
- The character is a procedural primitive hierarchy, not a skeletal animation
  system or asset pipeline.
- Collision is cylinder-vs-AABB. Ramps use hidden stepped collision beneath a
  smooth visual ramp.
- Camera occlusion fades are not implemented; the spring arm pushes in instead.
- No gamepad support, settings UI, audio, debug collider view, automated tests,
  or CI pipeline exist yet.
