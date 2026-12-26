# ENGINE TASKS

Living engineering backlog for the Wuxia engine and Character Laboratory.

This file is a work tracker, not documentation. Details of completed work live
in `CHANGELOG.md`; architecture and ownership live in `HANDOVER.md`. Anything
discovered during development that is not part of the current milestone should
be added here instead of being solved immediately.

Legend: `[ ]` open, `[x]` done, `[~]` in progress (prefix manually).

## Immediate Bugs

- [x] Help bar clips horizontally at narrow window widths (scissor prevents
      spill, but hints become unreadable). Fixed with adaptive hint sets.
- [x] Developer inspector has no free scrolling; content is sized for the
      960x600 minimum window. PageUp/PageDown/Home plus the mouse wheel over
      the panel now scroll it.
- [x] Panel selection is mouse-only; no keyboard focus traversal. Up/Down
      move through the gameplay sheet sidebar with wrap-around.
- [ ] Gameplay sheet and lab HUD are English-only. Deferred: needs CJK
      codepoint sets in `UiFonts` and a localization layer; see Technical Debt.

## Anatomy & Modeling

Deferred from the Character Technology milestone; not part of the current
infrastructure milestone.

- [ ] Fix pelvis/waist separation during locomotion and combat poses.
- [ ] Audit independent torso counter-rotations that disconnect upper and
      lower body.
- [ ] Route spine motion through pelvis -> spine -> chest as one connected
      chain.
- [ ] Rib cage compensation and shoulder girdle behavior.
- [ ] Neck/head transition and stabilization.
- [ ] Hip weight transfer and support-leg behavior.
- [ ] Believable proportions and silhouette review.
- [ ] Muscle flow and volume pass.
- [ ] Continuous body surface instead of visibly separate primitives.
- [ ] Evaluate skinned/blended mesh pipeline against the rigid-part hierarchy.

## Mesh Quality

- [ ] Redesign elbow, knee, ankle, shoulder, neck, and waist transitions.
- [x] Mesh diagnostics: counts, bounds, normals, degenerate triangles,
      invalid indices.
- [ ] Blend neighboring mesh slots.
- [ ] Increase local density where anatomy needs it.
- [ ] Remove visible primitive boundaries without hiding artifacts.

## Biomechanics

- [x] Hips initiate, spine follows, rib cage compensates, shoulders react,
      head stabilizes (connected trunk chain solver with documented limits).
- [ ] Arm counterbalance validation.
- [ ] Foot planting and ground contact validation (stance foot slips without IK).
- [x] Center-of-mass trajectory validation (documented COM metrics).
- [x] Pelvis orientation stability metrics.
- [x] Multi-angle and multi-speed pose validation pass (automation mode).
- [ ] Wrist/elbow/ankle chain limits for the limbs (only the trunk is solved).

## Modeling Polish (queued, after biomechanics acceptance)

- [x] Shoulder transition: clavicle yoke, deltoid cap, upper arm (first pass).
- [x] Rib cage and upper-torso volume (first pass).
- [x] Chest volume and sternum definition (paired pectoral volumes plus a
      recessed sternum groove; fuller upper-chest loft).
- [x] Waist-to-pelvis transition (abdomen now overlaps both volumes).
- [x] Upper-leg mass (leg thickness raised).
- [x] Overall proportions: cohesive human silhouette (proportion audit added:
      6.35 heads tall, shoulder/hip 1.38, leg/height 0.42, arm span/height
      0.96; head scale tuned to 0.90).
- [ ] Surface blending between adjacent volumes (still rigid parts). Deferred:
      a continuous surface needs per-part blended or skinned meshes (tracked
      under Future Experiments). Every major seam currently uses overlapping
      transition volumes, which is the rigid-part maximum.

## Character Laboratory Tooling

- [x] Orbit camera with presets, pan, and zoom.
- [x] Continuous preview driver with ramped motion and phased jump.
- [x] Panel UI with system UI typography.
- [x] Pause, timestamped screenshot, wireframe, mesh budget.
- [x] Reusable debug layer registry.
- [x] Reusable property inspector and live editing.
- [x] Frame profiler (CPU sections, FPS, mesh build time).
- [x] Session recording, playback, save, and load.
- [x] Exportable diagnostic report.
- [x] Skeleton joint selection with local/world transforms.
- [ ] Bind-pose (T/A/default) override.
- [ ] Floor measurement markers.
- [ ] Interactive body editor (proportions and mesh quality).
- [ ] Joint constraint editor.
- [ ] GPU timer queries.
- [ ] Live animation blend-weight editing.
- [ ] Side-by-side body definition comparison.

