# Plan: emulators 23, target G27

Status: done (2026-12-02; tests pass on Linux, Windows to run). As built: the entry (`tests/emulators/targets/G27.cpp`)
in both orders in the shared walk (`Targets/TargetTest.*/g27`, `g27_native`): every button, gear, core input, axis and
the 23 HID buttons there; `TargetG27Test.cpp` adds the six wheel buttons pressed together (six bits, both orders).
Index: `docs/plans/emulators/README.md`.
Depends on: 01, 22 (same structure).
Read first: root `CLAUDE.md`, `tests/CLAUDE.md`, `01-foundation.md`, `22-target-g25.md`, `docs/target-g27.md`.

## What it emulates

The virtual G27 (`g27Spec`, 046D:C29B, 900°, centring spring): 23 buttons: the G25's first 15 names with Wheel 1, then
Black 1-4, R Wheel 2, L Wheel 2, R Wheel 3, L Wheel 3. Order from users' reports, unverified (`docs/target-g27.md`):
tests check WheelBri's spec and say so. Native order `kG27NativeOrder`. No sequential mode on the real G27.

## What to build

`tests/emulators/targets/G27.cpp`: catalogue entry (both orders, combined pedals).

## Tests (`TargetG27Test.cpp`)

- The G25's checks (share 22's walking code; parametrize by target rather than copy), for 23 buttons and
  `kG27NativeOrder`.
- The six wheel buttons (R/L Wheel 1-3): each its own bit; HID report has 23 buttons (from the descriptor).
- Rim A/B/X/Y on Black 3/4/2/1 (`coreButtons` {17, 18, 16, 15}).

## Done when

Tests pass on Windows and Linux.

## Not in this plan

Proving the order on a real G27 (needs the wheel).
