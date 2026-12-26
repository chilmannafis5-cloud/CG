# Character Laboratory Diagnostic Report

## Environment

- Window: 1280 x 720
- State: Idle | Breathing
- Paused: no
- Turntable: off

## Preview Pose

- Speed: 0.00 m/s
- Facing: 1.36 deg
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
- Build time: 2.39 ms

## Skeleton

- Joints: 54
- Selected joint: Root
- Parent: none
- Local position: 0.00, 0.00, 0.00
- Local rotation: 0.00, 1.36, 0.00 deg
- World position: 0.00, 0.00, 0.00

## Animation

- Time: 5.50
- Gait phase: 0.00
- Locomotion: 0.00
- Sprint: 0.00
- Slow: 0.00
- Air: 0.00
- Dodge: 0.00
- Landing: 0.00
- Turn: -0.00
- Guard pressure: 0.00
- Guard broken: 0.00
- Impact energy: 0.00
- Combat intent weights: Ready=1.00 Guard=0.00 Attack=0.00 Evade=0.00 Recovery=0.00 Stagger=0.00

## Performance

- Frame: 5.32 ms
- FPS: 187.47
- Draw calls: n/a (rlgl)
- Mesh build: 2.39 ms
- Update: 0.02 ms
- Presentation: 0.01 ms
- Scene 3D: 3.35 ms
- UI: 1.54 ms
- GPU timing: not exposed by raylib/rlgl

## Biomechanics Validation

- Samples: 330
- Warnings: 0
- Failures: 0
- Baseline scenario: Core Interactions
- Trunk joint angles (deg): 7.65, 3.28, 0.00, 7.25

| Metric | Frame | Unit | Value | Window max | Warn | Fail | Status | Baseline delta |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Pelvis Pitch | Character Space | deg | 1.95 | 1.95 | 10.00 | 18.00 | ok | -0.00 |
| Pelvis Yaw | Character Space | deg | 0.34 | 0.34 | 30.00 | 45.00 | ok | -0.00 |
| Pelvis Roll | Character Space | deg | 0.26 | 0.40 | 10.00 | 18.00 | ok | +0.00 |
| Max Trunk Joint Angle | Local Joint Space | deg | 7.65 | 8.35 | 35.00 | 50.00 | ok | -0.00 |
| Max Joint Angular Speed | Local Joint Space | deg/s | 3.36 | 5.31 | 720.00 | 1440.00 | ok | +0.00 |
| Max Frame Transform Delta | Local Joint Space | m | 0.00 | 0.00 | 0.01 | 0.03 | ok | -0.00 |
| Max Bone Length Error | World Space (length), compared against Model Space rest | % | 0.00 | 0.00 | 0.50 | 2.00 | ok | -0.00 |
| COM Lateral Offset | World Space | m | 0.04 | 0.04 | 0.22 | 0.35 | ok | +0.00 |
| COM Acceleration | World Space | m/s^2 | 0.01 | 0.02 | 60.00 | 120.00 | ok | -0.00 |
| Foot Slip Speed | World Space | m/s | 0.00 | 0.00 | 2.50 | 5.00 | ok | +0.00 |
| Foot Penetration | World Space | m | 0.00 | 0.00 | 0.02 | 0.06 | ok | +0.00 |
| Symmetry Error | Local Joint Space | deg | 1.15 | 1.15 | 20.00 | 40.00 | ok | -0.00 |
| Root Vertical Error | World Space | m/s | 0.00 | 0.00 | 0.75 | 2.00 | ok | +0.00 |
| Weapon Tip Speed | World Space | m/s | 0.01 | 0.02 | 12.00 | 24.00 | ok | +0.00 |
| Impact Impulse | World Space (event scalar) | 1 | 0.00 | 0.00 | 1.20 | 2.00 | ok | +0.00 |
| Impact Response Angle | Local Joint Space | deg | 0.00 | 0.00 | 30.00 | 45.00 | ok | +0.00 |

Status is worst-case over the retained window; Value is instantaneous.


### Validation Warnings

- none

## World & Interaction

- Scenario: Core Interactions
- Objects: 5
- Script: 20 steps, 20 passed, 0 failed
- Broad phase: 10 indexed entries
- Actor 1: 0.00, 0.00, -0.60 | carrying: none
- Actor 2: 2.00, 0.00, 2.00 | carrying: none
- Target: Training Dummy at 1.17 m | prompt: Push Training Dummy

| Step | Kind | Interaction | Actor | Target | Result | Expected | Status |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | Interaction | Inspect | 1 | Crate | ok | ok | PASS |
| 2 | Interaction | Push | 1 | Crate | ok | ok | PASS |
| 3 | Interaction | Pick Up | 1 | Crate | ok | ok | PASS |
| 4 | Interaction | Pick Up | 1 | Lantern | already carrying | already carrying | PASS |
| 5 | Interaction | Carry | 1 | Crate | ok | ok | PASS |
| 6 | Interaction | Use | 1 | Crate | missing capability | missing capability | PASS |
| 7 | Interaction | Drop | 1 | Crate | ok | ok | PASS |
| 8 | Interaction | Use | 1 | Lantern | ok | ok | PASS |
| 9 | Interaction | Use | 1 | Lantern | ok | ok | PASS |
| 10 | Interaction | Activate | 1 | Lever | ok | ok | PASS |
| 11 | Interaction | Activate | 1 | Chest | locked | locked | PASS |
| 12 | Interaction | Inspect | 1 | Chest | ok | ok | PASS |
| 13 | Interaction | Push | 1 | Training Dummy | out of reach | out of reach | PASS |
| 14 | Interaction | Approach | 1 | Training Dummy | ok | ok | PASS |
| 15 | Interaction | Approach | 1 | Training Dummy | ok | ok | PASS |
| 16 | Interaction | Approach | 1 | Training Dummy | ok | ok | PASS |
| 17 | Interaction | Approach | 1 | Training Dummy | ok | ok | PASS |
| 18 | Interaction | Push | 1 | Training Dummy | ok | ok | PASS |
| 19 | Interaction | Pick Up | 1 | Training Dummy | missing capability | missing capability | PASS |
| 20 | Interaction | Drop | 1 | Crate | not carrying | not carrying | PASS |

### Object States

| Id | Kind | Position | State | Activation | Owner | Durability | Tags | Contents | Metadata |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 6 | Crate | 0.00, 0.00, -0.35 | Idle | Inactive | 0 | 35.00/60.00 | Interactable|Carryable|Pushable |  | weight=12, stack=1, fragile=true, density=0.42, finish="lacquer" |
| 7 | Lantern | 0.50, 0.00, -1.00 | In Use | Inactive | 0 | 40.00/40.00 | Interactable|Carryable|Usable |  |  |
| 8 | Lever | -0.60, 0.00, -0.90 | In Use | Active | 0 | 100.00/100.00 | Interactable|Usable|Activatable |  |  |
| 9 | Training Dummy | 0.00, 0.00, -1.77 | Idle | Inactive | 0 | 275.00/300.00 | Interactable|Pushable |  |  |
| 10 | Chest | -0.80, 0.00, 0.00 | Focused | Inactive | 0 | 100.00/100.00 | Interactable|Activatable|Locked |  |  |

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
