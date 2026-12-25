# Target TMX test plan (plan, 2026-11-25)

Status: **Windows done** (steps 1-6, accessories, 2026-12-06); Linux: done, ACC and DiRT Rally 2.0 with the TH8A and TSS (B3)
(`linux-thrustmaster-test-plan.md`).
Goal: prove Target TMX (Thrustmaster TMX PRO Force Feedback, 044F:B67F) in WheelBri 1.0.5
in a game for the first time, and close its "not yet tried" line in README Status, `games.md` and `target-tmx.md`.

Rig: Moza R3 base, pedals with the clutch add-on, Moza H-pattern shifter.

Test only through the app's normal flow: pick the Target, set the mapping, Start (Linux: `wheelbri.sh`, as the other
plans).

## What is known today (from the docs)

| What | State |
|---|---|
| Any game | not tried |
| DiRT Rally 2.0 | reference game: has a TMX preset (from its files, not checked in the game) |
| GRID (2019) | second check: has a TMX preset (from its files) |
| Button names and places | from two games' presets and the manual; LB/RB inner vs outer not checked |
| Thrustmaster's driver installed (`tmpid.dll`) | expected to drive FFB through the same HID PID reports; not tried |
| Mode Shim | built; no known older DirectInput game with a TMX preset |
| Linux / Steam Deck | works in ACC (Game Mode too) and DiRT Rally 2.0, there with the TH8A and TSS (`linux-thrustmaster-test-plan.md`) |

## Accessories (first, 2026-11-30)

The TMX's accessories, to add to the Target and then test: H-pattern shifter (7+1), sequential shifter (+/-),
handbrake. The pedals are in already; nothing else exists for a TMX (the wheel is not detachable).

Decided (2026-11-30): as on a real PC, each its own virtual USB device next to the virtual TMX, shown only when the
rig has it mapped (facts: `captures/tmx/README.md`, "Accessories"):

- **TH8A** (044F:B660, "T500 RS Gear Shift"): H 7+1 plate = buttons 1-7 gears, 8 reverse; +/- plate = 9 down,
  10 up. Covers A1 and A2.
