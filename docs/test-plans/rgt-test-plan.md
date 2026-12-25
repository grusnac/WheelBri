# Target RGT test plan (plan, 2026-11-25)

Status: **done: steps 1-6 on Windows (2026-11-29), step 7 on the Steam Deck (2026-12-23, `linux-thrustmaster-test-plan.md`).** Goal: prove Target RGT (Thrustmaster RGT Force Feedback Pro) in WheelBri 1.0.5 beyond the
one known result, and close its "not yet tried" items in README Status, `games.md` and `target-rgt.md`.

Rig: Moza R3 base, pedals with the clutch add-on, Moza H-pattern shifter.

Test only through the app's normal flow: pick the Target, set the mapping, Start (Linux: `wheelbri.sh`, as the other
plans).

## What is known today (from the docs)

| What | State |
|---|---|
| Race Driver: GRID, Mode Virtual, Windows 11 | works: a lap, FFB as the G25 with the Games tab's friction set |
| GRID, Mode Shim (32-bit) | not tried |
| Levers (PEDAL SET Levers) | not tried in a game |
| AXES 2 and 3 | not tried in a game |
| Rim buttons 3 to 8, 11, 12 in GRID | not checked (only the menu buttons from the test build) |
| Thrustmaster's driver installed (rgt-tm) | GRID gets no FFB (32-bit, 2018.FFD.2 registers 64-bit only); nothing else tried |
| Linux / Steam Deck | works in GRID, both Modes (`linux-thrustmaster-test-plan.md` rows 1-5) |
| Other games with an RGT preset | none known |

## Step 0: preconditions (check, don't assume)

1. Run the latest version: build and start the app from MSYS2 (`scripts/make/app.sh`).
2. Thrustmaster's package: note whether 2018.FFD.2 is installed (Apps list). Steps 1 to 5 run **without** it;
   step 6 with it.
3. GRID's friction set: Games tab, GRID, RGT friction **Add to file** done (game closed). Note it.
4. Levers: two rig axes besides steering, throttle and brake, each named in the Rig tab first (the clutch pedal is
   one). Axes only, not buttons. Note which two; with only one, step 3 is limited.
5. Logs tab: Level debug.

## Step 1: app, no game

1. Mapping tab: Target RGT; Steering rotation 90 to 270, default 270 (slider does not go above).
2. AXES / PEDAL SET: Clutch greys 2 and 3; Levers enables them; the rows not reported grey out (clutch with Levers,
   levers with Clutch).
3. Levers with a lever unmapped: Start greyed, lever rows amber, "LEFT LEVER NOT MAPPED: map it ...".
   Both mapped: Start works. One rig axis cannot drive both levers (picking it moves it).
4. Auto-map: A, B, X, Y to Button 6, 5, 4, 3; paddles to Down and Up; D-pad (no H-shifter gears: the RGT Target
   has no gear buttons).
5. Start (Mode Virtual): `joy.cpl` shows "RGT Force Feedback Pro", 12 buttons, hat, axes per the AXES table.
6. Each AXES x PEDAL SET row of the table in `target-rgt.md`: move each pedal/lever, check the axis it moves in
   `joy.cpl` and the Live tab; pedals and levers rest at the top.
7. Centring spring set to 50% (off by default): felt after Start; **Force** button toggles it, Shadow view shows "Force: on/off";
   on again at the next Start.
8. Stop: rig back (unhidden), virtual RGT gone.

## Step 2: GRID, Mode Virtual, the default (5 axes, Clutch)

Re-proves the known result, then fills the gaps.

1. GRID's controls: RGT preset picked (preset 5); game shows the wheel by name.
2. Steering direction and full lock at 270.
3. Throttle and brake full range. Clutch pedal: expected to brake (Slider 0); record what happens.
4. Every button 1 to 12 and the hat: what GRID does with each in menus, in the car and in replay. Fill the Button
   column of Results. Goal: which buttons reach GRID's replay controls (the reason for the RGT).
5. Shifter + / - (buttons 9, 10) change gear.
6. FFB: a lap; Live tab shows asked and played per effect kind; no lock-to-lock swing with the friction set.
7. Friction set **Remove from file**, one short run: the swing comes back (proves the set does it), then Add again.

## Step 3: GRID, Mode Virtual, levers and AXES

