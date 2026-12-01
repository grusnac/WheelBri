# Plan: emulators 13, rig sequential shifter

Status: not started (2026-12-01). Index: `docs/plans/emulators/README.md`.
Depends on: 01.
Read first: root `CLAUDE.md`, `tests/CLAUDE.md`, `01-foundation.md`.

## What it emulates

A sequential shifter (`DeviceKind::Shifter`): two buttons, "It is" Shift up and Shift down (`kButtonNames`). Not
auto-mapped (`AutoMap.hpp` maps gears, not Shift up/down): the user maps them to the target's paddles, shifter +/-
or gear buttons.

## Personas

| Persona | What |
|---|---|
| Sequential over USB | Two buttons, its own device. |
| Sequential through the base | The same two buttons on the wheel device. |

## What to build

1. Personas in `tests/emulators/rig/SequentialShifter.cpp`, in the catalogue.
2. Helpers `up()`, `down()` (press then release after a set time on the virtual clock).

## Tests (`RigSequentialShifterTest.cpp`)

Each target, the two buttons mapped by the test (as a user would on the Mapping tab) to:
- G920/G923: the paddles; G25/G27: the paddles, and Gear 1 / Gear 2 (what a real G25 in sequential mode presses,
  `docs/target-g25.md`); RGT: "Shifter +" / "Shifter -"; TMX: the TH8A's "Shifter +" / "Shifter -" (its own device,
  26) and the TSS's "TSS +" / "TSS -" (27).
- Each press shows once on the probe, released after; a press shorter than one loop pass still shows (check what the
  loop does today; if it can be missed, write the test, mark it `DISABLED_` with the reason, and tell the user).
- Unmapped: nothing pressed.

## Done when

Personas in the catalogue, tests pass on Windows and Linux.

## Not in this plan

A sequential mode on any target (none exists: a mapping does it).
