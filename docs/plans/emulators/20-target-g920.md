# Plan: emulators 20, target G920 (+ Driving Force Shifter)

Status: done (2026-12-02). Built as a catalogue entry (`tests/emulators/targets/G920.cpp`, `Targets.hpp`), checks
shared by every target (`tests/emulators/TargetWalk.hpp`) and one parametrized test (`tests/TargetTest.cpp`,
`Targets/TargetTest.*/g920`) instead of `TargetG920Test.cpp`. Not test code only: `TeePublisher` moved unchanged from
`main.cpp` to `service/src/TeePublisher.hpp`, so `PushLoopRig` publishes the rotation as runLoop does
(`Published::rotationDeg`, `Options::rotationChanges`). Index: `docs/plans/emulators/README.md`.
Depends on: 01.
Read first: root `CLAUDE.md`, `tests/CLAUDE.md`, `01-foundation.md`, `docs/target-g920.md`.

## What it emulates

What a game sees of the virtual G920 (`g920Spec`, `core/src/DeviceProfile.cpp`; `VirtualWheel` "g920",
`HidWheelDevice.hpp`): 046D:C262, 900°, axes X steering, then throttle, brake, clutch (pedals rest at the top:
`pedalsReleasedAtMax`), a hat, 19 buttons: A, B, X, Y, R Paddle, L Paddle, Menu, View, RSB, LSB, Xbox,
then the Driving Force Shifter's Gear R (joy.cpl 12) and Gear 1-6 (13-18), an unused 19th. The shifter is part of the wheel's report, not a
device of its own. Combined pedals optional (`[pedals] combined`).

## What to build

`tests/emulators/targets/G920.cpp`: the target's entry in the catalogue with what a full test walks: every named
button, every axis, the hat, the options (combined pedals on/off). Only what the generic probe (01) can't derive from
the spec goes here; keep it small.

## Tests (`TargetG920Test.cpp`)

Rig: generic wheel (01) or R3 (10) + pedals (11) + HGP (12) + button box (15), whichever exist; else the generic
wheel with the box's buttons mapped by the test.
- Every named button, one at a time: exactly that bit in the `TargetReport`, and the same button in the HID report
  read through the descriptor (probe's HID level); `gameNumber` = joy.cpl number (index + 1).
- Button 19 (unnamed) never pressed whatever is mapped.
- Gears 1-6, R through the HID report as buttons 13-18, 12; Gear 7 from the rig: nothing.
- Axes at 0, 0.5, 1 on both levels; HID logical range from the descriptor (-32768..32767), steering centre in the
  middle.
- Hat: 8 directions and centre.
- Combined pedals on: the HID throttle axis carries the combined value, brake at the middle (`withCombinedPedals`).
- Rotation: the published `StatePacket::rotationDeg` follows the mapping's rotation (`PushLoopRig::published`).

## Done when

Tests pass on Windows and Linux; the G920 entry in the catalogue lists every named button and option.

## Not in this plan

The G923's extras (21), force feedback per effect (already covered by FFB tests; 40 runs one end to end).