- **TSS Handbrake** (044F:B695, "TSS Handbrake": its firmware's USB descriptors): the lever on Y, resting at the
  top; its +/- mode on buttons 1 and 2. The Rig's Handbrake maps to its lever by itself (TMX only). Covers A3.
- On the TMX's DIN port a real TH8A gives sequential only and a TSS nothing (Thrustmaster KB 1801), so the TMX
  itself gets no new inputs.
- To test (each): `joy.cpl` lists "T500 RS Gear Shift" and "TSS Handbrake" next to the TMX while running, only
  when something is mapped to them; gears 1-7, R, +/- and the lever there; DiRT Rally 2.0 offers its `tm_shifter`
  and `tm_tss_hb` presets and they work in a stage (then step 2.5's handbrake on B is not needed).

## Step 0: preconditions (check, don't assume)

1. Build and drivers are this version (installer or `drivers.sh -Install`); About shows 1.0.5.
2. Games installed: DiRT Rally 2.0 (Windows). Check whether GRID (2019) is owned and installed; check whether ACC's
   controller list has a TMX preset (if yes, ACC joins step 3).
3. Thrustmaster's package for Windows 10/11: note whether it is installed. Steps 1 to 4 run **without** it; step 5
   with it.
4. Logs tab: Level debug.

## Step 1: app, no game

1. Mapping tab: Target TMX; rotation slider stops at 900.
2. Auto-map: A, B, X, Y, paddles, D-pad, and (since the TH8A, 2026-11-30) the H-shifter gears 1-7 and reverse;
   LB, RB, View, Menu, LSB, RSB, Xbox left for the user (map them).
3. Xbox button: its own XBOX group in the Mapping tab (hidden until mapped: Unhide); in the Shadow view on the base,
   lower right, through the wheel. Pressed: lights in Shadow and `joy.cpl` 13; no Windows Game Bar or other Xbox
   reaction.
4. Start (Mode Virtual): `joy.cpl` shows "Thrustmaster TMX Racing Wheel", 13 buttons listed (the 13th: Xbox), hat;
   axes X, Rz throttle, Y brake, Slider 0 clutch; pedals rest at the top.
5. PEDAL MODE Swapped (next Start): Rz carries the clutch, Slider 0 the throttle. Back to Normal.
6. Combined pedals on: one axis as on the other Targets. Off again.
7. Centring spring 50%: felt after Start; at 100%, turned and let go, it settles at the centre without wobbling.
8. Shadow view: each button lights at its place with the game's number.
9. Stop: rig back, virtual TMX gone.

## Step 2: DiRT Rally 2.0, Mode Virtual (reference)

1. Controls: game detects the wheel and offers its TMX preset; pick it.
2. Rotation: Steering rotation 900 (or the game's lock), same in Moza's software; steering direction and full lock.
3. Throttle, brake, clutch full range, no inversion.
4. Every button 1 to 12 and the hat: what the preset assigns to each (fill Results). Check LB/RB vs LSB/RSB:
   whether the game's preset matches the names in `target-tmx.md`.
5. Handbrake: the preset puts it on button 9 (B; `captures/tmx/dr2-tm_tmx.xml`): check it works.
6. A stage: FFB felt; Live tab shows what the game asks (expected: steering force and friction, as the G920) and
   what reaches the wheel.
7. PEDAL MODE Swapped, one short run: the game's throttle and clutch swap (as a real TMX). Back to Normal.
8. Combined pedals, one short run: note how the game reads it.

## Step 3: GRID (2019) and ACC, Mode Virtual (if installed / if ACC has a TMX preset)

1. Same as step 2 points 1 to 6.
2. GRID (2019): note any game-specific value that breaks (as GRID 2008's RGT friction) and whether a game profile
   is needed.

## Step 4: robustness (Mode Virtual, DiRT Rally 2.0)

1. Alt+Tab out and back while driving: inputs and FFB return.
2. Kill the game (Task Manager) while forces play: forces stop (watchdog line in the log).
3. Stop in the app while in the game: rig back, no stuck force.

## Step 5: with Thrustmaster's driver installed

1. Mapping tab gear after the Mode buttons is amber (Target TMX, Mode Virtual); Start logs "the virtual TMX:
   Thrustmaster's force feedback driver is installed" (without it, at info: "Windows' force feedback driver").
2. Device Manager: `tmhidusb.sys` does not bind the virtual TMX; `tmpid.dll` is the FFB driver for it.
3. DiRT Rally 2.0: repeat step 2 points 1, 3, 6. FFB as without the driver; Live tab shows the effects.
4. Thrustmaster's Control Panel on the virtual TMX: note what it shows (change nothing through it).
5. Stop and uninstall: only WheelBri's marked registry entries go; Thrustmaster's stay (its Control Panel still
   opens).

## Step 6: Mode Shim (optional)

DiRT Rally 2.0, ACC and GRID (2019) don't take the shim. NFS Heat lists the TMX (EA's tested wheels) and takes the
shim (as the G920): the game for this step. Games tab, shim put in, repeat step 2 points 1 to 6.

## Step 7: Linux / Steam Deck (Proton)

**Parked (2026-12-06):** done in one Deck session with the RGT's Linux step: the steps (B3 included) and results are
in `linux-thrustmaster-test-plan.md` (steps 1, 3-6).

DiRT Rally 2.0 needs 103 GB (Deck had 75 GB free, `linux-test-plan.md` step 3): check space first.

1. Desktop Mode: `wheelbri.sh --target tm_tmx %command%`; `PROTON_ENABLE_HIDRAW=0x044F/0xB67F` set by the script
   (check the log).
2. DiRT Rally 2.0 (or ACC, if it has the preset): step 2 points 1 to 6.
3. FFB through the kernel's HID PID driver.
4. Game Mode: launch option only; WheelBri starts and stops with the game.

## Per-run checklist (every game x Mode x PEDAL MODE)

1. Game sees "Thrustmaster TMX Racing Wheel" / its preset.
2. Steering direction and rotation.
3. Throttle, brake, clutch full range, no inversion.
4. Buttons per the order in `target-tmx.md`; Xbox button never pressed.
5. FFB felt; Live tab asked and played.
6. Stop or quit: rig back, no stuck force.
7. Logs kept: `wheelbri-service-*`, `telemetry-*`, `ffb-*`, `wheelbri-driver-*`.

## Results

Step 0 (2026-11-29): WheelBri drivers installed; DiRT Rally 2.0 and GRID (2019) installed; Thrustmaster's
driver not installed (steps 1 to 4 run as they are); Logs Level trace.
ACC: has a TMX preset, listed and loads (ACC joins step 3).

Step 1, first try (2026-11-29, `wheelbri-service-2026-11-29-07.log`): Start ran Mode Shim (12:21:22) with the
Helper not running (12:11:16), so no virtual TMX and the R3 not hidden, as Mode Shim does by design; not a TMX fault
(B67F is in every list the hide filter and virtual wheel use). Start also set `target_profile = tm_tmx` in the 5
shim games; Stop removes shims only after a game loaded one (`shim_at_stop`), so they stay. Retry in Mode Virtual.

Step 1 (2026-11-29), Mode Virtual: virtual TMX present, rig hidden, ACC sees the TMX.
Item 4: joy.cpl X steering, Rz throttle, Y brake, Slider 0 clutch, 13 buttons, hat, pedals rest at the top and
press down fully (pass). Item 8: Shadow view, every mapped button and the pedals at their places (pass).
About: 1.0.5. Item 1: 450 degrees each side, 900 in all (pass). Item 2: Auto-map from the Rig: A B X Y, paddles,
D-pad; no gears (pass). Item 5 (`telemetry-2026-11-29-16.log`, by raw pedal): Swapped: clutch -> Rz, throttle ->
Slider 0, both rest at max and press to 0; back to Normal: throttle Rz, clutch Slider 0 (pass). Item 6: combined:
throttle Rz middle -> 0, brake Rz middle -> max, Y rests in the middle, clutch Slider 0 max -> 0 (pass).
Item 3: XBOX group hidden until mapped; rig 24 (HOME) -> Xbox lights in Shadow and joy.cpl 13; telemetry
(`telemetry-2026-11-29-17.log`, 23:04:43) raw bit 24 -> out bit 12 (pass).
Item 7: centring spring felt, but weak even at 100%: linear, percent x position (`CentringSpring.hpp`), so 100%
gave full force only at 450 degrees (the run reached 0.6 = 60%).
Changed to a curve the user drew, in degrees (2026-11-30, `kCentringSpringCurveDeg`): 900 wheel ~47% at 90 degrees,
all at the lock; retested: felt (pass, 2026-11-30). Reverted to the straight line the same day
(`d6df98b`): the Moza's own rotation lock (Pit House) seemed gone with full force at the lock; Moza's limits stay.
Item 9: Stop: R3 back, virtual TMX gone (pass).

Accessories A1-A3 (2026-11-30): the TH8A (H 7+1 and +/-, 044F:B660) and the TSS Handbrake (lever and +/-,
044F:B695) are in the TMX Target: Mapping tab (SHIFTER, HANDBRAKE groups; Handbrake axis row; gears and the Rig's
Handbrake auto-mapped), Live tab (Shadow: the TH8A's gate and the TSS's lever on the pedals' baseline; List: the
Handbrake row, the accessories' buttons by their own names). Facts: `captures/tmx/README.md`. Still to do before a
game can see them: the driver's two identities, the service creating them at Start, Linux uhid (see the test
points under "Accessories" above).

2026-11-30, the virtual TMX in joy.cpl, no input at all: the driver was built 2026-11-29 16:00, before StatePacket v4
(`cc9f19a`, 2026-11-30); its decoder drops any other version without a log line (`StatePacket.cpp:42`,
`Driver.cpp:790`). After `drivers.sh -Only wheel -Install`: the wheel works in joy.cpl (pass). No shifter or
handbrake there yet: B1-B3 not built.

B3 (Linux, code; 2026-11-30): `mappedAccessories` (core: an accessory button with a source, or the TSS's lever);
`wheelbri-uhid --accessories TH8A,TSS` (one uhid device each, on the virtual bus, fed from the wheel's own packets on
41329, so no ports of their own on Linux); the app passes the mapped ones; `wheelbri-service --mapped-accessories`
for `wheelbri.sh`, which adds 0x044F/0xB660 and 0x044F/0xB695 to `PROTON_ENABLE_HIDRAW`; udev rules for both. Found
by the new tests: `neutralReport()` had the handbrake at 0 (pulled); now 65535 (released). Linux build in the cloud
workspace: 1971 tests pass (`ctest`), `wheelbri_ui_tests` 91 pass, 1 skipped. Still to see on a Linux PC or the
Deck: both devices listed (`ls /dev/hidraw*`, the kernel log) and read by a Proton game (S7).

B1-B2 (Windows, code; 2026-11-30): the driver presents `wheelbri\TM_TH8A` and `wheelbri\TM_TSS` (INF ids; its
`Link` on the accessory's port 41332 / 41333, `packAccessoryInput`, no force feedback, writes and feature reports
refused); `CreateVirtualWheel` takes the wheel's accessory names after the wheel (and trueforce-probe), an older
helper's refusal falls back to the wheel alone; `VirtualWheelDevice` makes one software device each (its own
container), the session sends the state to their ports; an accessory mapped or unmapped while running is said as
waiting for the next Start. Linux tests as above (1973 pass); the Windows build (app, service, helper, tests)
compiles with MinGW GCC 13 in the cloud workspace, no warnings.

B1, B2 (2026-11-30, Windows 11, Mode Virtual, the user in joy.cpl): "T500 RS Gear Shift" and "TSS Handbrake" listed
next to the TMX while running, and both work there (pass). B4: joy.cpl part pass; DiRT Rally 2.0 still to do.

S2.1-S2.3 (2026-12-04, Windows 11, Mode Virtual, DiRT Rally 2.0, app at `8d9e5ea`, 2342 tests pass; the user in the
game's Controls): the wheel is detected and its TMX preset picked; the TSS listed as its own device with its
preset (B4, TSS part; the HGP Shifter was not connected, so no TH8A: `wheelbri-service-2026-12-04-07.log`,
only "virtual TSS ... created", 15:09:18). Rotation 900, direction right, full lock both ways. Throttle, brake and
clutch full range, not inverted (pass). S2.4 so far: the game names buttons 3 X, 4 LB, 5 A, 6 LSB, 7/8 S1/S2,
10 Y, 11 RSB, 12 RB, hat as D-pad: the same numbers and LB/LSB/RSB/RB places as `target-tmx.md`.

B4, S2.5, S2.6 (2026-12-04, DiRT Rally 2.0, Mode Virtual, Normal; `wheelbri-service-2026-12-04-09.log`,
`telemetry-2026-12-04-09.log`): the virtual TH8A and TSS created next to the TMX (16:19:54); the HGP and HBP come in
through the R3 (one source, 346e:0005: gears on its buttons 112-119, the handbrake on axis 7). The game took its
`tm_shifter` and `tm_tss_hb` presets with nothing set by hand; a stage with the manual-with-clutch gearbox: every gear
and R, the car stalls on a bad start; the handbrake on the TSS works (user; B4, S2.5 pass). FFB felt and true to
the road, a little weak (user): the game plays constant (p95 0.76, max 0.85) and friction (p95 0.40, max 0.50), and
the same reaches the wheel; 30320 packets, 0 failed, 0 watchdog stops (S2.6 pass; the telemetry stands in for the
Live tab). The strength is the game's and Pit House's. Paddles: work (user, an earlier run). B (button 9, the
preset's handbrake) not pressed yet. Stop: the game says the device disconnected, as expected.

S2.4 end, S2.7, S2.8 (2026-12-04, DiRT Rally 2.0, Mode Virtual): B (button 9) is the handbrake, before the start and
in a corner (user; S2.4 pass). Swapped (`telemetry-2026-12-04-11.log`, "throttle and clutch swapped at Start"): the
throttle moves Slider 0 (to 6268), the clutch Rz (to 2781); in the game the throttle is the clutch and the clutch
the throttle (user; S2.7 pass). Combined (`telemetry-2026-12-04-13.log`): Rz and Y rest at 32767; the throttle takes
Rz to 2804, the brake to 64229, Y stays in the middle, the clutch on Slider 0 as normal. DiRT Rally 2.0's TMX preset
reads Rz and Y as two pedals, so both show 50% at rest and one axis moves either way from the middle (user): the
game reads it as WheelBri sends it, but the preset is not made for it (S2.8 recorded).

S3, GRID (2019) (2026-12-04, Mode Virtual, Normal; `wheelbri-service-2026-12-04-14.log`, `telemetry-2026-12-04-14.log`,
the 19:40 Start): the game sees the TMX, the TH8A and the TSS with their presets; 900 (450 each side), right
direction, full lock both ways (out_steer 0 / 64683); throttle, brake, clutch rest at 0 and reach 100 (0 / 65535).
Buttons (user): 1 left paddle, 2 right paddle, 7 radio, 8 start, 4, 6, 11, 12 react; 13 (Xbox) shown as button 13;
TH8A 1-7 gears 1-7, 8 reverse, 9 sequential down, 10 up; TSS 1 and 2 sequential up and down. A lap with the H
shifter, the clutch and the handbrake: all work (user). FFB: constant and friction, 51475 packets, 30852 wheel
updates, 0 failed, 0 watchdog stops.

S3, ACC (2026-12-05, Mode Virtual, Normal; `wheelbri-service-2026-12-05-02.log`, `telemetry-2026-12-05-02.log`): the
game's TMX preset loaded; 900 (450 each side), no delay, full lock both ways (out_steer 0 / 65535); throttle, brake,
clutch from 0 to full (0 / 65535); every button the preset gives a function shows up; FFB feels right (user).
ACC has no H-shifter or handbrake support (user), so the TH8A and TSS are not tried there. FFB: constant (p95 0.90,
max 1.00) and damper (0.80) reach the wheel as asked; 7762 packets, 0 failed, 0 watchdog stops. Stop with ACC still
running (10:43:38.776): every effect stopped, the virtual TMX, TH8A and TSS removed by 10:43:38.950; ACC says the
device disconnected, then misbehaves, as it does whenever a wheel is unplugged, the Moza R3 too (user): not a
WheelBri fault.

S4 (2026-12-05, DiRT Rally 2.0, Mode Virtual; `wheelbri-service-2026-12-05-03.log`, `ffb-2026-12-05-03.log`):
Alt+Tab: FFB fades out and back in (user; pass). The game killed while forces play: the force stops (user; pass).
Stop while in the game: shown in DR2 and ACC (S2, S3: every effect stopped, no stuck force). **The app killed**
(`taskkill /F /IM wheelbri.exe`, 13:50, the log ends with no stop lines) while a constant force of 0.1984 played
(`ffb-...-03.log` 13:50:21): the R3 held it, the wheel turned to its lock and stayed there, after the game was quit
too, until the wheel was power-cycled (user; **fail**). Cause: every effect is made with `dwDuration = INFINITE`
(`WheelDinput.cpp:319`); only the app's Stop or watchdog stops it, and neither runs when the process dies. Every
Target, both Modes. Fix proposed: a lease (finite effect duration, re-started by the loop on the clock).

S4 retest after the lease (2026-12-05, `49eeb82`: every effect a 400 ms lease, renewed every 200 ms; Linux: the
kernel erases a dead process's effects): DiRT Rally 2.0, the app killed again while driving
(`wheelbri-service-2026-12-05-04.log` ends 19:23:05 without a Stop) with a constant force of -0.72 and friction
playing (`ffb-2026-12-05-04.log`): the force ends on the wheel by itself, FFB felt as before (user; S4 pass).

S5 (2026-12-05, Thrustmaster's 2026_TTRS_2.exe installed, no real TMX ever plugged in): the package is staged, not
deployed: `tmffbwheel.inf` (oem73.inf, 2.11.57.0) in the driver store with `amd64/tmpid64.dll` and `x86/tmpid.dll`,
but no `tmpid.dll` in System32 or SysWOW64, no `tmhidusb.sys`, no `tmhidusb` service: the INF copies them only in
`[USB_Install_TMX]`, run for a real `USB\VID_044f&PID_b67f`. The installer's own DirectInput entry is there
(`OEM\VID_044F&PID_B67F\OEMForceFeedback` CLSID {7EC33D90-...} -> `%SystemRoot%\system32\tmpid.dll`). Start
(`wheelbri-service-2026-12-05-08.log`, 20:00:51): gear amber, "Thrustmaster's force feedback driver is installed",
its CLSID in HKCU and HKLM left in place; DiRT Rally 2.0: no FFB (user), 0 packets in 253 s
(`telemetry-2026-12-05-08.log`). Most likely DirectInput cannot load the missing tmpid.dll. **Fail**: the TMX check
(`makerFfbDriverInstalled`, `VirtualWheelDevice.cpp:977`) reads the registry only, unlike the RGT's (entry, class
and DLL). Not tried: a PC where the package is deployed (a real TMX plugged in once).

S5 fix (2026-12-05): the TMX gets the RGT's check (entry, class, DLL: `maker_ffb_driver::State` None / Installed /
NotInPlace). With the package staged: gear not amber, the DirectInput warning names the keys
(`wheelbri-service-2026-12-05-12.log` 21:01:26). The keys removed (HKLM: `reg delete`; HKCU: `reg delete` "Access is
denied" even elevated, though Delete is granted; PowerShell `Remove-Item -Recurse` works): Start says "Windows' force
feedback driver", WheelBri writes its HID PID entry in HKCU, FFB back in DiRT Rally 2.0 (user), 46504 packets, 0
failed, constant and friction reach the wheel as asked (`wheelbri-service-2026-12-05-15.log`,
`telemetry-2026-12-05-15.log`). S5's other points (Device Manager, Thrustmaster's control panel, uninstall) need the
package deployed, which takes a real TMX plugged in once: not testable on this rig. Backups of the removed keys:
`captures/tmp/tmx-ffb-hkcu.reg`, `captures/tmp/tmx-ffb-hklm.reg`.

S5, Thrustmaster's driver in place (2026-12-06; tmpid64.dll copied by hand to System32 as the INF does for a real TMX,
the keys back): DiRT Rally 2.0 crashed at start, `0xc0000374` heap corruption in ntdll (Application Error 1000),
before tmpid.dll sent a single report to the virtual TMX (driver trace). WheelBri's HID PID layout and the one
tmhidusb.sys shows Windows differ in every report ID and size. With the TMX's maker's identity (`wheelbri\TM_TMX_TM`,
tmhidusb.sys's block 1 byte for byte; effect blocks answered, reports logged "tmx-tm"): no crash (user), controls as
before, no FFB yet (not played). `wheelbri-driver-2026-12-06-04.log`: Pool, Create New Effect (type 1), Block Load
"ok, block 1", Set Effect 0x0B, range `40 11 55 d5` (900 degrees); Set Constant 0x0D on block 1, -52..+53 of 127
over the drive (1047 in 78 s): the steering force; Set Condition 0x0F; Effect Operation start on blocks 1 and 4,
~96 a second; vendor 0x59 (64 bytes) 85133 times with one byte cycling f3..fa (a poll, no force); vendor feature
0xEF read 88 times, not answered. Next: play it (Thrustmaster's reports translated to WheelBri's for HidPid).

S5, Thrustmaster's driver played (2026-12-06; its reports translated for HidPid, `MakerPid`): DiRT Rally 2.0, no
crash, FFB felt but weaker than with Windows' driver (user). `telemetry-2026-12-06-04.log`: constant p95 0.39 / max
0.43 (Windows' driver, `telemetry-2026-12-04-09.log`: 0.76 / 0.85) and a damper p95 0.33 (Windows' driver: friction
0.40); played as asked, 0 failed. `wheelbri-driver-2026-12-06-05.log`: tmpid.dll's own Set Constant goes -53..+54 of
127, no Device Gain report, and DR2 sent none with Windows' driver either: tmpid.dll halves the force itself (it has
its own gain logic; its default strength without its control panel run: not verified). Its layout has no friction
(constant, four waves, spring, damper only), so DR2's friction comes as a damper. Nothing it sent was dropped.

S5 end (2026-12-06): Thrustmaster's driver taken out again (its DLLs and keys): plain `wheelbri\TM_TMX`, Windows'
driver; DiRT Rally 2.0 FFB stronger again (user), constant p95 0.78 / max 0.84, friction 0.45
(`telemetry-2026-12-06-05.log`): as before the change (pass). S5 done; the deployed package's control panel and
uninstall points need a real TMX.

Thrustmaster's package uninstalled afterwards (2026-12-06, user). Not verified: why tmpid.dll sends half the force
(its overall strength in Thrustmaster's control panel, never run here, is the likely setting); to try with a real TMX
or the package deployed again.

NFS Heat, Mode Virtual (2026-12-06, `telemetry-2026-12-06-07.log`, the launch at 13:25 once Thrustmaster's leftover
keys were removed): FFB felt, rich (user); constant p95 0.25 / max 0.50, damper 0.56, spring 0.47, sine 0.16, square
0.28, played as asked; full lock both ways, throttle and brake full range. As the G920 for comparison
(`telemetry-2026-12-06-08.log`, G HUB's force feedback driver): the same five effects, constant 0.25 / 0.50, damper
0.28, spring 0.46: the game gives the TMX a damper about twice as strong. (2026-10-11, as the G920: the same five,
constant never over 0.30.)
S6, NFS Heat, Mode Shim (`wheelbri-shim-2026-12-06-229.log`, `telemetry-2026-12-06-09.log`): the shim in
NeedForSpeedHeat.exe with target_profile tm_tmx presents the R3 as "Thrustmaster TMX Racing Wheel" (4 axes, 13
buttons, 1 POV); steering, throttle, brake, buttons, hat and FFB fine (user; clutch and sequential not tried); 13302
packets, 0 failed, damper 0.56 again, spring 0.47, constant 0.25, sine 0.16, square 1.00 (pass).

| # | OS | Game | Mode | PEDAL MODE | TM driver | Inputs | Buttons | FFB | Notes |
|---|---|---|---|---|---|---|---|---|---|
| 1 | Win 11 | DiRT Rally 2.0 | Virtual | Normal | no | pass | 3-8, 10-12, hat as `target-tmx.md`, 9 B handbrake | pass (constant, friction 1:1) | TH8A + TSS presets taken |
| 2 | Win 11 | DiRT Rally 2.0 | Virtual | Swapped | no | pass: throttle and clutch swap | | | |
| 3 | Win 11 | DiRT Rally 2.0 | Virtual | Normal, combined | no | one axis from the middle; brake axis at 50% | | | the preset reads two pedals |
| 4 | Win 11 | GRID (2019) | Virtual | Normal | no | pass | 1-2 paddles, 7 radio, 8 start, 13 seen; TH8A 1-10, TSS 1-2 | constant, friction, 0 failed | TH8A + TSS presets taken |
| 5 | Win 11 | ACC | Virtual | Normal | no | pass | preset's buttons all seen | constant, damper, 0 failed | no H shifter or handbrake in ACC |
| 6 | Win 11 | DiRT Rally 2.0 | Virtual | Normal | 2026_TTRS_2 staged | pass | | none until its keys removed, then pass | warning names the keys |
| 7 | Win 11 | DiRT Rally 2.0 | Virtual | Normal | tmpid.dll in place | pass | | pass, half strength, damper for friction | tmx-tm identity |
| 8 | Win 11 | NFS Heat | Virtual | Normal | no | pass | | pass, damper 2x the G920's | |
| 9 | Win 11 | NFS Heat | Shim | Normal | no | pass | hat, buttons fine | pass | clutch not tried |

Buttons seen in the game's TMX preset:

| # | Name in `target-tmx.md` | DiRT Rally 2.0 | GRID (2019) | ACC |
|---|---|---|---|---|
| 1-12, hat | | | | |

## Done when

Every step has a row or a recorded blocker; README Status, `games.md` (DiRT Rally 2.0, others tried),
`targets.md` and `target-tmx.md` Known updated ("not yet tested in a game" gone); `CLAUDE.md` Verified / Not
verified changed to match.
