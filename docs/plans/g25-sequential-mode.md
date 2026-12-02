# Plan: G25 sequential mode

Status: not started (2026-12-02). Replaces `g25-shifter-modes.md` (its questions are answered here).
Read first: root `CLAUDE.md`, `tests/CLAUDE.md`, `.claude/rules/ui.md` (the setting and the Shadow view),
`docs/target-g25.md`, `docs/plans/emulators/22-target-g25.md` (its sequential test).

## What the real G25 does

- A switch on the shifter, not in Logitech's software: push the knob down and turn the dial; the Sequential Mode
  Status LED is on in sequential (Logitech's G25 quick start guide; Logitech support, "Shift Mode Selector stuck on
  the G25").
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
- A rig's sequential shifter (Shift up, Shift down) is never auto-mapped; mapped by hand to Gear 1 / Gear 2 it already
  gives what the real one does (`RigSequentialShifterTest`; plan 22 checks the game numbers 9 and 10).
- No shifter mode.

## What to build (core first, then the app)

- Config: the G25's shifter mode, H-pattern (default) or Sequential; section and key named like the other targets'
  own settings (`[tm_rgt]`, `[tm_tmx]`). New config key checklist (root `CLAUDE.md`): reader, `EmulatorConfig`, the
  four `config/g*.ini`, `EmulatorConfigTest`; `MappingEdit` writes it.
- Sequential: the Rig's Shift up and Shift down go on Gear 1 and Gear 2, auto-mapped from the Rig's "It is"
  like the H-pattern gears (`AutoMap.hpp`; an exception to "auto-map only the core inputs", as the gears are), the
  user's own mapping still wins. The Rig's H-pattern gears give the game nothing (Gear 3-6 and R stay up),
  as the real shifter in sequential has no gates.
- Live: changed while running, saved, used at the next Start too (`LiveMapping.hpp`, as `[tm_tmx] pedals`).
- Both button orders: the mode works on target buttons; Logitech 9 / 10 and Native 12 / 13 come from the order.
- App: a "Shifter" row in the Mapping tab's bottom settings grid, the G25 only (labels <= 20 characters); the Shadow
  view's shifter unit shows the mode (open 1). Sketch first.
- Docs: `docs/target-g25.md` (Set up, Buttons), `docs/user-guide.md` where the target settings are listed.

## Tests

- `EmulatorConfigTest` (reads, defaults, unknown value), `MappingEditTest` (writes), `AutoMapTest` (Shift up/down on
  Gear 1/2 in Sequential only; a user's line wins), `LiveMappingTest` (live change), `PipelineTest` if the mode acts
  there.
- Emulators: in `TargetG25Test`, the mode on, both orders: Shift up / Shift down from `sequentialOverUsb()` and from
  `sequentialThroughBase()` give 9 / 10 (Logitech) and 13 / 14 HID (Native); H-pattern unchanged (the shared walk).

## Open (ask at the start of the session)

1. How the Shadow view shows the mode (sketch).

## Done when

Tests pass on Windows and Linux; the mode set in the Mapping tab works in a game with a sequential binding (GRID).

## Not in this plan

The G27 (no sequential mode). Plan 22's emulator work.
