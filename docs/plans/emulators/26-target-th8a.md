# Plan: emulators 26, target TH8A (the TMX's shifter)

Status: done (2026-12-03): the TH8A's 10 buttons in `targets/Tmx.cpp` (the walk reads its report),
`TargetTh8aTest.cpp`. Index: `docs/plans/emulators/README.md`.
Depends on: 01, 25.
Read first: root `CLAUDE.md`, `tests/CLAUDE.md`, `01-foundation.md`, `25-target-tmx.md`, `docs/target-tmx.md` ("Buttons"),
`captures/tmx/README.md` ("Accessories").

## What it emulates

The TH8A next to the virtual TMX: its own device (`VirtualAccessory` "TH8A", product "T500 RS Gear Shift", state port
41332 `kTh8aStatePort`), 10 buttons: Gear 1-7, Reverse, Shifter -, Shifter + (target buttons 13-22 0-based, its buttons 1-10);
H-pattern and sequential at once (no plate setting). Input report: report ID 1, buttons in two bytes, X and Y 0..255
centred (`packAccessoryInput`, `accessoryReportDescriptor`).

## What to build

Probe support for this device in `tests/emulators/targets/Tmx.cpp` (or `Th8a.cpp`): read its 5-byte report through its
descriptor; name → its button number (`gameButtonNumber`: from 1 on the accessory).

## Tests (`TargetTh8aTest.cpp`)

- Each gear 1-7 and R from the rig's H-shifter (12) or the box (15): that button on the TH8A's report, nothing on the
  wheel's.
- Shifter - / + from a sequential shifter (13): its buttons 9 and 10.
- A gear and + pressed at once: both (it reports gears and +/- together).
- X and Y always centred.
- Not mapped: not presented (`mappedAccessories`), its report never built.
- Report bytes match its descriptor's layout (probe's HID reader), size `kAccessoryInputReportSize`.

## Done when

Tests pass on Windows and Linux.

## Not in this plan

The TSS (27).
