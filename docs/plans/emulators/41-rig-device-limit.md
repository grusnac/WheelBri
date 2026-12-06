# Plan: emulators 41, take the rig's device limit off

Status: done (2026-12-03; all tests pass on Linux and Windows). Index: `docs/plans/emulators/README.md`. As built:
`kMaxInputDevices` = 16 (the wheel and 15 accessories), the one constant; `Rig::kMaxDevices` and
`MapperConfig::kMaxAccessories` follow it, every message takes its number from them. The hide filter's request limit
(`HelperProtocol.hpp` `kMaxDevices`) is 2 x `kMaxInputDevices` (32: a device may list two game-controller
interfaces), a `static_assert` keeps the longest request inside `kMaxMessage`. Same vid:pid twice: still out (one
`SourceRef` per vid:pid). Found on the way: the Rig file's sections were read in text order (`device_10` before
`device_2`), now by number (`loadRig`). The Live List's accessories line names each whole ("+N more"); uhid's poll
list is sized by the target's accessories. Tests: `RigLimitTest` (every persona at once, one past the limit),
`RigButtonBoxTest` (the fourth accessory taken in), `PushLoopTest` (`TheLargestRigWakesTheLoopFromEveryAccessory`).
Depends on: 01, 15 (its fourth-accessory tests are what changes).
Read first: root `CLAUDE.md`, `tests/CLAUDE.md`, `driver/CLAUDE.md` (the hide filter), `.claude/rules/ui.md` (Rig and
Mapping tabs).

App code, not only tests: the one emulator plan that changes WheelBri.

## Why

A rig can be a wheel, its own pedals, an H-pattern shifter, a sequential shifter, a handbrake, a button box and more:
already six devices. Today a rig is the wheel and at most three accessories.

## Where the limit is now (2026-12-02)

- `kMaxInputDevices = 4` (`WheelState.hpp`): `RawInputs::devices`, so the Mapper (`Mapper.hpp`, `Mapper.cpp`).
- `Rig::kMaxDevices` (`Rig.hpp`): `readRig` leaves the fifth out ("at most 4 devices in a rig: left out", `Rig.cpp`);
  the Rig tab refuses it ("A rig has at most 4 devices: Forget one first", `WheelSetupView.cpp`).
- `MapperConfig::kMaxAccessories` (`MapperConfig.hpp`: `accessories`): `deviceNumber` and `MappingEdit.cpp` (the
  Mapping tab), `EmulatorConfig.cpp` (a config line naming a fourth: refused), `AutoMap.cpp` (the notice).
- The session: `main.cpp` (the accessories it opens), `Pipeline.hpp` (`setAccessories`), the UI's labels
  (`SessionUi.hpp`, `MappingView`, `ShadowView`), `tools/uhid/main.cpp` (its poll list).
- The hide filter: every rig device is hidden while Mode Virtual runs; `HelperProtocol.hpp`'s `kMaxDevices` (16
  interfaces per request) is that list's own limit: check it still holds.
- Tests: `PushLoopRig::addAccessory` ("at most three accessories"), `RigSetup::allowOverLimit`, plan 15's
  fourth-accessory tests (`RigButtonBoxTest.cpp`: `AFourthAccessory*`, `WithAFourthAccessory*`), `RigTest.cpp`'s
  limit test.
- Docs: `docs/capabilities.md` ("up to 3 accessories"), this folder's `README.md` ("Rig setup").
- Not a limit of devices but of crazy configs too: one vid:pid once per rig (`readRig`: "is in the rig twice"), so
  two identical button boxes cannot both be in a rig.

## What to decide with the user first

- No limit at all, or a larger fixed one: the loop must not allocate (root `CLAUDE.md`, "Hot path"), so a fixed
  array of a size chosen now (e.g. 16) is the likely answer.
- Two identical devices (same vid:pid): in or out of this plan.

## What to build

One constant for the rig's size, used everywhere above; every message that says the limit takes it from there. Then
the tests that refused a fourth accessory take one in (and one past the new limit is refused).

## Tests

- A rig of every rig persona at once (wheel, pedals, H-shifter, sequential shifter, handbrake, two button boxes if
  decided): each device's controls reach the target through `PushLoopRig`.
- The limit + 1: refused in the Rig file, the Rig tab, the mapping and a config line, as plan 15 checks today.
- A `PushLoopTest` scenario with the larger rig (a loop change comes with one).

## Done when

The new limit is in the code, docs and tests; all tests pass on Windows and Linux.
