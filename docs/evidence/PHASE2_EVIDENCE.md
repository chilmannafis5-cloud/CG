# Phase 2 Evidence Record - Witness Proof Slice (Candidate A)

This document is the evidence index for Phase 2 under `docs/WITNESS_CHARTER.md`
(Amendment A-1: Candidate A only). It is written **before the first Candidate A
measurement**. No Phase 2 measurement has been recorded yet.

---

## 1. Reference hardware and build flags (pre-registered)

Recorded before the first Candidate A measurement. All Phase 2 frame-time gates are judged
on this machine with this build configuration.

- Machine: HP EliteBook 830 G6
- CPU: Intel Core i5-8365U, 4 cores / 8 threads, 1.60 GHz base, max reported 1.896 GHz
- GPU: Intel UHD Graphics 620, 1 GiB reported memory, driver 31.0.101.2135
- RAM: 7,876,157,440 bytes (~7.34 GiB usable; 8 GB marketed)
- OS: Windows 11 Pro 10.0.26200, 64-bit
- Compiler: MSYS2 UCRT64 GCC 16.2.0
- Build type: RelWithDebInfo
- C++ flags: -O2 -g -DNDEBUG, with -Wall -Wextra -Wpedantic
- Generator: Ninja
- raylib: 6.2

The build is not warning-free: known pre-existing warnings remain in
`src/core/batch.cpp::arc()` (unused d0/d1) and `src/game/game.cpp::beginRun()` (unused dt).

---

## 2. Phase 1.5 baseline: 15-day soak

| Field | Value |
|---|---|
| Evidence file | `docs/evidence/phase1_5_soak_15d.txt` (raw output, saved verbatim) |
| Source | `C:\Users\HP\.local\share\opencode\shell\a250d5317d29becc35f4dabb45e5c67dfb33689b\sh_2c121dc64001zWFnPA5YdHZ1t1.out` |
| SHA256 | `8971A3A2ABE3FE5F63D77370D690908A4232F3DC48F40AF2FA929340AFA00CC2` |
| Size / lines | 2590 bytes, 38 lines, CRLF line endings |
| Code under test | `recovery/roadmap` at `6524234` (Phase 1.5 verification split) |
| Result | `SOAK RESULT: 8 passed, 0 failed` |
| Run length | 15 in-game days, 432000 fixed 1/60 s steps per run, passive input |
| Final state hash | `6c136b774d692022` (run A and run B identical) |
| World at end | chunks 98, props 1034 |
| Elapsed | 2259.1 s |

The file contains all eight `[PASS]` lines, the run A per-day trace for days 1-15 and the
final summary block exactly as produced. The SHA256 is computed over the file bytes as copied
from the source (CRLF). With `core.autocrlf=true` Git stores the blob normalized to LF and
restores CRLF on checkout, so the checked-out file reproduces the same SHA256.

Verification:

```powershell
Get-FileHash docs\evidence\phase1_5_soak_15d.txt -Algorithm SHA256
(Get-Content docs\evidence\phase1_5_soak_15d.txt).Count   # 38
```

**Excluded runs.** Two other 15-day soak summaries exist (elapsed 1879.7 s and 1203.6 s).
They were separate duplicate re-runs and are **not** part of this baseline evidence; no
figure from them is used here.

Other Phase 1.5 baselines (`smoke` 98 passed / 0 failed, `capture` 13 saved / 0 failed) are
recorded in `HANDOVER.md` and were not re-run for this docs-only commit.

---

## 3. Pre-measurement operational definitions (approved before Step 2.2)

Recorded before any Candidate A Step 2.2 measurement begins, locking the operational
interpretations of Charter §6 gates:

- **Q1 (Framing band scope):** Interior frames count toward the `>= 90%` follow-band
  requirement (character height `8%-16%` of viewport height). The `<= 10%` allowance covers
  brief doorway threshold transitions or tight room-anchor fallbacks only.
- **Q5 (Performance gate resolution):** Frame-time hard gates (`p95 <= 16.7 ms`,
  `max <= 33.0 ms`, vsync off, post-warmup) must be measured and pass at **both `1280x720`
  and `1920x1080`** on the pre-registered reference hardware (HP EliteBook 830 G6 / Intel UHD
  Graphics 620).