1. 5 axes, Levers: levers act as a second throttle and brake (GRID's preset reads Slider 1 / Slider 0).
2. 3 axes, Levers: pedal or lever, whichever is pressed further, drives each axis.
3. 2 axes, Levers: throttle and brake on one axis; note the direction GRID reads as throttle.
4. Shadow view: lever tabs fill as moved, with their source shown.

## Step 4: GRID, Mode Shim (32-bit)

1. Games tab: shim put in (32-bit). With GridMTFix or another `dinput8.dll`: chained, given back after Remove.
2. Repeat step 2 points 1 to 6 (default axes), then step 3 point 1 (levers).
3. Mode Shim starts no virtual wheel and no hide filter (log).
4. Game quit: forces stop.

## Step 5: robustness (Mode Virtual, GRID)

1. Alt+Tab out and back while driving, GRID windowed (fullscreen Alt+Tab crashes GRID itself, `games.md`):
   inputs and FFB return.
2. Kill the game (Task Manager) while forces play: forces stop (watchdog line in the log).
3. Stop in the app while in the game: rig back, no stuck force.

## Step 6: with Thrustmaster's driver installed (rgt-tm)

1. Mapping tab gear after the Mode buttons is amber (Target RGT, Mode Virtual); Start logs the driver.
2. Device Manager / `joy.cpl`: the real wheel's descriptor, 10 buttons (no 11, 12).
3. GRID (32-bit): no FFB at all, as documented. Inputs still work. Confirm and note.
4. Thrustmaster's Control Panel opens on the virtual RGT: note what it shows (no settings changed through it).
5. FFB through Thrustmaster's driver needs a 64-bit game with an RGT preset: none known. If one is found, test it
   ("maker ffb" lines in `wheelbri-driver-*.log`). Else record "no 64-bit game to test".
6. Stop and uninstall: only WheelBri's marked registry entries go; Thrustmaster's stay (check its Control Panel
   still opens).
7. Uninstall Thrustmaster's package afterwards; GRID gets FFB again (Windows' driver).

## Step 7: Linux / Steam Deck (Proton)

**Parked (2026-11-29):** done in one Deck session together with the TMX plan's Deck steps: the steps and results
are in `linux-thrustmaster-test-plan.md` (step 2), with the TMX's.

Before: the Deck has this version (`wheelbri.sh`, `bin/`); udev rules installed (`install-udev-rules.sh`, once);
GRID starts in its prefix (`oalinst.exe` run there once, `linux-test-plan.md` step 5); GRID's VSync on (the Deck's
screen is 90 Hz at most, so the 300 Hz fault does not apply; note the frame rate anyway). App's Rig tab: the rig
defined. Logs: `~/.local/state/wheelbri`, Level debug.

1. Desktop Mode, Mode Virtual, 5 / Clutch, GRID's friction set in the Linux prefix's `forcefeedback/devicesetup.xml`
   (Games tab): launch option `/home/deck/wheelbri/wheelbri.sh --target tm_rgt %command%`.
   - Log: `PROTON_ENABLE_HIDRAW=0x044F/0xB653` set by the script; the virtual RGT made; the rig hidden.
   - GRID: the RGT by name, preset picked; steering (270), throttle, brake, clutch; buttons as on Windows.
   - FFB through the kernel's HID PID driver: felt, no lock-to-lock swing; the ffb log's levels change.
2. Same, 5 / Levers: the levers as second brake and throttle. Slider 1 (right lever) is a Dial on Linux: check GRID
   still reads it.
3. Mode Shim: `wheelbri.sh --target tm_rgt --shim %command%` (32-bit shim). Shim put in before and taken out after
   (`--keep-shim` leaves it); 5 / Clutch: inputs and FFB as in point 1. No `-2147483648` in the shim log.
4. Game Mode: the launch option only; WheelBri starts with GRID and stops with it; Deck controls still work in menus.
5. Game quit and game killed: rig unhidden, forces stopped.

## Per-run checklist (every game x Mode x AXES/PEDAL SET)

1. Game sees "RGT Force Feedback Pro" / its preset.
2. Steering direction, 270 lock.
3. Throttle, brake (and clutch or levers) full range, no inversion.
4. Buttons per the order in `target-rgt.md`; Force never reaches the game.
5. FFB felt; Live tab asked and played.
6. Stop or quit: rig back, no stuck force.
7. Logs kept: `wheelbri-service-*`, `telemetry-*`, `ffb-*`, `wheelbri-driver-*` (rgt-tm), `wheelbri-shim-*` (Shim).

## Results

