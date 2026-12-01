# Plan: emulators 12, rig H-pattern shifter

Status: done (2026-12-01). As built: the HGP through the base is plan 10's (`r3ThroughBase`, R3 buttons 112-119,
`RigWheelBase.GearsThroughTheBase`); here `hgpOverUsb` (346e:001e, Reverse 4, Gear 1-7 on 5-11: the user's Rig file;
12 buttons is a minimum, Windows' count not captured) and `sixPlusReverse` next to `r3Alone` (a gear on both devices
maps on neither, AutoMap.hpp); `shiftTo` and `neutral` in `rig/HShifter.hpp`. Index: `docs/plans/emulators/README.md`.
Depends on: 01.
Read first: root `CLAUDE.md`, `tests/CLAUDE.md`, `01-foundation.md`; `docs/plans/g25-shifter-modes.md` (context).

## What it emulates

An H-pattern shifter (`DeviceKind::Shifter`): one button per gear, "It is" Gear 1 .. Gear 7, Reverse (`kGearKinds`,
`kButtonNames`); neutral = no gear button pressed. Through the base, the same buttons on the wheel device (10).

## Personas

| Persona | What |
|---|---|
| HGP over USB | The user's Moza HGP (7 + R) as its own device. Button indexes from the user's Rig file; never invented. |
| 6 + R | A shifter without Gear 7. |

## What to build

1. Personas in `tests/emulators/rig/HShifter.cpp`, in the catalogue.
2. Helper `shiftTo(gear)` (releases the previous gear first, as a real gate does: one gear at a time) and
   `neutral()`.

## Tests (`RigHShifterTest.cpp`)

Base + HGP over USB, auto-mapped (`AutoMap.hpp`: gears map from the Rig), each target with gears
(`gearButton` ≥ 0: G920, G923, G25, G27, TMX):
- Each gear 1-6 and R lights exactly that gear on the probe (by the target's name: "Gear 1" .. "Gear R" / "Reverse";
  on the TMX it is the TH8A's button, 26 covers that device's report).
- Gear 7: on the TMX only; on the others nothing is pressed (`logitechGears`: Gear 7 is -1).
- Neutral: no gear button pressed.
- RGT (no gears): nothing pressed, no crash, the Mapping tab's notices unchanged (check `AutoMap` notices).
- Shifting fast (gear 1 to 2 in one pass of the virtual clock) never shows two gears at once in a published report.

## Done when

Personas in the catalogue, tests pass on Windows and Linux.

## Not in this plan

The G25's sequential mode (open in `docs/plans/g25-shifter-modes.md`; 22 notes it). Sequential shifters (13).