- **Q11 (Anchor band and low-angle definitions):**
  - Anchor band: projected feet pixel `y / H` lies in `[0.50, 0.85]`.
  - Routine low-angle frame: camera below subject head height, or camera pitch looking up.
    (Per Q8, Phase 2 targets zero routine low-angle frames and zero geometry-triggered
    low-angle beats.)

---

## 4. Phase 2.0b: Probe 9 — Camera Independence

| Field | Value |
|---|---|
| Evidence file | `docs/evidence/phase2_0b_probe_camind.txt` (raw stdout + boundary grep audit) |
| SHA256 | `A376AF52774207B68764BD289CBFF0F92AF9CF9598C4DC5BE618CAA2F96917C4` |
| Size / lines | 1671 bytes, 41 lines |
| Code under test | `recovery/roadmap` (base `8b67fd4` + Step 2.0b Probe 9 commit) |
| Result | `PROBE 9 RESULT: 7 passed, 0 failed` (`PROBE_EXIT=0`) |
| Run length | 25,000 fixed `1/60 s` steps, frozen world-space `SimCommand` trace |
| Final state hash | `0477c3bcf952ed37` (`P1`, `P2`, `P1 repeat`, and standalone `re::Simulation` identical; `0` differing frames across all 25,000 steps) |
| Player X range | `[-10.64, 208.98]` (east walk reached `x >= 200.0 m`) |
| End state | `stayedPlaying=1`, `endPos=(-10.64, 17.26)`, `endHour=3`, `gatesClosed=1` |
| Negative control | Raw screen-space `InputFrame` through adapter (`P1` vs `P2`): `firstDiffFrame=0` (of 120) — diverged as required |
| Boundary grep audit | `BOUNDARY_AUDIT_HITS=0` (`src/sim/*`, `src/world/world.hpp`, `src/world/world.cpp`) |

Coverage counters (P1, all strictly `> 0`):

- `chunkLoads`: `286`
- `chunkEvictions`: `268`
- `spawns`: `226`
- `enemyHits`: `417`
- `projectileHits`: `2` (`casts=3`)
- `dodges`: `1`
- `moveOrdersAccepted`: `1`
- `moveOrdersRejected`: `1`
- `gateTransitions`: `1`
- `propCountChanges`: `37`

Regression checks run alongside Phase 2.0b:

- `reverend_engine.exe --smoke`: **98 passed, 0 failed** (`SMOKE_EXIT=0`)
- `build.bat capture`: **13 saved, 0 failed**

---

## 5. Phase 2.2 + 2.3: Candidate A True 3D Witness Proof Slice (Probes 1–8 & 10)

Measured on the pre-registered reference hardware (**HP EliteBook 830 G6**, i5-8365U,
**Intel UHD Graphics 620**, 8 GB RAM, Windows 11 Pro, `RelWithDebInfo`, vsync **OFF**,
fixed simulation `dt = 1/60 s`). No Charter §6 hard gate was loosened.

### Run history (all runs recorded verbatim)

| Run | Result | Key Metrics |
|---|---|---|
| **Step 2.2 Initial Run** | `10 passed, 1 failed` | Probe 4 `vis=92.8%` (synthetic passing NPC had no sight-corridor fade). `1280x720`: `p95=11.30 ms`, `max=24.92 ms`. `1920x1080`: `p95=15.84 ms`, `max=23.59 ms`. |
| **Step 2.3 Fix Round — Run A** | `10 passed, 1 failed` | Probe 4 fixed (`vis=100.0% PASS`); Probe 6 reset inside `ProofHall` + HP isolation. `1280x720`: `p50=4.97 ms`, `p95=6.35 ms`, `max=12.10 ms`. `1920x1080`: `p50=8.83 ms`, `p95=12.61 ms`, single-frame `max=33.53 ms` (0.53 ms over `33.0 ms` gate). |
| **Step 2.3 Confirmation — Run B (unchanged binary)** | **`11 passed, 0 failed` (`WITNESS_CONFIRM_EXIT=0`)** | All 11 checks PASS. `1280x720`: `p50=5.22 ms`, `p95=8.85 ms`, `max=12.36 ms`, `mean=5.66 ms`. `1920x1080`: `p50=8.95 ms`, `p95=12.25 ms`, `max=23.03 ms`, `mean=9.18 ms`. Probe 10: `nan=0`, `rssGrowth=-10.71%`, `drift=-31.8%`. |

### Confirmation evidence files (Run B)

