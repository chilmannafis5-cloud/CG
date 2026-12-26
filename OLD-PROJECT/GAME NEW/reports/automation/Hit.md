# Character Laboratory Diagnostic Report

## Environment

- Window: 1280 x 720
- State: Hit | Settling
- Paused: no
- Turntable: off

## Preview Pose

- Speed: 0.00 m/s
- Facing: -0.00 deg
- Grounded: yes
- Dodging: no
- Position: 0.00, 0.00, 0.00
- Velocity: 0.00, 0.00, -0.00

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
- Local rotation: 0.00, -0.00, 0.00 deg
- World position: 0.00, 0.00, 0.00

## Animation

- Time: 66.00
- Gait phase: 4.56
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
- Hit reaction: 0.01
- Stop settle: 0.00
- Attack phase: None (opening 0.00, signal 0.00, active 0.00, end pose 0.00, return 0.00)
- Combat intent weights: Ready=0.00 Guard=0.00 Attack=0.00 Evade=0.00 Recovery=1.00 Stagger=0.00 Parry=0.00

## Performance

- Frame: 6.73 ms
- FPS: 192.62
- Draw calls: n/a (rlgl)
- Mesh build: 4.19 ms
- Update: 0.02 ms
- Presentation: 0.02 ms
- Scene 3D: 3.59 ms
- UI: 2.97 ms
- GPU timing: not exposed by raylib/rlgl

## Biomechanics Validation

- Samples: 3960
- Warnings: 0
- Failures: 0
- Baseline scenario: none
- Trunk joint angles (deg): 0.89, 0.15, 0.00, 2.84

| Metric | Frame | Unit | Value | Window max | Warn | Fail | Status | Baseline delta |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Pelvis Pitch | Character Space | deg | 0.01 | 9.17 | 10.00 | 18.00 | ok | n/a |
| Pelvis Yaw | Character Space | deg | 0.00 | 0.21 | 30.00 | 45.00 | ok | n/a |
| Pelvis Roll | Character Space | deg | 0.32 | 0.40 | 10.00 | 18.00 | ok | n/a |
| Max Trunk Joint Angle | Local Joint Space | deg | 2.84 | 30.86 | 35.00 | 50.00 | ok | n/a |
| Max Joint Angular Speed | Local Joint Space | deg/s | 4.75 | 983.68 | 720.00 | 1440.00 | WARN | n/a |
| Max Frame Transform Delta | Local Joint Space | m | 0.00 | 0.02 | 0.01 | 0.03 | WARN | n/a |
| Max Bone Length Error | World Space (length), compared against Model Space rest | % | 0.00 | 0.00 | 0.50 | 2.00 | ok | n/a |
| COM Lateral Offset | World Space | m | 0.01 | 0.15 | 0.22 | 0.35 | ok | n/a |
| COM Acceleration | World Space | m/s^2 | 0.29 | 63.20 | 60.00 | 120.00 | WARN | n/a |
| Foot Slip Speed | World Space | m/s | 0.00 | 0.00 | 2.50 | 5.00 | ok | n/a |
| Foot Penetration | World Space | m | 0.00 | 0.00 | 0.02 | 0.06 | ok | n/a |
| Symmetry Error | Local Joint Space | deg | 0.00 | 0.00 | 20.00 | 40.00 | ok | n/a |
| Root Vertical Error | World Space | m/s | 0.00 | 0.00 | 0.75 | 2.00 | ok | n/a |
| Weapon Tip Speed | World Space | m/s | 0.06 | 31.04 | 12.00 | 24.00 | FAIL | n/a |
| Impact Impulse | World Space (event scalar) | 1 | 0.00 | 0.00 | 1.20 | 2.00 | ok | n/a |
| Impact Response Angle | Local Joint Space | deg | 0.00 | 0.00 | 30.00 | 45.00 | ok | n/a |

Status is worst-case over the retained window; Value is instantaneous.


### Validation Warnings

- Max Joint Angular Speed = 983.68 deg/s window max (WARN; warn 720.00, fail 1440.00)
- Max Frame Transform Delta = 0.02 m window max (WARN; warn 0.01, fail 0.03)
- COM Acceleration = 63.20 m/s^2 window max (WARN; warn 60.00, fail 120.00)
- Weapon Tip Speed = 31.04 m/s window max (FAIL; warn 12.00, fail 24.00)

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
