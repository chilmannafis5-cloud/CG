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

- Preset: Front
- Distance: 2.60 m
- Pitch: 4.58 deg
- Yaw: 180.00 deg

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
- Build time: 2.88 ms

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

- Frame: 5.23 ms
- FPS: 176.68
- Draw calls: n/a (rlgl)
- Mesh build: 2.88 ms
- Update: 0.01 ms
- Presentation: 0.01 ms
- Scene 3D: 3.17 ms
- UI: 1.67 ms
- GPU timing: not exposed by raylib/rlgl

## Biomechanics Validation

- Samples: 1320
- Warnings: 0
- Failures: 0
- Baseline scenario: Collision & Index
- Trunk joint angles (deg): 6.25, 3.98, 0.00, 6.77

| Metric | Frame | Unit | Value | Window max | Warn | Fail | Status | Baseline delta |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Pelvis Pitch | Character Space | deg | 1.95 | 1.95 | 10.00 | 18.00 | ok | -0.00 |
| Pelvis Yaw | Character Space | deg | 0.34 | 0.34 | 30.00 | 45.00 | ok | +0.00 |
| Pelvis Roll | Character Space | deg | 0.12 | 0.40 | 10.00 | 18.00 | ok | -0.00 |
| Max Trunk Joint Angle | Local Joint Space | deg | 6.77 | 8.35 | 35.00 | 50.00 | ok | -0.00 |
| Max Joint Angular Speed | Local Joint Space | deg/s | 3.36 | 5.31 | 720.00 | 1440.00 | ok | +0.00 |
| Max Frame Transform Delta | Local Joint Space | m | 0.00 | 0.00 | 0.01 | 0.03 | ok | +0.00 |
| Max Bone Length Error | World Space (length), compared against Model Space rest | % | 0.00 | 0.00 | 0.50 | 2.00 | ok | -0.00 |
| COM Lateral Offset | World Space | m | 0.03 | 0.04 | 0.22 | 0.35 | ok | -0.00 |
| COM Acceleration | World Space | m/s^2 | 0.02 | 0.02 | 60.00 | 120.00 | ok | +0.00 |
| Foot Slip Speed | World Space | m/s | 0.00 | 0.00 | 2.50 | 5.00 | ok | +0.00 |
| Foot Penetration | World Space | m | 0.00 | 0.00 | 0.02 | 0.06 | ok | +0.00 |
| Symmetry Error | Local Joint Space | deg | 1.15 | 1.15 | 20.00 | 40.00 | ok | -0.00 |
| Root Vertical Error | World Space | m/s | 0.00 | 0.00 | 0.75 | 2.00 | ok | +0.00 |
| Weapon Tip Speed | World Space | m/s | 0.02 | 0.02 | 12.00 | 24.00 | ok | -0.00 |
| Impact Impulse | World Space (event scalar) | 1 | 0.00 | 0.00 | 1.20 | 2.00 | ok | +0.00 |
| Impact Response Angle | Local Joint Space | deg | 0.00 | 0.00 | 30.00 | 45.00 | ok | +0.00 |

Status is worst-case over the retained window; Value is instantaneous.


### Validation Warnings

- none

## World & Interaction

- Scenario: Collision & Index
- Objects: 4
- Script: 12 steps, 12 passed, 0 failed
- Broad phase: 6 indexed entries
- Actor 1: 0.00, 0.00, 0.00 | carrying: none
- Actor 2: 1.50, 0.00, -0.20 | carrying: none
- Target: Crate at 1.17 m | prompt: Crate (broken)

| Step | Kind | Interaction | Actor | Target | Result | Expected | Status |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | Resolve Overlaps | - | 1 | - | 1 | 1 | PASS |
| 2 | Interaction | Push | 1 | Crate | ok | ok | PASS |
| 3 | Interaction | Push | 1 | Crate | ok | ok | PASS |
| 4 | Interaction | Push | 1 | Crate | ok | ok | PASS |
| 5 | Interaction | Push | 1 | Crate | ok | ok | PASS |
| 6 | Interaction | Push | 1 | Crate | ok | ok | PASS |
| 7 | Interaction | Push | 1 | Crate | ok (blocked) | ok (blocked) | PASS |
| 8 | Interaction | Push | 1 | Crate | ok (blocked) | ok (blocked) | PASS |
| 9 | Interaction | Push | 2 | Crate | ok | ok | PASS |
| 10 | Interaction | Push | 2 | Crate | ok (blocked) | ok (blocked) | PASS |
| 11 | Spatial Query | - | 1 | - | 4 | 4 | PASS |
| 12 | Spatial Query | - | 1 | - | 1 | 1 | PASS |

### Object States

| Id | Kind | Position | State | Activation | Owner | Durability | Tags | Contents | Metadata |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 18 | Crate | 0.00, 0.00, -1.17 | Idle | Inactive | 0 | 0.00/100.00 | Interactable|Pushable |  |  |
| 19 | Barrel | 0.47, 0.00, -0.80 | Idle | Inactive | 0 | 100.00/100.00 | Interactable|Pushable |  |  |
| 20 | Training Dummy | 0.00, 0.00, -1.60 | Idle | Inactive | 0 | 100.00/100.00 | Interactable|Pushable |  |  |
| 21 | Crate | 1.50, 0.00, -0.90 | Idle | Inactive | 0 | 50.00/100.00 | Interactable|Pushable |  |  |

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
