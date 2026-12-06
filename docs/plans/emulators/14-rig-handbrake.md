# Plan: emulators 14, rig handbrake

Status: done (2026-12-01). As built: `hbpOverUsb` (346e:001f, 4 axes, 128 buttons, no hat; Handbrake on axis 2,
-1 released, +1 pulled, no button: the user's service log and `--print`) and `handbrakeButton` (1234:0040, not a real
device) next to `r3Alone`; through the base it is plan 10's `r3ThroughBase` (axis 7; its rest, -1, not captured).
`pull(device, 0..1)` in `rig/Handbrake.hpp` (a button: 0 or 1 only). A button Handbrake never auto-maps (not an
`isAutoKind`), the TMX included: `[handbrake]` takes an axis only. On the other targets the axis reaches a target
button as a secondary source (`ButtonSource::axis`). Index: `docs/plans/emulators/README.md`.
Depends on: 01.
Read first: root `CLAUDE.md`, `tests/CLAUDE.md`, `01-foundation.md`.

## What it emulates

A handbrake: an axis "It is" Handbrake (`kAxisNames`), or a button "It is" Handbrake (`kButtonNames`), as its own
device (`DeviceKind::Handbrake`) or through the base (the user's Moza handbrake is plugged into the R3).

Facts: only the TMX has a handbrake axis (its TSS, `hasHandbrake`, `TargetReport::handbrake`); the Rig's Handbrake
axis auto-maps to it like the pedals (`AutoMap.hpp`). On the other targets a handbrake is whatever the user maps it to.

## Personas

| Persona | What |
|---|---|
| Handbrake axis over USB | One axis. |
| Handbrake through the base | One axis on the wheel device (the user's setup); index from the user's Rig file. |
| Handbrake button | A switch-type handbrake: one button. |

## What to build

1. Personas in `tests/emulators/rig/Handbrake.cpp`, in the catalogue.
2. Helper `pull(0..1)`.

## Tests (`RigHandbrakeTest.cpp`)

- TMX: the axis persona auto-maps; pull 0 / 0.5 / 1 reaches `TargetReport::handbrake` and the TSS's own report (27
  goes deeper); the TSS is presented only when mapped (`mappedAccessories`).
- G920, G923, G25, G27, RGT: not auto-mapped; nothing changes on the probe until the test maps it (e.g. to a button);
  then it shows there.
- The button persona mapped to a target button shows as that button.

## Done when

Personas in the catalogue, tests pass on Windows and Linux.

## Not in this plan

The TSS's sequential mode buttons (27).
