# Plan: G25 sequential mode

Status: built (2026-12-07, branch `g25-sequential-mode`); all tests pass on Linux; the Windows build and the GRID
test to do. Replaces `g25-shifter-modes.md` (its questions are answered here).
Read first: root `CLAUDE.md`, `tests/CLAUDE.md`, `.claude/rules/ui.md` (the setting and the Shadow view),
`docs/target-g25.md`, `docs/plans/emulators/22-target-g25.md` (its sequential test).

## What the real G25 does

- A switch on the shifter, not in Logitech's software: push the knob down and turn the dial; the Sequential Mode
  Status LED is on in sequential (Logitech's G25 quick start guide; Logitech support, "Shift Mode Selector stuck on
  the G25"). It stays where it was set until turned again.
- In sequential the stick moves forward and back, and the wheel reports it as the H-pattern's Gear 1 and Gear 2
  (Logitech order 9 and 10): users' reports on the Project CARS 2 Steam forum ("G25 Sequential Stick Shift
  Function"), BeamNG ("G25 Manual Sequential Gearbox Mapping Problem") and LFS forums; `docs/target-g25.md`. No source
  says Gear 3/4.
- Why: the mode switch makes the sensor that tells the front gates from the rear ones read push and pull instead
  (GTPlanet, "G25 to G27 and Vice Versa Shifter").
- Up is Gear 1 (9), down is Gear 2 (10): a G25 owner on the Dakar 18 Steam forum ("Logitech G25 shifter buttons are
  hardcoded to in-game menus"). Which way the stick moves for each is not documented.
- The G27 has no sequential mode.

## What WheelBri does now

- The G25 target has Gear 1-6 and Gear R (`kG25FirstGear`); the Rig's H-pattern gears auto-map to them
  (`AutoMap.cpp`, `gearButton`).
- One main source per target button (`MapperConfig::buttonMap`, plus `buttonSecondary`, all OR'ed). Mapping a rim
  button by hand to Gear 1 / Gear 2 gives what the real sequential does (`RigSequentialShifterTest`), but always: there
  is no mode, and nothing in the mapping can stand for a rig control that is not a target button.
- No rig control changes a WheelBri setting today (the TMX's MODE swap is a Mapping-tab setting only).

## Decided (2026-12-07)

- Three new G25 inputs on the Mapping tab, in the SHIFTER group, each driven by any rig button the user picks:
  **Mode switch**, **Shift up**, **Shift down**. They are WheelBri's, not target buttons: the game never sees them.
- **Mode switch** flips H-pattern ↔ Sequential on each press (press edge only; holding does nothing more), like
  turning the real dial. The mode **stays** and is **saved** in the user's config, so the next Start uses it.
- Sequential: Shift up presses Gear 1, Shift down presses Gear 2; the H-pattern's gears give the game nothing.
  H-pattern: the gears work as today; Shift up / Shift down give nothing (the real G25 has no +/- in H).
- The mode also shows, and can be set, as a "Shifter" row in the Mapping tab's bottom settings grid.
- The switch acts in `Pipeline` (an atomic flag, as `setPedalsSwapped`), not in `AutoMap`: a press never rebuilds the
  mapping.
- Mode switch acts only while a session runs; stopped, the Mapping-tab setting is the way (WheelBri does not read the
  rig then).
- Sketches approved (revised in the layout review below): Mapping-tab rows, Gear 3-6 and R dimmed in
  Sequential, and the SHIFTER Mode setting; Shadow view SEQ light, gate dimmed, +/- slot with the order's numbers.

- Built as the RGT's Force button is (2026-12-07): the three are G25 target buttons after its 19 (19-21,
  `DeviceProfileSpec::sequentialMode`, `IDeviceProfile::sequentialButtons`), never reported (`reportedButtonCount`
  19, the HID report 19 buttons), so the Mapping tab maps them as any button (main source, secondaries, used-twice
  check, per button order). Instead of the planned `ShifterInputs` in `MapperConfig`.
- `[g25] shifter` is in each mapping file, so each button order's file (`my-g25.ini`, `my-g25-native.ini`) keeps its
  own mode, as it keeps its own mapping.
- Layout review (2026-12-07): named **Shifter +** and **Shifter -**, as the TMX's and RGT's sequential shifters (the
  Rig's kinds stay Shift up / Shift down); they show Gear 1's and Gear 2's numbers (9, 10; Native 12, 13), what the game
  gets from them in Sequential; Mode switch has no number, as the RGT's Force. Mode switch sits beside Gear R so
  Shifter + and Shifter - share the last row. No line under the grid about the gates (their rows are only dimmed).

## How it is built

1. **Profile.** `g25Spec`: "Shifter +", "Shifter -", "Mode switch" after the diamond, in the SHIFTER group (after Gear
   R: Mode switch, Shifter +, Shifter -); the native order leaves them in place. `ShadowView::hasPicture` takes 22 buttons.
2. **Config.** `[g25] shifter = h_pattern | sequential` (`EmulatorConfig::g25Sequential`, `MappingModel`,
   `writeMapping`; `withShifterMode` sets that key alone). Only `config/g25.ini` has the section, as only
   `tm_tmx.ini` has `[tm_tmx]`.
3. **Pipeline.** `setSequential` / `sequential` / `shifterFlips`; `applyShifterMode` on the mapped state before
   `encode`: a Mode switch press flips and releases every gear that tick; Sequential: Gear 1 = Shifter +, Gear 2 =
   Shifter -, the other gears released. `lastState` / `lastReport` show what the game gets.
4. **Saving a press.** `UiFrame::sequential` and `shifterFlips`; the app (`UiHost::savesShifterMode`) hands a flip to
   `MappingEditView::setShifterModeFromWheel`, which saves the setting alone (as `saveGameValues`) or, when the page
   edits another file, writes the session's file with `withShifterMode`; the command line's `WindowSide::followShifter`
   writes it itself (never WheelBri's default file). The running config takes the mode first, so the reload is no
   change.
5. **Auto-map.** `kAutoShiftKinds` (Rig's Shift up / Shift down) onto `sequentialButtons`; not in `isAutoKind`, so the
   Rig tab of other targets is as before (two controls of a kind: the G25 uses none, with a notice).
6. **Live.** `LiveMappingChange::sequential`; Start sets it (`Session.cpp`), as `[tm_tmx] pedals`.
7. **App.** Mapping tab: SHIFTER box after BUTTON ORDER (H-pattern | Sequential); Shifter + / Shifter - numbered as
   Gear 1 / Gear 2, Mode switch unnumbered; the gates' labels dimmed in Sequential; a toast when the Mode switch saved
   it. Shadow view: the dial's light (H faint, SEQ amber; green ring while Mode switch is held) with Mode switch's rig
   label; in Sequential a +/- slot (Gear 1's and Gear 2's numbers) instead of the gate. Lists: "9 Shifter +".
8. **Docs.** `docs/target-g25.md` (Set up, Sequential mode), `docs/user-guide.md` (G25 only; live changes), README
   Status (not yet tried in a game).

## Tests

- `EmulatorConfigTest.ReadsTheG25ShifterMode`, `MappingEditTest.TheG25ShifterModeIsWrittenWhenItChanges`,
  `TheShifterModeAloneCanBeSet`, `AutoMapTest.G25TakesShiftUpAndDown`, `LiveMappingTest.TheG25ShifterModeIsUsedAtOnce`.
- `PipelineTest`: `G25Shifter.*` (H-pattern, Sequential, Mode switch flips once per press and releases the gears, its
  own buttons not reported), `Pipeline.SequentialIsOnlyForATargetWithIt`.
- Emulators: `TargetG25Test.SequentialModeGivesGear1AndGear2FromShiftUpAndDown` (USB and through the base, both
  orders: 9 / 10, HID 13 / 14), `HPatternModeIgnoresShiftUpAndDown`; the G25 catalogue entry lists the three as never
  reported; `RigSequentialShifterTest`, `RigButtonBoxTest` take them as WheelBri's own.
- UI: `EditView.TheG25ShifterMode`, `TheG25SequentialRows`, `LiveView.ShadowViewShowsTheG25ShifterMode`.
- Not done: a `PushLoopTest` scenario (the loop, `ServiceLoop`, is unchanged; the save is `WindowSide`'s and the
  app's); a docs screenshot of Sequential.

## Done when

Tests pass on Windows and Linux; in GRID, a rim button switches modes, two rim buttons shift up/down in Sequential,
the H-shifter works in H-pattern, and the mode is the same after Stop / Start.

## Not in this plan

The G27 (no sequential mode). Plan 22's emulator work.
