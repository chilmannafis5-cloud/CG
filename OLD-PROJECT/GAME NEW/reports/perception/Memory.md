# Character Laboratory Diagnostic Report

## Environment

- Window: 1280 x 720
- State: Idle | Breathing
- Paused: no
- Turntable: off

## Preview Pose

- Speed: 0.00 m/s
- Facing: 1.40 deg
- Grounded: yes
- Dodging: no
- Position: 0.00, 0.00, 0.00
- Velocity: -0.00, 0.00, -0.00

## Camera

- Preset: Top
- Distance: 12.00 m
- Pitch: 80.21 deg
- Yaw: 142.76 deg

## Mesh Diagnostics

- Meshes: 10
- Vertices: 2171
- Triangles: 3614
- Indices: 10842
- Degenerate triangles: 0
- Invalid indices: 0
- Zero-length normals: 0
- Bounds min: -1.18, -1.00, -1.29
- Bounds max: 1.18, 1.10, 1.00
- Build time: 2.79 ms

## Skeleton

- Joints: 54
- Selected joint: Root
- Parent: none
- Local position: 0.00, 0.00, 0.00
- Local rotation: 0.00, 1.40, 0.00 deg
- World position: 0.00, 0.00, 0.00

## Animation

- Time: 22.00
- Gait phase: 0.00
- Locomotion: 0.00
- Sprint: 0.00
- Slow: 0.00
- Air: 0.00
- Dodge: 0.00
- Landing: 0.00
- Turn: 0.00
- Guard pressure: 0.00
- Guard broken: 0.00
- Impact energy: 0.00
- Combat intent weights: Ready=1.00 Guard=0.00 Attack=0.00 Evade=0.00 Recovery=0.00 Stagger=0.00

## Performance

- Frame: 8.01 ms
- FPS: 140.12
- Draw calls: n/a (rlgl)
- Mesh build: 2.79 ms
- Update: 0.02 ms
- Presentation: 0.02 ms
- Scene 3D: 4.79 ms
- UI: 2.66 ms
- GPU timing: not exposed by raylib/rlgl

## Biomechanics Validation

- Samples: 1320
- Warnings: 0
- Failures: 0
- Baseline scenario: none
- Trunk joint angles (deg): 6.25, 3.98, 0.00, 6.77

| Metric | Frame | Unit | Value | Window max | Warn | Fail | Status | Baseline delta |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Pelvis Pitch | Character Space | deg | 1.95 | 1.95 | 10.00 | 18.00 | ok | n/a |
| Pelvis Yaw | Character Space | deg | 0.34 | 0.34 | 30.00 | 45.00 | ok | n/a |
| Pelvis Roll | Character Space | deg | 0.12 | 0.40 | 10.00 | 18.00 | ok | n/a |
| Max Trunk Joint Angle | Local Joint Space | deg | 6.77 | 8.35 | 35.00 | 50.00 | ok | n/a |
| Max Joint Angular Speed | Local Joint Space | deg/s | 3.36 | 5.31 | 720.00 | 1440.00 | ok | n/a |
| Max Frame Transform Delta | Local Joint Space | m | 0.00 | 0.00 | 0.01 | 0.03 | ok | n/a |
| Max Bone Length Error | World Space (length), compared against Model Space rest | % | 0.00 | 0.00 | 0.50 | 2.00 | ok | n/a |
| COM Lateral Offset | World Space | m | 0.03 | 0.04 | 0.22 | 0.35 | ok | n/a |
| COM Acceleration | World Space | m/s^2 | 0.02 | 0.02 | 60.00 | 120.00 | ok | n/a |
| Foot Slip Speed | World Space | m/s | 0.00 | 0.00 | 2.50 | 5.00 | ok | n/a |
| Foot Penetration | World Space | m | 0.00 | 0.00 | 0.02 | 0.06 | ok | n/a |
| Symmetry Error | Local Joint Space | deg | 1.15 | 1.15 | 20.00 | 40.00 | ok | n/a |
| Root Vertical Error | World Space | m/s | 0.00 | 0.00 | 0.75 | 2.00 | ok | n/a |
| Weapon Tip Speed | World Space | m/s | 0.02 | 0.02 | 12.00 | 24.00 | ok | n/a |
| Impact Impulse | World Space (event scalar) | 1 | 0.00 | 0.00 | 1.20 | 2.00 | ok | n/a |
| Impact Response Angle | Local Joint Space | deg | 0.00 | 0.00 | 30.00 | 45.00 | ok | n/a |

Status is worst-case over the retained window; Value is instantaneous.


### Validation Warnings

- none

## World & Interaction

- Scenario: Core Interactions
- Objects: 5
- Script: 0 steps, 0 passed, 0 failed
- Broad phase: 8 indexed entries
- Actor 1: 0.00, 0.00, 0.00 | carrying: none
- Actor 2: 2.00, 0.00, 2.00 | carrying: none
- Target: Crate at 1.00 m | prompt: Pick Up Crate

| Step | Kind | Interaction | Actor | Target | Result | Expected | Status |
| --- | --- | --- | --- | --- | --- | --- | --- |

### Object States

