# Plan: emulators 01, foundation

Status: done (2026-12-01). The app test is `AppRun.RigTabShowsAnEmulatedRigDevice` (`tests/ui/AppTest.cpp`: the
fixture lives there); the `FakeDevices` adapter is `tests/ui/RigFakes.hpp` (UI side only). Index: `docs/plans/emulators/README.md`.
Depends on: nothing. Every other emulator plan depends on this one.
Read first: root `CLAUDE.md`, `tests/CLAUDE.md`, `.claude/rules/ui.md` (step 5 only).

## What exists now

- `tests/emulators/PushEmulators.hpp`: `EmulatedPushDevice` (axes and buttons changed at scheduled times, notify
  behaviour), `EmulatedSocket` (game FFB), `RecordingFfbSink`, `EmulatedWaitSet`, `PushLoopRig` (the real
  `ServiceLoop`, `Pipeline`, `FfbController`; records every published `TargetReport`). Target: G920, or the RGT with
  `Options::rgt`. Accessories: `addAccessory`.
- `tests/ui/UiFakes.hpp`: `FakeDevices` (any vid:pid, N axes, M buttons, raw state changed live; thread safe),
  `FakeWheel` (one hat, no FFB: `openForceFeedback` gives null), `FakeBackend`, `ScriptedWindow`, `UserFolders`.
  `AppRun` (`tests/ui/AppTest.cpp`) runs the real app with `FakeSession` (no real pipeline).
- Targets: six specs (`core/src/DeviceProfile.cpp`: `g920Spec` .. `tmxSpec`), `makeProfile("g920" | "g923" | "g25"
  | "g27" | "tm_rgt" | "tm_tmx")`. HID: `packInputFor`, `packAccessoryInput`, `virtualWheel`,
  `virtualAccessoriesOf` (`HidWheelDevice.hpp`). Report descriptor sizes only: `g923cap::parseReportDescriptor`.
- Auto-map from the Rig: `AutoMap.hpp` (steering, pedals, handbrake on a target with one, D-pad, core buttons, gears).

## What to build

All under `tests/emulators/`, built once as a static test library (`wheelbri_emulators`) linked by `wheelbri_tests`
and `wheelbri_ui_tests`. Check how `PushEmulators.cpp` is built today and move it into the library.

1. **Rig device model** (`RigDevice.hpp/.cpp`)
   - `RigControlSpec { type (Axis | Button | Hat), index, kind ("It is", from kAxisNames/kButtonNames), label,
     rest value }`.
   - `RigDeviceSpec { name, vendorId, productId, DeviceKind, axes, buttons, hat, controls }`.
   - `EmulatedRigDevice`: holds a `RawInputState`; `press(kind)`, `release(kind)`, `move(kind, 0..1)`,
     `hat(direction)`, `pressIndex(n)`, `moveIndex(n, v)`; `rest()`. By kind, so a test says `press("Gear 3")`,
     not a button number.
   - Adapters: `toPushDevice(clock)` schedules the changes on an `EmulatedPushDevice`; `plugInto(FakeDevices&)` adds
     it and pushes every change through `FakeDevices::change`.
   - `toRigDevice(spec)` (the `RigDevice` of `Rig.hpp`), so a setup can be written with `writeRig` into the test's
     `UserFolders`.
2. **Rig setup** (`RigSetup.hpp`): `RigSetup { name, devices (≤ Rig::kMaxDevices) }`, `writeRigFile(folder)`,
   `device(kind)`; a check that fails the test on one device past the limit unless the test asks for it.
3. **Target probe** (`TargetProbe.hpp/.cpp`): built from a profile name, `ButtonOrder`, and the config's target
   options (combined pedals, `RgtMode`, TMX pedals swapped).
   - `take(const TargetReport&)`.
   - `pressed(buttonName)`: the name from the spec (`IDeviceProfile::buttonName`), the bit after `nativeButtons` when
     the order is Native; an accessory's button read from that accessory's report (`accessoryOf`).
   - `axis(Steering | Throttle | Brake | Clutch | Handbrake | LeftLever | RightLever | Combined)` as 0..1 with
     `pedalsReleasedAtMax` undone; `hat()`.
   - `gameNumber(buttonName)` (`gameButtonNumber`).
   - HID level: `hid()` = `packInputFor(virtualWheel(profile), report)`; `accessoryHid(name)` =
     `packAccessoryInput`. A test-only field reader (`HidFields.hpp`: usage page, usage, report id, bit offset, size,
     logical min/max, read from a report) walks `reportDescriptorFor` / `accessoryReportDescriptor`, so a test checks
     what a game's HID parser would see, not WheelBri's own packing. Not shipped, so no fuzz target needed; say so in
     its header.
4. **Catalogue** (`Catalogue.hpp`): `kTargets` (the six profile names), and empty persona/setup lists the rig plans
   fill (`personas()`, `setups()`).
5. **`PushLoopRig` for any target**: replace `Options::rgt` with `Options::targetProfile` (default "g920") plus the
   target options; keep every existing `PushLoopTest` passing unchanged in behaviour.
6. **A generic persona to test the foundation itself**: "Generic wheel" (8 axes, 32 buttons, a hat, Steering on
   axis 0, Throttle/Brake/Clutch 1-3, A/B/X/Y, paddles, D-pad).

## Tests (`EmulatorFoundationTest.cpp`)

- The generic wheel, auto-mapped from its Rig, through `PushLoopRig` for each of the six targets: steering full left,
  centre, full right; A pressed shows as the target's core A (`coreButton`); D-pad up as the hat.
- The probe's HID reader agrees with the `TargetReport` for steering and one button on every target.
- The same persona through `FakeDevices` in one `AppRun` test: the Rig tab shows it (no real session yet: that is 40).

## Done when

The library builds on Windows (MSYS2 UCRT64) and Linux, all tests pass, `tests/CLAUDE.md` has one line on
`tests/emulators/` (what is there, how to add a persona).

## Not in this plan

Personas beyond the generic wheel (1x plans), target-specific checks (2x plans), the real session under the app (40),
screenshots (30).
