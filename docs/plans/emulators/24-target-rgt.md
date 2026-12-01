# Plan: emulators 24, target RGT

Status: not started (2026-12-01). Index: `docs/plans/emulators/README.md`.
Depends on: 01.
Read first: root `CLAUDE.md`, `tests/CLAUDE.md`, `01-foundation.md`, `docs/target-rgt.md`.

## What it emulates

The virtual RGT Force Feedback Pro (`rgtSpec`, 044F:B653, 270°, centring spring): buttons Down, Up (paddles),
Button 3-8, Shifter +, Shifter -, Button 11, Button 12, and Force (WheelBri's own, never reported: switches the
centring spring, `forceButton`). Two progressive levers behind the rim (`leftLever`, `rightLever`). Axis mode
`[tm_rgt] axes = 2 | 3 | 5`, pedal set `pedal_set = levers | clutch` (`RgtMode`; clutch always means 5 axes;
`withRgtMode` decides what each pedal axis carries). WheelBri's combined pedals don't apply. Two identities: WheelBri's,
and the maker's (`makerVirtualWheel`, when Thrustmaster's driver is installed).

## What to build

1. `tests/emulators/targets/Rgt.cpp`: catalogue entry with the 2 x 3 mode table (axes 2/3/5 x levers/clutch, clutch
   forcing 5).
2. Levers on the rig: two axes, mapped by the test in `[left_lever]` / `[right_lever]` (`MapperConfig::leftLever`,
   `rightLever`); levers are not in `kAxisNames`, so they never auto-map.

## Tests (`TargetRgtTest.cpp`)

- Every named button but Force: one bit; WheelBri's identity reports 12 buttons (Button 11 and 12 added,
  `docs/target-rgt.md`); Force: no bit ever.
- Force pressed: centring spring off, again: on (exists in `PushLoopTest`; reference it, add only the probe check that
  no bit is set).
- Each mode, the table in `DeviceProfile.hpp` above `withRgtMode`: 2 axes (Y = gas+right lever vs brake+left lever
  combined), 3 axes levers (Y brake/left lever, Rz gas/right lever, the one pressed further), 5 axes levers (Y, Rz,
  Slider 0 left, Slider 1 right), 5 axes clutch (Slider 0 clutch, Slider 1 at rest). Each through the HID report.
- A lever mode with a lever unmapped: Start is blocked with a warning (find the check: `StartNeeds`), probe untouched.
- Mode changed mid-session reaches the next report (exists in `PushLoopTest`; reference, don't repeat).
- The maker's identity (`makerVirtualWheel`): the real wheel's 10 buttons, Button 11 and 12 not reported
  (`docs/target-rgt.md`); read its report through its own descriptor (`reportDescriptorFor`).

## Done when

Tests pass on Windows and Linux.

## Not in this plan

GRID's friction file (`grid.ini`, Games tab): a game profile, not the device.