| # | OS | Game | Mode | AXES / PEDAL SET | TM driver | Inputs | Buttons | FFB | Notes |
|---|---|---|---|---|---|---|---|---|---|
| 1 | Win 11 | none (`joy.cpl`) | Virtual | 5 / Clutch | | ok, all rest at the top | 1-12, hat ok | spring 50% felt; Force toggles it | Stop: virtual RGT gone, R3 back |
| 2 | Win 11 | none (`joy.cpl`) | Virtual | 2 / Levers | | throttle, brake, both levers on Y only: throttle from the middle up, brake from the middle down | | | levers: left = handbrake, right = clutch pedal |
| 3 | Win 11 | none (`joy.cpl`) | Virtual | 3 / Levers | | left lever drives Y full range, right lever Rz (rest at max) | | | pedal and lever together (further wins) not checked: step 3 |
| 4 | Win 11 | GRID | Virtual (rgt-tm) | 5 / Clutch | 2018.FFD.2 installed | steering 270, throttle, brake ok; clutch works as a clutch (not brake) | menus ok; paddles and Shifter +/- change gear; D-pad ok; 11, 12: nothing in GRID (its controls cannot be rebound), as expected | felt, a lap: **through Thrustmaster's driver** (ffb log: constant only, slot 0) | paused + Alt+Tab: no crash, forces off while paused, back on resume; unpaused Alt+Tab crashes GRID. Stop slow (log at warn: no detail) |

Buttons seen in GRID:

| # | Button | Menu | Car | Replay |
|---|---|---|---|---|
| 1-12, hat | | | | |