## Combat Sandbox

- [x] Training dummy fixture with a real collision volume.
- [x] Practice weapon attached to the hand with swept-segment hit detection.
- [x] Deterministic scenarios: Attack Sweep, Guard Block, Parry, Evade Out,
      Impact Recover.
- [x] Combat diagnostics: tip speed and sweep envelope, impact impulse,
      response angle, recovery time, weapon trail.
- [x] Hidden `--auto-combat` validation run with reports and captures.
- [x] Distribute stagger/guard-break bend across spine, chest, and pelvis
      (pelvis peaked at 23.7 deg under a heavy impact; now 7.0 deg after the
      layer split and the chain solver's pelvic budget).
- [x] Review combat amplitudes that whip the weapon tip to 39 m/s (now 10.9
      m/s peak in Impact Recover after the guard-break rise became finite).
- [x] Reactive dummy (absorbs momentum, tilts, or falls). It has a damped
      angular spring at its base; its AABB follows the tilt.
- [x] Full weapon-shape collision instead of a swept sphere
      (`CollisionWorld::SweepCapsule` sweeps the whole shaft).
- [x] Grip and two-hand weapon constraints (the shaft is solved through the
      left hand while guarding; grip error is reported).
- [x] Add attack-intent preview state so the strike can be inspected
      interactively (`,` toggles, `.` steps the phase).

## ENGGINE Platform

Architectural transition toward a reusable engine and engineering platform;
introduced incrementally, never by delaying a milestone.

- [x] Split the build into `enggine`, `enggine_tools`, and `wuxia_game` with
      thin game and laboratory clients.
- [ ] Physical directory split (`enggine/` versus `games/wuxia/`).
- [ ] Standalone ENGGINE editor application (beyond the Character Laboratory).
- [ ] Asset pipeline extraction.
- [ ] Shared resource-management layer for future projects.
- [ ] World-simulation tools as engine modules.

## World & Interaction

- [x] Engine-level world object model: transform, collision bounds,
      ownership, durability, material, interaction/activation state, tags,
      metadata.
- [x] Stable-id registry with deterministic fixed storage.
- [x] Interaction layer: inspect, approach, pick up, carry, drop, push, use,
      activate; documented failure taxonomy; bounded event log.
- [x] World inspector page and hidden `--auto-world` automation with
      expectation-checked scripts.
- [x] Object-vs-object and object-vs-world collision
      (`MoveObjectWithCollision` sliding AABB resolution and
      `ResolveObjectOverlaps`; pushes report blocked moves).
- [x] Targeted object selection and interaction prompts
      (`SelectInteractionTarget`, `AvailableInteractions`,
      `BuildInteractionPrompt`; shown on the World page and in reports).
- [x] Typed/structured metadata beyond key/int (int, float, bool, string,
      object id in an allocation-free fixed map).
- [x] Spatial index for large object counts (sorted uniform-grid broad phase;
      registry capacity raised to 256 objects).
- [x] Additional world scripts (multi-actor, ownership transfer, containers).
      Four scenarios now run in automation: Core Interactions (20 steps),
      Multi-Actor Ownership (10), Containers (23), Collision & Index (12).

## Perception & Agents

- [x] Agent representation: fixed-capacity `AgentRegistry`, transform,
      sensory configuration (sight range, cone, hearing radius, eye height),
      team tag, owned memory store.
- [x] Deterministic visibility: range, horizontal field of view, and line of
      sight through `CollisionWorld::Raycast` against static geometry.
- [x] Deterministic audibility: hearing radius x event loudness, with
      interaction-log events converted into sound sources.
- [x] Bounded, allocation-free perception output with distance, angle,
      channel, and rejection counters.
- [x] Bounded per-agent memory with confidence decay, forgetting, and a
      documented weakest-first eviction policy.
- [x] Perception/memory metric framework with documented frames, units,
      definitions, and thresholds; integrated into the diagnostic report.
- [x] Perception inspector page with agent senses, sensed objects, fading
      memory confidence, and summary numbers.
- [x] 3D visualization: view cone, vision lines (sensed vs occluded), and
      memory markers.
- [x] Hidden `--auto-perception` automation with per-scenario
      expectation-checked scripts, pipeline captures, exit codes, and a
      repeated-run determinism check.
- [ ] Agent-vs-agent perception using the team tag.
- [ ] Multi-sample line of sight (partial visibility against large objects).
- [ ] Sound occlusion and a real attenuation model instead of radius x
      constant loudness.
- [ ] Stored perception visual references (`--auto-perception
      --update-baseline`) once accepted on the target machine.
- [ ] Interactive windowed pass of the Perception page (verified by
      compilation and automation rendering only).
- [ ] Behavior/decision layer consuming perception and memory (a separate
      future milestone - not part of the foundation).

## Technical Debt

- [ ] `UiFonts` loads ASCII-only atlases; needs codepoint sets for CJK and
      localization.
- [ ] Lab-only modules compile into the `character_lab` target; promote them to
      a tools library when a second tool front end needs them.
- [ ] GPU timing is not exposed by the current raylib/rlgl integration.
- [ ] Draw-call counting depends on rlgl support; otherwise it is reported as
      unavailable.
- [ ] CPU skinning / skinned mesh pipeline does not exist.
- [ ] Attachment points are not visualized or consumed by equipment systems.
- [ ] `CharacterPresentation::Rebuild` mixes context-data update and GPU
      reconstruction; split them when more systems hook into rebuilds.
- [ ] Session recording is a text format for lab regression aid only; add a
      versioned binary format and deterministic-replay validation before
      relying on it for automation.
- [ ] Property inspector has keyboard stepping only; add text entry and
      slider/drag widgets.
- [ ] Lab report export has no history/diff view; add a report comparison tool
      when automation produces many reports.

## Automation & Self-Testing

Long-term vision: evolve the Character Laboratory into a self-testing
engineering environment that minimizes manual developer intervention. Do not
force these into a milestone; introduce them gradually as the engine matures,
and design each one as reusable infrastructure rather than a one-off.

Preferred direction: deterministic engine-generated validation over simulated
keyboard input or desktop automation. Capture rendered frames from the
rendering pipeline instead of OS screen capture whenever practical, and avoid
stealing keyboard/mouse focus from the developer; if a visible window is
required by the platform, minimize disruption.

- [x] Dedicated automation mode in the lab (`--auto-validate`, hidden window).
- [x] Command-line test execution (`character_lab --auto-validate`).
- [x] Automatic scene setup and camera positioning (deterministic front
      preset, automation framing distance, fixtures shown only for their mode).
- [x] Automatic state transitions for previews (all eight scenarios).
- [x] Automatic screenshot capture from the render pipeline.
- [x] Automatic report generation per run.
- [x] Automatic shutdown with an exit code.
- [x] Unattended smoke test for the Character Laboratory.
- [x] Combat sandbox automation (`--auto-combat`, hidden, fixed 60 Hz).
- [x] Unattended regression tests: the automation now compares every loaded
      baseline and counts regressions as failures (skipped only when
      `--update-baseline` intentionally rewrites the baseline).
- [x] Unattended visual validation (framebuffer image diff with per-channel
      and differing-ratio tolerances against stored reference captures).
- [x] Unattended performance validation (median process-CPU frame time with an
      absolute budget and a stored per-scenario baseline).
- [x] Game front-end automation mode (`wuxia_traversal --auto-smoke`: hidden,
      scripted input, pipeline capture, report, exit code).
- [x] Replace the current `keybd_event` + desktop-capture harness in the lab
      with the automation mode.

## Future Experiments

- [ ] Metaball/implicit body surface with marching cubes.
- [ ] Skinned mesh with 2-bone weights and CPU upload.
- [ ] Motion retargeting from recorded human motion.
- [ ] Cloth and hair simulation.
- [ ] IK foot locking and look-at.

## Long-Term Milestones

- [~] Combat Sandbox in the Character Laboratory (fixtures, metrics, hidden
      automation, and the documented pelvis/tip-speed findings closed in
      v0.16.0; study of `C:\Users\HP\Desktop\SIMMULATION ENGGINE` documented).
- [ ] Production-quality procedural human.
- [ ] Cultivation and talent gameplay on the context layer.
- [ ] Combat system.
- [ ] Quest, faction, and world systems.
- [ ] Save/load and networking.

## Nice-to-Have Ideas

- [ ] Lab color themes.
- [ ] Dockable panels.
- [ ] Screenshot gallery and visual diff tool.
- [ ] Automated regression harness driven by recorded sessions.
