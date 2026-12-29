# Witness Engineering and Design Charter
*Pre-Registered Witness Presentation, World Pipeline, and Phase 2 Go/No-Go Decision Charter*

---

## 1. Status and Scope

- **Working Title**: "The World Does Not Look Back".
- **Pre-Registration**: Pre-registered before any Phase 2 measurements commence. All engineering thresholds and criteria in Section 6 are locked as binding requirements. Thresholds may only be altered by an explicit written amendment with recorded technical rationale before candidate evaluation begins. Thresholds must never be tuned retroactively after observing measurement results.
- **Scope & Governance**: Governs the future Witness presentation layer, world layout, camera behavior, and content authoring pipeline. The underlying simulation engine remains strictly camera-agnostic and presentation-independent.
- **Prototype Status**: The existing isometric renderer in the codebase is frozen as a technical baseline/prototype only. It does not implement Witness features and provides no evidence for or against the Witness direction.

---

## 2. Visual Charter

- **Atmosphere & Worldview**: Ancient, oppressive, mysterious, and indifferent world, embodying the atmospheric tone of *Dao of the Bizarre Immortal*.
- **Visual Pillars**:
  - **Architecture**: Ancient Chinese timber and stone forms anchored in heavy earth framing.
  - **Landscape**: Swallowing mountain and valley terrain that dwarfs human presence.
  - **Palette**: Restrained mineral and earth tones (slate grey, weathered terracotta, jade ash, damp clay).
  - **Atmospherics**: Dense mist and mountain haze serving as natural visual boundaries and depth cues.
  - **Lighting**: Rationed, functional warm light sources (lanterns, hearths, braziers) amidst cold ambient tones.
  - **Tone**: Cosmic isolation and loneliness; a world vastly older and larger than its inhabitants.
- **Spatial Principles**:
  - **Landscape-First Framing**: Environment and architecture define the structural bounds of every frame.
  - **Maintenance as Storytelling**: Weathering, soot, structural repair, and moss communicate living history and human struggle.
  - **Power as Access & Maintenance**: Cultivation authority and hierarchy are expressed through structural height, spatial access, and maintenance.
  - **Thresholds & Occlusion**: Gates, rooflines, ridge shoulders, and doorways form physical reveals and sightline boundaries.
  - **Full-Volume Architecture**: Buildings possess exterior volume, true wall thickness, and continuous physical interiors.
  - **Functional Materials**: Wood, stone, tile, and iron exhibit authentic texture, weight, and wear.
  - **Fragile Human Warmth**: Human settlements remain small, vulnerable outposts against indifferent surroundings.
- **Anti-Cliche Rules (Strictly Enforced)**:
  - **No Constant Hero Close-ups**: The camera never tracks the protagonist in tight action/cinematic framing during routine movement or combat.
  - **No Power-Fantasy Glow or Neon**: Gu abilities and environmental energy use restrained, physically grounded light; zero oversaturated neon trails or character glows.
  - **No Show-off Camera**: No arbitrary orbital sweeps, dramatic low-angle pans, or cinematic flourishes detached from spatial geometry.
  - **No Decorative-Only World**: Every visible building, gate, and terrain feature is physically grounded and navigable within the simulation.

---

## 3. The Witness Camera

- **Humble Observer Core**: The camera functions as a quiet, detached observer to world events, not a hero camera catering to player vanity.
- **Wide Follow Framing**:
  - The player character is positioned in the lower third or mid-ground of the viewport.
  - Character height occupies **8% to 16%** of viewport height.
  - World architecture, landscape, and atmosphere dominate the frame at all times.
- **Calm Default Camera**:
  - Default follow camera remains level and stable.
  - Zero routine low-angle camera shots.
  - Rare, grounded low-angle views are permitted *only* when triggered by physical terrain/architectural geometry (e.g., looking up at a grand mountain gate from below).
  - Geometry-triggered low-angle beats are capped at **≤ 1 beat per 90 seconds**, strictly bounded in duration, and must **never** strip control from the player.
