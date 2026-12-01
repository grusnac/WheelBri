# Plan: emulators 22, target G25 (+ shifter unit)

Status: not started (2026-12-01). Index: `docs/plans/emulators/README.md`.
Depends on: 01.
Read first: root `CLAUDE.md`, `tests/CLAUDE.md`, `01-foundation.md`, `docs/target-g25.md`,
`docs/plans/g25-shifter-modes.md`.

## What it emulates

The virtual G25 (`g25Spec`, 046D:C299, 900°, centring spring): 19 buttons as Logitech's driver numbered them: Red 1-4
(shifter unit), R Paddle, L Paddle, R Wheel, L Wheel, Gear 1-6, Gear R, Blk top/left/bottom/right (shifter unit's
diamond). A, B, X, Y of an Xbox-style rim go on the black diamond (`coreButtons`). Two button orders: Driver (as
named) and Native (`kG25NativeOrder`, `nativeButtons`), each with its own mapping file. Combined pedals optional; the
combined value is also in Slider 0 (`TargetReport::combined`). The shifter unit is part of the wheel's report.

## What to build

`tests/emulators/targets/G25.cpp`: catalogue entry with both orders and the combined-pedals option.

## Tests (`TargetG25Test.cpp`)

- Driver order: every named button one at a time, by name; `gameNumber` = index + 1; HID bit = index.
- Native order: the same press shows at `kG25NativeOrder`'s place in the HID report; `gameNumber` = native place
  (from 0). Both orders' mappings are separate (two mapping files): switching order doesn't carry a mapping across
  (find how `ButtonOrder` picks the file and check it).
- Rim A/B/X/Y (auto-map) land on Blk bottom/right/left/top.
- Gears 1-6, R; Gear 7: nothing.
- Combined pedals: Slider 0 carries `combinedPedals` always; with combined on, the throttle axis too
  (`withCombinedPedals`).
- Centring spring: `[ffb] centring_spring` reaches the FFB sink (`PushLoopRig` `centringSpringPercent`; check
  `PushLoopTest` first, don't repeat).
- Sequential mode: not a WheelBri setting (open in `g25-shifter-modes.md`); one test shows a sequential shifter mapped
  to Gear 1 / Gear 2 presses 9 and 10 (joy.cpl), as the real shifter does in sequential mode.

## Done when

Tests pass on Windows and Linux.

## Not in this plan

The G27 (23). Any new shifter mode.
