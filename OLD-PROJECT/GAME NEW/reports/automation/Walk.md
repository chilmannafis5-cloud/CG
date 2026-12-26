# Character Laboratory Diagnostic Report

## Environment

- Window: 1280 x 720
- State: Walk | Cruising
- Paused: no
- Turntable: off

## Preview Pose

- Speed: 2.20 m/s
- Facing: -33.87 deg
- Grounded: yes
- Dodging: no
- Position: 0.00, 0.00, 0.00
- Velocity: 1.23, 0.00, -1.83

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
- Build time: 4.19 ms

## Skeleton

- Joints: 54
- Selected joint: Root
- Parent: none
- Local position: 0.00, 0.00, 0.00
- Local rotation: 0.00, -33.87, 0.00 deg
- World position: 0.00, 0.00, 0.00

## Animation

- Time: 11.00
- Gait phase: 5.76
- Locomotion: 0.32
- Sprint: 0.32
- Slow: 0.08
- Air: 0.00
- Dodge: 0.00
- Landing: 0.00
- Turn: -0.02
- Guard pressure: 0.00
- Guard broken: 0.00
- Impact energy: 0.00
- Hit reaction: 0.00
- Stop settle: 0.00
- Attack phase: None (opening 0.00, signal 0.00, active 0.00, end pose 0.00, return 0.00)
- Combat intent weights: Ready=1.00 Guard=0.00 Attack=0.00 Evade=0.00 Recovery=0.00 Stagger=0.00 Parry=0.00

## Performance

- Frame: 8.10 ms
- FPS: 119.71
- Draw calls: n/a (rlgl)
- Mesh build: 4.19 ms
- Update: 0.02 ms
- Presentation: 0.02 ms
- Scene 3D: 4.95 ms
- UI: 2.89 ms
- GPU timing: not exposed by raylib/rlgl

## Biomechanics Validation

- Samples: 660
- Warnings: 0
- Failures: 0
- Baseline scenario: Walk
- Trunk joint angles (deg): 4.58, 3.73, 0.00, 1.90

| Metric | Frame | Unit | Value | Window max | Warn | Fail | Status | Baseline delta |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Pelvis Pitch | Character Space | deg | 1.51 | 1.51 | 10.00 | 18.00 | ok | +0.74 |
| Pelvis Yaw | Character Space | deg | 1.81 | 6.14 | 30.00 | 45.00 | ok | +0.81 |
| Pelvis Roll | Character Space | deg | 0.60 | 1.66 | 10.00 | 18.00 | ok | +0.03 |
| Max Trunk Joint Angle | Local Joint Space | deg | 4.58 | 5.84 | 35.00 | 50.00 | ok | +1.28 |
| Max Joint Angular Speed | Local Joint Space | deg/s | 56.48 | 66.85 | 720.00 | 1440.00 | ok | -0.50 |
| Max Frame Transform Delta | Local Joint Space | m | 0.00 | 0.00 | 0.01 | 0.03 | ok | +0.00 |
| Max Bone Length Error | World Space (length), compared against Model Space rest | % | 0.00 | 0.00 | 0.50 | 2.00 | ok | +0.00 |
| COM Lateral Offset | World Space | m | 0.01 | 0.03 | 0.22 | 0.35 | ok | -0.01 |
| COM Acceleration | World Space | m/s^2 | 0.32 | 1.24 | 60.00 | 120.00 | ok | +0.04 |
| Foot Slip Speed | World Space | m/s | 0.75 | 0.94 | 2.50 | 5.00 | ok | +0.00 |
| Foot Penetration | World Space | m | 0.00 | 0.00 | 0.02 | 0.06 | ok | +0.00 |
| Symmetry Error | Local Joint Space | deg | 0.00 | 0.00 | 20.00 | 40.00 | ok | +0.00 |
| Root Vertical Error | World Space | m/s | 0.00 | 0.00 | 0.75 | 2.00 | ok | +0.00 |
| Weapon Tip Speed | World Space | m/s | 0.91 | 1.61 | 12.00 | 24.00 | ok | -0.05 |
| Impact Impulse | World Space (event scalar) | 1 | 0.00 | 0.00 | 1.20 | 2.00 | ok | +0.00 |
| Impact Response Angle | Local Joint Space | deg | 0.00 | 0.00 | 30.00 | 45.00 | ok | +0.00 |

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
