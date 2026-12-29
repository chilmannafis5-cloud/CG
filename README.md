# Cultivation Game Prototype

A real-time 2.5D ARPG/RTS **cultivation game** prototype built as a procedural vector engine
in C++17 with raylib. The world is an infinite isometric canvas generated procedurally from
math; every visible thing is drawn from procedural vector shapes (no textures, no sprites,
no bloom).

The intended game starts with a newly created cultivator in a fortified mountain village,
gathering Spirit Stones (Primeval Stones) and offering them at the Spirit Altar to refine
their cultivation aperture. Character creation and innate aptitude are not implemented yet —
see `docs/DESIGN.md` §12 for the intended design.

## Build & Run

Requirements: Windows + MSYS2 ucrt64 (`gcc`, `cmake`, `ninja`, `raylib`).

```bat
build.bat            :: configure (first time) + build
build.bat run        :: build and launch the game
build.bat smoke      :: headless deterministic self-test
build.bat capture    :: save verification screenshots to build\captures
build.bat soak [N]   :: 1-60 day soak (default 15)
build.bat clean      :: wipe build\ and rebuild from scratch
```

The executable is written to `build\reverend_engine.exe`.

## Controls

| Input | Action |
|---|---|
| `WASD` | Move (screen-relative) |
| Mouse | Aim the sabre and ranged technique |
| `LMB` / `J` | Crescent Sabre slash |
| `Q` | Ranged qi/moonlight technique (curved Bézier projectile) |
| `RMB` (hold) | Guard - blocks frontal hits, short raise = parry |
| `Shift` / `Space` | Dodge roll (invulnerable, along a Bézier arc) |
| `E` | Offer stones at the altar, trade with the merchant, donate 1 stone at the clan pavilion (if nearby, treasury not full), villager dialogue |
| `C` / `Tab` | Toggle Locked (ARPG) / RTS camera |
| Wheel | Zoom (close-up down to the character's brushstrokes) |
| `Z` / `X` | Rotate the view smoothly (also `MMB` drag in Locked view) |
| `RMB` (RTS) | Move order / `MMB` drag to pan |
| `Esc` / `P` | Pause |
| `H` / `F1` | Field manual (help) |
| `Enter` | Confirm / begin |
| `R` | Restart on victory/defeat screens |
| `Q` | Quit (title, pause menu, end screens) |

## The Loop

Gather five Spirit Stones (they lie around the village; beasts and rogue cultivators drop
more), then follow the gold marker to the Spirit Altar and press `E`. Win by refining the
aperture; lose if your character falls.

The village is alive around you: villagers wander the streets, the market square trades
by its well, and the merchant there will sell a spirit draught (heals 45, restores stamina)
for one stone. Combat is deliberately punishing - hounds and rogue cultivators hit hard,
so guard, parry or dodge rather than trading blows.

The top-right readout shows your position, the position under the cursor, zoom and view
rotation, so you can dictate exact world coordinates for anything you want added.

The village runs on its own clock and schedule: farmers draw water, guards man the towers,
students attend the academy, elders hold the pavilion, peddlers tend the market - and at
night everyone goes home. The project is simulation-first: see `docs/DESIGN.md` §11 for the
governing plan and the layer status.

## Repository Layout

```
src/
  main.cpp              window, fixed-step loop, input mapping, CLI dispatch
  verify/               verification harness: smoke, capture, soak
  core/                 math, palette, Painter (batched rlgl triangles), camera, audio
  world/                infinite procedural world (chunks, props) + its renderer
  sim/                  standalone camera-independent simulation
  game/                 input/camera shell and presentation/UI
assets/fonts/           Cinzel + Spectral (SIL OFL)
docs/DESIGN.md          legacy idea behind the engine (visual constitution superseded by docs/WITNESS_CHARTER.md)
docs/WITNESS_CHARTER.md binding pre-registered Witness design charter + Phase 2 Go/No-Go
HANDOVER.md             state of the project for the next agent
CHANGELOG.md            what changed, when
```

**Current status:** The existing isometric procedural vector renderer is a frozen
prototype/baseline only - Witness presentation features are **not** implemented.
`docs/WITNESS_CHARTER.md` is binding for future presentation and the Phase 2 Witness
Proof Slice Go/No-Go decision.

The build copies the required runtime DLLs (`libraylib`, `glfw3`, MinGW runtime) next to the
executable, so `build\reverend_engine.exe` runs on its own - no MSYS2 shell needed.

`HANDOVER.md` is the authoritative status document. `docs/DESIGN.md` explains the
original "Vector Manim" idea mapped to the code; its visual constitution is legacy
and superseded by `docs/WITNESS_CHARTER.md`.