- **Geometry-Driven Reveals**: Visual reveals occur naturally through movement through doorways, gates, courtyard corners, and ridge lines—never via scripted camera sweeps.
- **Physical Continuous Interiors**: Interior spaces are physical volumes seamless with the overworld. Transition occurs continuously without scene swaps or loading cuts.
- **Late-Game Flight Release**: High-altitude flight in late-game progression represents an earned release into panoramic perspectives, not a baseline camera state.

---

## 4. Simulation/Presentation Boundary

- **Unidirectional Data Flow**: The core simulation never reads camera state, renderer parameters, screen coordinates, viewport dimensions, or visual rendering data.
- **Hash Independence**: Camera position, orientation, projection matrices, viewport dimensions, and rendering states **never** enter the simulation loop or the deterministic `stateHash()`.
- **Snapshot Consumption**: The renderer and camera system consume read-only snapshots of simulation state. Running the same seed and input sequence under different camera, resolution, or viewport policies **must** yield identical `stateHash()` values across all frames.

---

## 5. Phase 2 Witness Proof Slice Scope

- **Candidate Evaluation**: Evaluate three presentation candidates against identical content, test routes, and probe scripts:
  1. **Candidate A: True 3D** (Full 3D mesh pipeline with perspective Witness camera).
  2. **Candidate B: Stylized Hybrid** (Projected 3D geometry with stylized billboard/depth-sorted presentation).
  3. **Candidate C: Restricted 2.5D** (Layered orthographic/axonometric presentation with fixed Witness framing constraints).
- **Hard-Bounded Proof Slice Content**:
  - Strictly limited to: **one gate**, **one street segment**, **one full-volume building** containing a physical interior, **one player character**, **one NPC**, **one enemy entity**, and atmospheric **weather effects**.
  - Includes continuous **exterior → interior → exterior** traversal through the same physical doorway.
  - No gameplay redesign, expanded world content, or mass production prior to a formal Phase 2 decision.
- **Required Evidence Pack**: Evaluation must produce a comprehensive evidence pack containing:
  - Automated probe logs and deterministic input traces.
  - Recorded frame metrics, frame-time histograms, and frame-budget statistics.
  - Standardized image contact sheets across viewports, aspect ratios, and occlusion sweeps.
  - Structured human review notes evaluating atmosphere, readability, and Witness feel.
  - Reference hardware specification: CPU, GPU, RAM, OS and build flags, recorded in the evidence pack before the first measurement.

---

## 6. Pre-Registered Hard Gates

All candidates must satisfy the following pre-registered hard gates without exception. Numbers are locked and binding. The **reference hardware** is the machine recorded as specified in Section 5 before the first measurement.