Run 4 (step 2 closed 2026-11-27): in the car Shifter +/- and paddles change gear, the diamond buttons work, the
button mapped to rewind (on the radio) works, Start pauses; buttons 1-10 work in menus and in the car; Stop while
driving not checkable (stepping out opens GRID's pause menu); forces gone after it; none in a replay (rewind still on the keyboard). Expected today:
`grid.ini`'s replay set is for Target G25 only (preset 1); the RGT's preset has none.

Slow Start (2026-11-27, 2018.FFD.2 installed, `wheelbri-service-2026-11-27-02/03.log`, debug): every DirectInput
listing or open took ~30 s (hide check 30 s, wheel check 30 s, listing 30 s, open 30 s: ~2 min to Running). Stop
waited for the open in progress. Not reproduced: the next Starts (13:03, 13:34, driver still installed) were Running in
~0.5 s and Stop in ~0.2 s; `joy.cpl` opens at once. Cause not known; watch for it again.

Step 3 (2026-11-28, Mode Virtual, 2018.FFD.2 installed, levers: left = handbrake, right = clutch pedal; AXES changed
with Stop / Start while GRID ran):
- 5 / Levers: the levers act as a second brake (left) and throttle (right).
- 3 / Levers: right lever (clutch pedal) drives throttle, left lever (handbrake) brake. Pedal and lever together not
  checked separately.
- 2 / Levers: not usable in GRID, as expected: its RGT preset reads separate axes, so Y at rest (the middle) reads as
  half brake; the right lever drives Y to full brake, the left lever back towards none.
- Kill from a second screen (step 5 point 2, rgt-tm): no force left. But it does not prove the watchdog: GRID's
  last force was 0 (20:06:07, `ffb-2026-11-28-04.log`) before it ended, so losing focus had zeroed it; "0 watchdog
  stops". Redo with GRID in focus (`sleep 30; taskkill`).
- Shadow view: all three show the levers as mapped (right lever lights with the clutch pedal, left with the handbrake).

No force feedback in GRID (2026-11-28), found: the monitor at 300 Hz. GRID's force sum then gives
`lMagnitude = -2147483648` (shim log `wheelbri-shim-2026-11-28-172.log`), which Windows' HID PID driver clamps to
-10000 (trace: every Set Constant Force `00 F0D8`, `wheelbri-driver-2026-11-28-16..24.log`), WheelBri's frozen-force
guard fades, and Logitech's driver (G25) drops. Same with vsync on, fresh GRID settings, verified game files.
144 Hz with vsync on: forces again (`ffb-2026-11-28-29.log`: 3354 constant updates, 251 different levels).
Step 2 FFB (B1 point 6), step 3 and step 5 need a redo at 144 Hz only where they depended on FFB.

Step 2 points 6-7 and step 5 point 2 (2026-11-29, Mode Virtual, Windows' driver, 144 Hz + vsync, fullscreen):
- Friction set out: the wheel swings left and right on its own in the circuit menu (GRID's baseFriction -25). Set in
  (0): smooth, force feedback felt (`ffb-2026-11-29-02.log`: 2679 updates, 2222 levels; `-03`: 6701, 4756).
- Game killed while driving (`sleep 30; taskkill`): last update 10:35:01.965, driver saw the silence at 10:35:02.955,
  force stopped 10:35:03.420 (watchdog stop 1); after it the wheel as before any game.

Step 4 (2026-11-29, Mode Shim, 32-bit, 144 Hz + vsync): works. 5 / Clutch (`ffb-2026-11-29-05.log`: 5293 updates,
4420 levels) and 5 / Levers (`-06`: 3972, 3269); steering, pedals, levers and force feedback as in Mode Virtual. No
`-2147483648` from GRID in the shim logs. Service logs: no virtual RGT, no hide filter (Mode Shim's split holds).

## Done when

Every step has a row or a recorded blocker; README Status, `games.md` (GRID: Shim, levers, buttons, Linux) and
`target-rgt.md` Known updated; `CLAUDE.md` Verified / Not verified changed to match.

## Doc mismatch found while writing

`targets.md` (Force feedback) says the RGT with Thrustmaster's driver is "not supported yet"; `target-rgt.md` says it
is (one force through the driver, 64-bit games only). Settle it with step 6 and fix the wrong one.

Run 4 (2026-11-27): 32-bit GRID **got** force feedback with 2018.FFD.2 installed, through Thrustmaster's driver
(`ffb-2026-11-27-01.log`: 20243 effect updates, all constant in slot 0; GRID through Windows' driver sends friction,
spring and damper too, as in `ffb-2026-11-25-09.log`). `target-rgt.md` ("64-bit only, GRID gets no force feedback")
is wrong on this PC: find why (32-bit registration) before changing it.

Why (2026-11-27, `reg query`): 2018.FFD.2 registers its force feedback driver {C3CF74D5-...} for both: HKLM
`Classes\CLSID\...\InProcServer32` = `system32\tmffbdrv.dll` and `WOW6432Node\Classes\CLSID\...` =
`SysWOW64\tmffbdrv.dll`. The 32-bit one was added **by hand** earlier (user, 2026-11-28), not by 2018.FFD.2 (run 2,
2026-11-23: 64-bit only). So `target-rgt.md` is right for a stock install; run 4's FFB came through that manual
registration.

Step 6 points 1-4 (2026-11-27, Start 5 / Clutch): `joy.cpl` opens at once, app stopped and running. Thrustmaster's
Control Panel on the virtual RGT: "RGT Force Feedback Pro", hat, Wheel (X axis), 10 buttons, AXES radio set to
**3 axis mode** while WheelBri reports 5 / Clutch (its own setting, not read from the device); tabs Test Input and
Test Forces. After Stop it goes almost at once.

Step 6 point 5 (2026-11-28): Thrustmaster's Control Panel, Test Forces, wheel at 10% in Moza's app: the wheel moves.
`wheelbri-driver-2026-11-28-05.log`: 2140 "maker ffb" lines (e.g. `40 1a 16 00 00 -> -0.796`), `ffb-2026-11-28-06.log`:
2105 constant updates played (20:09:23-20:09:58). Force feedback through Thrustmaster's driver works, no 64-bit game
needed; GRID (32-bit) does the same (run 4).

Step 6 point 7 (2026-11-28, 2018.FFD.2 uninstalled, app stopped): its CLSID {C3CF74D5-...} is gone; the RGT's OEM key
(`...\Joystick\OEM\VID_044F&PID_B653`) holds only WheelBri's mark (`WheelBri` = 1): no OEMForceFeedback, so
Windows' driver plays the effects again. The mark stays by design (Start writes OEMName and OEMData under it again;
`clean-pc.ps1` removes it, and the key once empty). GRID's force feedback through Windows' driver: Part 2.

Left after the uninstall (2026-11-28): HKCU `...\OEM\VID_044F&PID_B653\OEMForceFeedback` with CLSID {C3CF74D5-...},
`Attributes`, an `Effects` key, no WheelBri mark. Start still took rgt-tm (10 buttons in `joy.cpl`,
`wheelbri-service-2026-11-28-07.log`): `makerFfbDriverInstalled` checks only that entry, not that the CLSID is
registered and its DLL exists. Bug to fix before Part 2's results count.
Fixed in aaf5559 (2026-11-28): with the stale HKCU entry still there, Start took the plain RGT ("Windows' force
feedback driver (Thrustmaster's is not installed)", one line naming the stale entry); `joy.cpl` shows 12 buttons.