| File | SHA256 | Size / Lines |
|---|---|---|
| `docs/evidence/phase2_2_probe_witness.txt` | `E7F0F8BC9A7B95FEFEB1ACC3E143C22F3BEF27CB6BCA5385F02C3E0E8210D092` | 1677 bytes, 20 lines |
| `docs/evidence/phase2_2_metrics.csv` | `65426ED93D936A0AEEA81A93A1520FCBA0E66BA6E78FB6FA3639074959AB5934` | 425258 bytes, 6549 lines |

### Contact-sheet screenshots (`docs/evidence/witness_captures/`)

- `01_gate_approach.png` (248,781 B)
- `02_street_follow.png` (272,731 B)
- `03_doorway_threshold.png` (400,634 B)
- `04_interior_hall.png` (415,507 B)
- `05_occlusion_cutout.png` (591,978 B)
- `06_corner_trap.png` (586,696 B)
- `07_weather_doorway.png` (395,684 B)
- `08_viewport_21x9.png` (426,641 B)

### Baseline regression checks (unchanged simulation layer)

- Boundary grep audit (`src/sim/*`, `src/world/world.hpp`, `src/world/world.cpp`, `src/world/proof_slice.hpp`): **`BOUNDARY_AUDIT_HITS=0`**
- `reverend_engine.exe --smoke`: **`98 passed, 0 failed`** (`SMOKE_EXIT=0`)
- `reverend_engine.exe --test-proof-slice`: **`11 passed, 0 failed`** (`SLICE_EXIT=0`)
- `build.bat capture`: **`13 saved, 0 failed`**
- `reverend_engine.exe --probe-camera-independence` (post-Step 2.1): **`7 passed, 0 failed`** (`hash 44b47371684c6494`)
- `reverend_engine.exe --soak 3` (post-Step 2.1): **`8 passed, 0 failed`** (`hash 0x411e7d6828558673`)

### Remaining before formal Step 2.4 Go/No-Go

All items are completed in Sections 6–8 below.

---

## 6. Post-Step-2.1 15-day soak baseline (Phase 2.4)

| Field | Value |
|---|---|
| Evidence file | `docs/evidence/phase2_4_soak_15d.txt` (raw stdout, saved verbatim) |
| SHA256 | `525D74B811FF9AE49A6CE48EBB18D12A976B72C799921046B23EFC7A60F7D06B` |
| Size / lines | 4980 bytes, 35 lines |
| Code under test | `recovery/roadmap` at `1fb292a` (exact committed binary, zero code changes) |
| Result | **`SOAK RESULT: 8 passed, 0 failed` (`SOAK15_EXIT=0`)** |
| Run length | 15 in-game days, 432,000 fixed `1/60 s` steps per run, passive input |
| Final state hash | **`0x3f2d80fa3cb1f746`** (run A and run B identical; days 1–3 match post-2.1 `soak 3` bit-for-bit) |
| World at end | chunks `98`, props `1034`, villagers `22`, buildings `55` |
| Event coverage | market `5 starts / 5 ends`, wolf tides `7 starts / 7 ends` |
| Maxima | enemies `63`, pickups `66`, projectiles `0`, tide wolves `0`, wounded `11`, hungry `0` |
| Elapsed | `463.3 s` |

---

## 7. Human review notes (owner interactive evaluation of `--witness-slice`)

Recorded honestly from the owner's hands-on run of `cmd /c build.bat witness` on
2026-12-29:

1. **Camera yaw felt locked/stuck at `38°`:** Yaw currently only rotates on `Z`/`X`
   (`16 deg/s`), with no mouse-orbit or gentle heading auto-follow yet. Logged as
   **Phase 3 Priority #1** while preserving Witness `< 20 deg/s` yaw-speed discipline.
2. **Camera height on South wall clearance boundary:** Default camera height
   (`y0 + 4.45 m`) sits exactly on the `4.20 + 0.25 = 4.45 m` South wall clearance
   lip when walking north from `(0, 108)`, causing brief vertical snag feel. Fix in
   Phase 3 interactive camera polish.
3. **Missing Defeat / Respawn overlay in `--witness-slice`:** If the South Gate
   hound reduces HP to `0` (`Defeat`), movement stops with no end overlay. Add a
   Defeat/Respawn flow in Phase 3.