| Category | Parameter | Locked Requirement |
|---|---|---|
| **Framing** | Default Follow Band | ≥ 90% of sampled frames must position the character anchor in the lower third / mid-ground with character height between **8% and 16%** of viewport height. World geometry dominates. No default hero close-up. |
| **Low-Angle Beats** | Routine Low-Angles | **Zero** routine low-angle shots. Geometry-triggered low-angles capped at **≤ 1 beat per 90 seconds**, strictly time-bounded, zero loss of player control. |
| **Camera Stability** | Yaw Speed (p95) | p95 yaw rotational speed **< 20 deg/s** during normal follow movement. |
| | Position Delta | No frame-to-frame position discontinuity **> 0.15 m** per frame. |
| | FOV Dynamics | **Zero** FOV snaps or sudden focal length changes during normal follow. |
| **Occlusion & Cutout** | Max Occlusion Time | Fully occluded subject duration **≤ 250 ms**. |
| | Response Latency | Occlusion detection & response initiation within **2 frames (~33 ms)**. |
| | Cutout Visibility | Cutout effect becomes visually clear within **100 ms**. |
| | Visibility Restoration | Full subject visibility restored within **250 ms** total from occlusion onset. |
| | Test Route Coverage | Subject visible for at least **98%** of standardized test route frames. Zero visual flickering. |
| **Occlusion Hysteresis** | Margin & Corridor | Clean line-of-sight clearance margin of **0.20 m – 0.25 m** with short restoration dwell. Cutout is strictly restricted to surfaces intersecting the camera-subject sight corridor. **Never** erase floors, ceilings, whole buildings, or reveal void space. |
| **Camera Collision** | Clearance & Near Plane | Wall clearance buffer **≈ 0.25 m**; camera near plane **0.08 m – 0.10 m**. |
| | Collision Invariants | **Zero** frames with camera inside solid geometry; **zero** near-plane geometry clipping on normal routes; **zero** shell or void leaks. |
| **Interior Transition** | Doorway Traversal | Continuous physical traversal through the same doorway; player-controlled; **zero** teleportation or scene swapping. Overworld simulation continues ticking. **Zero** loading stalls > **100 ms**. |
| **Performance** | Frame Time (p95) | Post-warmup frame time p95 **≤ 16.7 ms** (60 FPS baseline). |
| | Frame Time (Max) | Maximum frame time spike **≤ 33.0 ms** on pre-registered reference hardware. |
| | Viewport Matrix | Must render without broken framing, visual clipping, or UI distortion across **960x540**, **1280x720**, **1920x1080**, and at least one **non-16:9** aspect ratio. |
| **Regression & Sim** | Hash Determinism | Identical `stateHash()` under at least **two** different camera/viewport configuration policies. |
| | Suite Baselines | **15-day soak test passes**; smoke test **98 passed / 0 failed**; capture test **13 saved / 0 failed**. |

---

## 7. Automated Probe Suite

The candidate presentation layer must be validated against an automated probe suite measuring performance and correctness across 10 dedicated scenarios:

1. **Gate/Street Follow Probe**: Measures camera stability, framing ratios (8-16% character height), and p95 yaw speed during standardized movement along the main street and through the gate.
2. **Doorway Transition Probe**: Measures continuous movement through the building entrance door, verifying zero scene swap, zero loading stalls (> 100 ms), and uninterrupted overworld simulation.
3. **Interior Constraint Probe**: Evaluates camera collision, near-plane clipping (0.08-0.10 m), and wall clearance (0.25 m) inside tight room geometry and near ceiling planes.
4. **Occlusion Sweep Probe**: Sweeps the line-of-sight corridor across structural pillars, wall corners, gate leaves, and passing NPCs to measure occlusion response (≤ 250 ms total), cutout corridor precision, and lack of visual flicker.
5. **Geometry-Driven Reveal Probe**: Validates that environmental reveals when rounding corners or exiting structures occur naturally through scene geometry without camera jumps or FOV snaps.
6. **Corner Trap Probe**: Drives character movement into acute interior and exterior wall corners to stress-test camera collision solvers against geometry penetrations or void exposure.
7. **Aspect and Viewport Matrix Probe**: Executes automated rendering tests across resolutions (960x540, 1280x720, 1920x1080) and aspect ratios (16:9, 16:10, 21:9, 4:3), validating framing consistency and UI scaling.
8. **Weather & Transition Probe**: Tests continuous interior/exterior lighting, particle, and weather transitions through open portals without visual pops or simulation stalls.
9. **Camera Independence Probe**: Runs dual identical simulation runs under contrasting camera policies (e.g., fixed offset vs. dynamic follow) and verifies frame-by-frame equality of `stateHash()`.
10. **Camera Soak Route Probe**: Executes a long-duration automated traversal loop over 100+ cycles to detect memory growth, spatial drift, floating-point NaN/Inf anomalies, and frame-time degradation.

---

## 8. Main Risks and Mitigations