| Id | Kind | Position | State | Activation | Owner | Durability | Tags | Contents | Metadata |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | Crate | 0.00, 0.00, -1.00 | Idle | Inactive | 0 | 60.00/60.00 | Interactable|Carryable|Pushable |  | weight=12, stack=1, fragile=true, density=0.42, finish="lacquer" |
| 2 | Lantern | 0.50, 0.00, -1.00 | Idle | Inactive | 0 | 40.00/40.00 | Interactable|Carryable|Usable |  |  |
| 3 | Lever | -0.60, 0.00, -0.90 | Idle | Inactive | 0 | 100.00/100.00 | Interactable|Usable|Activatable |  |  |
| 4 | Training Dummy | 0.00, 0.00, -1.70 | Idle | Inactive | 0 | 300.00/300.00 | Interactable|Pushable |  |  |
| 5 | Chest | -0.80, 0.00, 0.00 | Idle | Inactive | 0 | 100.00/100.00 | Interactable|Activatable|Locked |  |  |

## Perception & Memory

- Scenario: Memory
- Script: 16 steps, 16 passed, 0 failed
- Primary agent: visible 0, heard 0, occluded 0, memory 0, mean confidence 0.00, evictions 2, forgotten 8
- Objects: 0 | agents: 1

| Agent | Team | Position | Yaw (deg) | Sight (m) | Cone (deg) | Hearing (m) | Memory | Confidence |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | 0 | 0.00, 0.00, 0.00 | 0.00 | 12.00 | 360.00 | 2.00 | 0 | 0.00 |

| Step | Command | Sight | Sound | Occluded | Memory | Evictions | Forgotten | Confidence | Status |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | Perceive | 10 (exp 10) | 0 (exp 0) | 0 (exp 0) | 8 (exp 8) | 2 (exp 2) | 0 (exp 0) | 1.00 (exp 1.00) | PASS |
| 2 | Clear Objects | 0 (exp 0) | 0 (exp 0) | 0 (exp 0) | 8 (exp 8) | 2 (exp 2) | 0 (exp 0) | 0.93 (exp 0.93) | PASS |
| 3 | Perceive | 0 | 0 | 0 | 8 (exp 8) | 2 | 0 | 0.87 (exp 0.87) | PASS |
| 4 | Perceive | 0 | 0 | 0 | 8 | 2 | 0 | 0.80 | PASS |
| 5 | Perceive | 0 | 0 | 0 | 8 | 2 | 0 | 0.73 | PASS |
| 6 | Perceive | 0 | 0 | 0 | 8 | 2 | 0 | 0.67 | PASS |
| 7 | Perceive | 0 | 0 | 0 | 8 | 2 | 0 | 0.60 | PASS |
| 8 | Perceive | 0 | 0 | 0 | 8 (exp 8) | 2 | 0 | 0.53 (exp 0.53) | PASS |
| 9 | Perceive | 0 | 0 | 0 | 8 | 2 | 0 | 0.47 | PASS |
| 10 | Perceive | 0 | 0 | 0 | 8 | 2 | 0 | 0.40 | PASS |
| 11 | Perceive | 0 | 0 | 0 | 8 | 2 | 0 | 0.33 | PASS |
| 12 | Perceive | 0 | 0 | 0 | 8 | 2 | 0 | 0.27 | PASS |
| 13 | Perceive | 0 | 0 | 0 | 8 | 2 | 0 | 0.20 | PASS |
| 14 | Perceive | 0 | 0 | 0 | 8 (exp 8) | 2 | 0 | 0.13 (exp 0.13) | PASS |
| 15 | Perceive | 0 | 0 | 0 | 8 (exp 8) | 2 | 0 | 0.07 (exp 0.07) | PASS |
| 16 | Perceive | 0 (exp 0) | 0 | 0 | 0 (exp 0) | 2 (exp 2) | 8 (exp 8) | 0.00 (exp 0.00) | PASS |

### Memory Entries

| Agent | Object | Channel | Confidence | Age (s) | Observations | Position |
| --- | --- | --- | --- | --- | --- | --- |
| - | none | - | - | - | - | - |

### Perception Metrics

- Samples: 16 | warnings: 0 | failures: 0

| Metric | Frame | Unit | Value | Window max | Warn | Fail | Status |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Visible Objects | World Space | objects | 0.00 | 10.00 | 320.00 | 480.00 | ok |
| Occluded Objects | World Space | objects | 0.00 | 0.00 | 320.00 | 480.00 | ok |
| Heard Events | World Space | events | 0.00 | 0.00 | 96.00 | 120.00 | ok |
| Memory Entries | Agent Memory | entries | 0.00 | 8.00 | 96.00 | 120.00 | ok |
| Mean Confidence | Agent Memory | ratio (0..1) | 0.00 | 1.00 | 0.25 | 0.05 | ok |
| Evictions | Agent Memory | entries | 2.00 | 2.00 | none | none | ok |

Thresholds are capacity guards; behavior is checked by the script.

## Debug Layers

- Bones: on
- Joints: on
- Axes: off
- Balance: on
- Bounds: off
- Facing: on
- Ground Contact: on
- Wireframe: off

## Body Definition

- Head 0.90, neck 1.00, shoulder 0.94
- Chest 1.06/1.12, waist 1.10, pelvis 1.04
- Arm 1.00/1.04, leg 1.00/1.06
- Hand 1.00, foot 1.00, joint 1.00
- Mesh quality: limb 24, torso 28, cloth 14, sphere 22/30, boot 18, shadow 32
- Proportion audit (rest): height 1.72 m, heads tall 6.35, shoulder/hip 1.38 (0.59 / 0.43 m), leg/height 0.42, arm span/height 0.96 (1.64 m)