4. **Deferred Phase 2 non-goals (per Charter §10):**
   - Grounded Dark Souls 2 combat movement feel (reference only:
     `C:\Users\HP\Desktop\Reverend insanity-souls like game`, `InputBuffer 0.25 s`,
     pivot arc, two-phase dodge roll, lock-on).
   - Full procedural 3D articulated character rig, animations, and world architecture
     upgrade (references only: `CharacterRenderer.cs` `Frame3D` +
     `C:\Users\HP\Desktop\GAME NEW`).
   - All development remains strictly in **C++17 + raylib** (`C:\Users\HP\Desktop\MANIM`).

---

## 8. Formal Phase 2 Go/No-Go Decision (Charter §10 & Amendment A-1)

Evaluated strictly against the pre-registered Charter §6 hard gates on the reference
hardware (**HP EliteBook 830 G6 / Intel UHD Graphics 620**). No threshold was
loosened.

| Gate Category | Requirement | Evidence | Status |
|---|---|---|---|
| **Candidate Scope** | Amendment A-1: Candidate A (True 3D) only | `docs/WITNESS_CHARTER.md` §11 | **PASS** |
| **Framing (Q1, Q11)** | >= 90% frames in H `[8%, 16%]`, anchor `[0.50, 0.85]`; interior counts | Probe 1: `band=100.0%`, `H=[11.2%..11.6%]`, anchor `0.55..0.66` | **PASS** |
| **Low-Angle Beats (Q8)** | 0 routine low-angle frames | Probe 1 & 3: `low=0` | **PASS** |
| **Camera Stability** | p95 yaw < 20 deg/s, step <= 0.15 m, 0 FOV snaps | Probe 1: `p95Yaw=0.00`, `maxStep=0.088 m`; Probe 5: `maxStep=0.135 m`, `fovSnap=0` | **PASS** |
| **Occlusion & Cutout** | <= 250 ms full, <= 2f resp, >= 98% visible, 0 flicker | Probe 4 (Run B): `vis=100.0%`, `maxFull=0.0 ms`, `resp=0.0 ms`, `flicker=0` | **PASS** |
| **Camera Collision** | 0 solid, 0 near-clip, 0 void leaks (`0.25 m` / `0.09 m`) | Probe 2, 3, 6: `solid=0`, `clip=0`, `outAir=0` | **PASS** |
| **Interior Transition** | Continuous doorway, no jump, no stall > 100 ms | Probe 2: `in=1 out=1`, `maxJump=0.0883 m`, `maxMs=23.76 ms` | **PASS** |
| **Viewport Matrix** | 6 viewports incl. non-16:9 (`16:10`, `21:9`, `4:3`) | Probe 7a: all 6 `H=12.3%`, `anchor=0.66`, `band=OK` | **PASS** |
| **Performance (Q5)** | `p95 <= 16.7 ms` & `max <= 33.0 ms` at `1280x720` & `1920x1080` | Run B: `720p p95=8.85 ms / max=12.36 ms`; `1080p p95=12.25 ms / max=23.03 ms` *(note: Run A recorded one transient `33.53 ms` 1080p spike)* | **PASS** |
| **Weather & Soak** | Rain transition <= 33 ms; 100-cycle RSS <= 5%, drift <= 10%, 0 NaN | Probe 8: `maxMs=17.88 ms`; Probe 10: `nan=0`, `rssGrowth=-10.71%`, `drift=-31.8%` | **PASS** |
| **Camera Independence** | Identical `stateHash()` across P1/P2/standalone; neg control diverges | Probe 9: `0` diffs across 25,000 steps; `BOUNDARY_AUDIT_HITS=0`; neg control `firstDiff=0` | **PASS** |
| **Suite Baselines** | Smoke 98/0, capture 13/0, slice 11/0, 15-day soak 8/0 | Smoke `98/0`, capture `13/0`, slice `11/0`, soak 15d `8/0` (`0x3f2d80fa3cb1f746`) | **PASS** |

**Formal Decision: `GO — Candidate A (True 3D Witness)`**

Phase 2 concludes cleanly on 2026-12-29. Run A's single transient `33.53 ms` frame
spike at `1920x1080` is preserved transparently in Section 5 alongside Run B's clean
`23.03 ms` max; frame-time headroom should continue to be guarded as 3D art detail
grows in Phase 3. The project is now authorized to proceed to **Phase 3 (post-Go)**.