| Identified Risk | Risk Description | Binding Mitigation Strategy |
|---|---|---|
| **Scope Creep into Engine Rewrite** | Attempting to rewrite simulation, state management, or audio subsystems while upgrading presentation. | Enforce strict unidirectional boundaries. Simulation core is frozen; presentation candidate interfaces only via read-only simulation state snapshots. |
| **Screenshot-Driven Architecture Selection** | Selecting a candidate based on static beauty shots while ignoring camera feel or occlusion failure. | Hard gates are absolute pass/fail. Candidates with stunning visual frames but failing camera collision or occlusion gates are automatically disqualified. |
| **Occlusion Sickness & Visual Noise** | Aggressive wall fading or camera snapping causing disorienting flicker or nausea. | Enforce strict hysteresis bounds (0.20-0.25 m clearance margin), maximum response times (250 ms), and corridor-only cutout masks. |
| **Simulation Contamination** | Inadvertently passing rendering state, viewport sizes, or camera position back into simulation logic. | Enforce rigid input flow rules. Automated Camera Independence Probe verifies identical `stateHash()` across different camera configs. |
| **Content-Pipeline Bottleneck** | Authoring complex 3D assets overwhelming small team throughput. | Restrict Phase 2 scope to the 1-gate/1-street/1-building proof slice. Content asset specifications must be validated before mass production. |
| **Visual Drift into Hero-Cam** | Over-focusing on the player character, losing the oppressive, indifferent atmosphere. | Enforce the 8-16% character height ratio gate and lower-third anchoring in automated probe measurements. |
| **Dual-Renderer Maintenance Cost** | Maintaining two active rendering pipelines burdening project development. | Phase 2 candidate evaluation ends with a strict Go/No-Go decision. If a candidate passes, it replaces the legacy renderer cleanly; no dual-engine debt. |
| **Performance Regression** | Frame drops or stalls during doorway/interior transitions, or frame-time/memory growth during camera soak. | Enforce the pre-registered frame-time budgets, record reference hardware before measurement, and run performance and soak probes before visual polish. |

---

## 9. Fallback Boundaries

### Scope Reduction Hierarchy (Permitted Adjustments)
If performance or asset constraints require scope reduction during Phase 2 evaluation, the following elements **may be reduced**:
- Prop and detail asset density.
- Atmospheric weather particle variation and density.
- Background ambient NPC counts.
- Texture resolution tiers.
- Secondary visual effect complexity (fog density layers, ground clutter).
- Proof slice geographical area (outside the core gate/building test loop).

### Non-Negotiable Requirements (Forbidden to Remove)
The following core elements **can never be removed or waived**:
- One gate and one street segment.
- One full-volume building with a physical continuous interior.
- Character, NPC, enemy, and weather inclusion.
- Continuous exterior → interior → exterior door traversal.
- Witness wide follow framing parameters (8-16% height ratio).
- The 250 ms occlusion limit.
- Complete simulation-presentation independence.

### Ordered Camera & Occlusion Fallback Chain
When a candidate encounters severe camera clipping or occlusion geometry traps, mitigations must be attempted strictly in the following order:
1. **Sight-Corridor Cutout/Fade**: Fade or cutout *only* the specific wall/roof polygon surfaces intersecting the camera-subject corridor.
2. **Hull Slide/Shift**: Shift camera position slightly along its spherical collision hull vertically or laterally.
3. **Hull Pull-In**: Pull camera distance closer to the subject along its vector while preserving framing bounds and collision buffers.
4. **Room-Specific Anchor**: Transition to a designated room-specific doorway camera anchor for constrained interior volumes.
5. **Geometry Adjustment**: Modify the physical interior geometry or architectural layout of the proof slice. **Never loosen the hard gate rules.**

### Forbidden Fallbacks
- **Camera Passing Through Walls**: Allowing camera to clip through geometry shell into void space.
- **First-Person or Hero Close-Up Rescue**: Switching to tight close-up or first-person camera to avoid interior collision problems.
- **Scene-Swap Interiors**: Teleporting the player to an isolated interior scene or loading screen.

