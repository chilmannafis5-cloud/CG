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

## 3. Phase 2 measurements

None yet. Probe logs, input traces, frame-time histograms, contact sheets and human review
notes will be added here per Charter Section 5 once Candidate A work is approved.
