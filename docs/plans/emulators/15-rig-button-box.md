# Plan: emulators 15, rig button box

Status: done (2026-12-02; tests run on Linux, Windows not yet). As built: `buttonBox` (1234:0050) and
`buttonBoxWithHat` (1234:0051), not real devices, 128 buttons each (DirectInput 8's `DIJOYSTATE2`,
`kMaxSourceButtons`), not the 32 and 16 below; `mapEveryTargetButton(mapper, profile, box, Main | Secondary)` in
`rig/ButtonBox.hpp` (box button n -> target button n, the device number by `deviceNumber`). The RGT's Force button
stays in the `TargetReport` (the Live tab shows it): "never reported" is checked at HID level (12 buttons). No hat
test: only the wheel's hat reaches a target (`Mapper::mapHat`), as decided. The fourth accessory: `applyRig` has no
notice for a box (nothing on it maps by itself); refused by `readRig` and the mapping (helper, config line), the
other four still work. Taking the limit off: plan 41. Index: `docs/plans/emulators/README.md`.
Depends on: 01.
Read first: root `CLAUDE.md`, `tests/CLAUDE.md`, `01-foundation.md`.

## What it emulates

A button box (`DeviceKind::ButtonBox`): many plain buttons ("It is" Button, or no kind), maybe a hat; nothing
auto-maps from it except what the user marks as a core kind. It is how a test reaches every target button that the
base doesn't have (G25/G27 red and black buttons, the G923's dial, the RGT's Button 3-12).

## Personas

| Persona | What |
|---|---|
| 32-button box | 32 buttons, no hat. |
| Box with hat | 16 buttons and a hat. |
| Box as fourth accessory | The same box as the rig's fifth device: the app must say it cannot be read (`AutoMap` notice: "a fourth accessory cannot be read"). |

## What to build

1. Personas in `tests/emulators/rig/ButtonBox.cpp`, in the catalogue.
2. A helper that maps box button n to target button by name, for every named button of a target
   (`mapEveryTargetButton(profile)`), so a test can walk them all. Secondary sources too (the Mapping tab's second
   source per button: find the field in `MapperConfig.hpp`).

## Tests (`RigButtonBoxTest.cpp`)

For each target: every named button (`buttonNames`, gaps "" skipped) mapped from the box, pressed one at a time:
- exactly that button on the probe, by name; for an accessory's button (TMX: TH8A, TSS) on that accessory's report;
- the RGT's Force button is never reported (`forceButton`), and switches the centring spring (`PushLoopTest`
  already covers the switch: check, don't repeat);
- a secondary source presses the same button.
- Box as fourth accessory: the notice, and the other devices still work.

## Done when

Personas in the catalogue, tests pass on Windows and Linux.

## Not in this plan

Button orders (22, 23), per-game button tuning (`GameTuning`, 40).