### Candidate Disqualification & Architecture Fallback
- Each candidate receives **one bounded fix round** to resolve identified probe failures or bugs.
- If a candidate fails any pre-registered hard gate after its fix round, it is **disqualified**.
- If **all three candidates fail** the hard gates, the evaluation concludes as a formal **No-Go**. The proof slice parameters and architectural assumptions must be re-evaluated before any further production work commences.

---

## 10. Decision Rule and Non-Goals

### Decision Rule
1. **Gate Compliance**: Candidates are evaluated strictly against the pre-registered hard gates on a **Pass/Fail** basis. Visual fidelity or rendering technique cannot compensate for a failed gate.
2. **Candidate Selection**: If multiple candidates pass all hard gates, the winning candidate is selected based on:
   - Evaluated Witness experience and qualitative atmospheric score from the evidence pack.
   - Alignment with the visual charter ("The World Does Not Look Back").
   - Long-term production throughput, asset pipeline complexity, and technical risk.
3. **Role of Human Review**: Human review notes evaluate qualitative Witness atmosphere, visual weight, and subjective comfort. Human review complements automated metric probes but **cannot waive or override** any failed hard gate.

### Phase 2 Non-Goals
The following topics are explicitly out of scope for Phase 2 and must not be pursued during candidate evaluation:
- Gameplay loop, combat mechanics, or economy tuning.
- Multi-settlement world simulation or world map expansion.
- Streaming populations, complex AI schedules, or inter-settlement economic trade.
- Save/load state persistence features.
- Full project content migration prior to a formal Go decision.
- Mass asset production or full-game art pipelines.

---

## 11. Amendments

Amendments are appended here. The original pre-registered text in Sections 1-10 above is
left unchanged; where an amendment narrows that text, the amendment governs and the original
text is kept for the record.

### Amendment A-1: Phase 2 Candidate Scope Restricted to Candidate A

- **Date**: 2026-12-29.
- **Timing**: Made **before the first Candidate A measurement**. No Phase 2 candidate code
  existed and no Phase 2 probe, frame metric or contact sheet had been recorded at the time of
  this amendment.
- **Amends**: Section 5 ("Candidate Evaluation") and the "all three candidates" clause in
  Section 9 ("Candidate Disqualification & Architecture Fallback").

**Amendment.**
1. Phase 2 evaluates **Candidate A only**: True 3D (full 3D mesh pipeline) with the
   perspective Witness third-person follow camera.
2. **Candidate B (Stylized Hybrid) and Candidate C (Restricted 2.5D) are removed from the
   mandatory Phase 2 evaluation.** They are not authorized as Phase 2 experiments. They may
   only be reintroduced by a further written amendment made before any measurement of them.
3. Disqualification rule, restated for a single candidate: Candidate A receives the one
   bounded fix round of Section 9. If Candidate A fails any hard gate after that fix round,
   Phase 2 concludes as a formal **No-Go**, and the proof slice parameters and architectural
   assumptions must be re-evaluated before any further production work.
4. **Reference hardware**: this PC (HP EliteBook 830 G6) is the pre-registered reference
   hardware. The full hardware and build-flags record is kept in
   `docs/evidence/PHASE2_EVIDENCE.md` and is fixed before the first measurement.

**Technical rationale.**
- The Witness Charter's binding requirements (perspective follow framing at 8-16% character
  height, camera collision with a 0.08-0.10 m near plane and ~0.25 m wall clearance,
  sight-corridor occlusion cutout, continuous physical interiors) are native 3D camera
  problems. Candidate A tests them directly; B and C would have to emulate them on top of a
  projection that was not designed for them.
- Candidate B would require deep rework of the existing batched vector renderer
  (`Painter`/`IsoCamera`) with unclear integration points, i.e. a second renderer on the
  frozen baseline.
- Candidate C would change the framing and input model of the whole game while still having
  to prove continuous interiors and occlusion under a fixed axonometric view.
- Evaluating one candidate keeps the proof slice bounded and avoids the dual-renderer
  maintenance cost listed in Section 8.

