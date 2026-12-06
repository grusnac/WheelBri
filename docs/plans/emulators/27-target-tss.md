# Plan: emulators 27, target TSS (the TMX's handbrake)

Status: done (2026-12-03): TSS - / + in `targets/Tmx.cpp` (the walk reads its report), the probe's
`accessoryLever` (Y through its descriptor as 0..1), `TargetTssTest.cpp`; the lever's `TargetReport::handbrake` and
"not mapped: not presented" were already plan 14's (`RigHandbrakeTest.cpp`). Index: `docs/plans/emulators/README.md`.
Depends on: 01, 25.
Read first: root `CLAUDE.md`, `tests/CLAUDE.md`, `01-foundation.md`, `25-target-tmx.md`, `docs/target-tmx.md` ("Buttons"),
`captures/tmx/README.md` ("Accessories").

## What it emulates

The TSS Handbrake next to the virtual TMX: its own device (`VirtualAccessory` "TSS", product "TSS Handbrake", state
port 41333 `kTssStatePort`, `handbrake = true`): the lever on Y (255 released, as games' presets read it), X centred,
two buttons TSS - and TSS + (its sequential mode; target buttons 23-24). The Rig's Handbrake axis auto-maps to the lever.

## What to build

Probe support for this device (same place as 26): its report through its descriptor; lever as 0..1.

## Tests (`TargetTssTest.cpp`)

- The rig's handbrake axis (14), auto-mapped: pull 0 / 0.5 / 1 → Y 255 / middle / 0 on the TSS report;
  `TargetReport::handbrake` agrees; nothing on the wheel's report.
- TSS - / + mapped from a sequential shifter (13) or box (15): its buttons 1 and 2.
- Handbrake through the base (14's persona) works the same.
- Not mapped: not presented.

## Done when

Tests pass on Windows and Linux.

## Not in this plan

Handbrakes on other targets (none has one: 14 covers that they get nothing by themselves).