**Governance rationale.**
- Section 1 requires that pre-registered scope be changed only by explicit written amendment
  before candidate evaluation begins. This amendment is that record.
- Restricting the candidate set does not loosen any acceptance criterion: a single candidate
  must still pass every hard gate on a pass/fail basis, and human review still cannot waive a
  failed gate (Section 10).

**Unchanged (binding).**
- **All hard gates and every threshold in Section 6 are unchanged**, including: the 8-16%
  character height band with >= 90% of sampled frames in the follow band; zero routine
  low-angle shots and <= 1 geometry-triggered low-angle beat per 90 s; p95 yaw speed
  < 20 deg/s; no frame-to-frame camera position discontinuity > 0.15 m; zero FOV snaps;
  fully occluded subject <= 250 ms, response within 2 frames (~33 ms), cutout clear within
  100 ms, restoration within 250 ms, >= 98% subject visibility on the test route with zero
  flicker; 0.20-0.25 m occlusion clearance margin; ~0.25 m wall clearance and 0.08-0.10 m
  near plane; zero camera-in-geometry frames and zero shell/void leaks; continuous doorway
  traversal with zero loading stalls > 100 ms; post-warmup frame time p95 <= 16.7 ms and max
  <= 33.0 ms on the reference hardware; the 960x540 / 1280x720 / 1920x1080 / non-16:9
  viewport matrix; identical `stateHash()` under at least two camera/viewport policies; and
  the 15-day soak / smoke 98-0 / capture 13-0 suite baselines.
- The proof slice content of Section 5 is unchanged: one gate, one street segment, one
  full-volume building with a physical continuous interior, one player character, one NPC,
  one enemy, and weather, with continuous exterior -> interior -> exterior traversal through
  the same doorway.
- All ten probes of Section 7, the fallback chain and forbidden fallbacks of Section 9, the
  decision rule and the Phase 2 non-goals of Section 10 remain in force.

### Amendment A-2: Phase 4+ Visual Pipeline Performance Target

- **Date**: 2026-12-30.
- **Timing**: Made **before the first Phase 4.1 measurement** (no Phase 4 baked PBR
  material, parametric architecture, or post-FX measurement had been recorded at the time
  of this amendment).
- **Amends**: Performance gate threshold **exclusively for Phase 4+ visual/shader upgrades**
  on the reference Intel UHD Graphics 620 hardware.

**Amendment.**
1. For Phase 4+ visual upgrades (baked PBR albedo/normal/roughness textures, parametric
   curved Chinese architecture, lathe lanterns, monumental pagoda, and upcoming lighting /
   post-FX), the owner-confirmed frame-time target on the reference Intel UHD Graphics 620
   (8 GB RAM, `RelWithDebInfo`) is **30-45 FPS**:
   - **Hard fail ceiling (30 FPS floor):** `p95 <= 33.3 ms` and `max <= 50.0 ms` (both
     `1280x720` Probe 7b, `1920x1080` Probe 7c, and `max <= 50.0 ms` on Probe 8 Weather).
   - **Preferred working target (45 FPS):** `p95 <= 22.2 ms`.
2. Internal simulation remains strictly fixed at `60 Hz` (`1/60 s` deterministic step).
3. **Unchanged (binding):**
   - Historical Phase 2 `GO` measurements and `docs/evidence/` records (evaluated under
     `p95 <= 16.7 ms` and `max <= 33.0 ms`) remain intact and frozen.
   - All non-performance hard gates remain unchanged: framing 8-16% (`>= 90%`), zero
     routine low-angle frames, yaw `< 20 deg/s`, `max |Δcam| <= 0.15 m`, zero FOV snaps,
     occlusion `<= 250 ms` / `>= 98%` visible / `0` flicker, `0` solid / near-clip /
     out-of-air frames, continuous doorway transition, 6-viewport matrix, 100-cycle soak
     (`0` NaN, RSS `<= 5%`, drift `<= 10%`), and Probe 9 Camera Independence (`0` diffs).
