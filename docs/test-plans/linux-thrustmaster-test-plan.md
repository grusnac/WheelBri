# Linux test plan: Targets RGT and TMX (plan, 2026-12-06)

Status: **steps 1.5, 2, 3, 4 and 6 done (rows 1-10, 2026-12-25); step 5 (TMX in Mode Shim, optional) not run: NFS Heat is not installed.** Run as part of `linux-test-plan.md` Sweep 2 (S0 first, then S1.4,
S2.7, S4.1, S5). Goal: prove the Thrustmaster Targets on Linux (Steam Deck, Proton) in one session:
the RGT (its Linux step, `rgt-test-plan.md` step 7) and the TMX with its TH8A and TSS Handbrake (`tmx-test-plan.md`
B3 and step 7). Both pass on Windows 11 (their plans' Results). Results go here; the two plans point to this one.

Rig: Moza R3 base and pedals with the clutch add-on, Moza HGP shifter and HBP handbrake. On Windows they come in
through the R3 (gears on its buttons 112-119, the handbrake on axis 7), on the Deck too (`linux-test-plan.md` S0:
kernel 7.2.7 gives the R3 128 buttons). The TH8A and TSS need those Rig controls.

Order: the RGT first (270 degrees, the R3 at 270 in Moza's app): steps 1.5, 2, 6. Then the TMX with the R3 at 900.

Test only through the app's normal flow on Linux: the Rig and Mapping tabs set up in the app (Desktop Mode), the game
started by its Steam launch option `wheelbri.sh` (both Modes). Before any "no input": the order in
`.claude/rules/linux.md` (kernel log, `--list`, telemetry `out_*`, the game's own controller choice).

## What is known today

| What | State |
|---|---|
| RGT, Linux | built, not tried; Race Driver: GRID is installed on the Deck and runs (`linux-test-plan.md` step 5) |
| TMX, Linux | built, not tried; `wheelbri.sh` sets `PROTON_ENABLE_HIDRAW=0x044F/0xB67F` |
| TH8A and TSS, Linux (B3) | built: `wheelbri-uhid --accessories TH8A,TSS`, one uhid device each, fed from the wheel's packets; `wheelbri.sh` adds `0x044F/0xB660` and `0x044F/0xB695` when they are mapped; tests pass in the cloud build; never seen on a Linux PC |
| Games with a TMX preset | ACC (installed on the Deck; no H-pattern or handbrake), DiRT Rally 2.0 (103 GB, did not fit: 75 GB free on 2026-11-07), GRID (2019) (size not checked) |
| Force feedback | through the kernel's HID PID driver (Linux 6.15+ for the R3), as the other Targets; Thrustmaster's own drivers do not exist on Linux |
| A killed service | on Linux the kernel drops a process's effects when its device is closed (`input_ff_flush`): no stuck force expected (the Windows lease, `ffbLeaseFor`, is not needed there) |

## Step 0: preconditions (check, don't assume)

1. The Deck has `main`'s build: `deck-setup.sh` container, then `deck-build.sh`; tests pass there; programs
   start on SteamOS. Note the commit.
2. `uname -r` 6.15 or later; `ldd --version` glibc 2.39 or later; SteamOS version.
3. `install-udev-rules.sh` run again (the TH8A's and TSS's ids came with B3); `/dev/uhid` group `wheelbri`; `id` lists
   `wheelbri`.
4. `lsusb`: the R3 and pedals; the rig through the powered hub.
5. App (Desktop Mode): the Rig tab has the rig; Logs tab Level debug; logs in `~/.local/state/wheelbri/`.
6. Space: `df -h` on the games' drive; whether DiRT Rally 2.0 or GRID (2019) fits (needed for step 4 only).

Stop here if a check fails; fix or record it first.

## Step 1: the virtual devices, no game

1. Target TMX, the TH8A's gears and the TSS's lever mapped (from the Rig, as on Windows). Start in Mode Virtual
   from the app, or a launch option with any game.
2. `ls -l /dev/hidraw*` and `sudo dmesg | tail -30`: three new HID devices, 044F:B67F "Thrustmaster TMX Racing
   Wheel", 044F:B660 "T500 RS Gear Shift", 044F:B695 "TSS Handbrake"; no errors.
3. The service log: `wheelbri-uhid` started with `--accessories TH8A,TSS`; `PROTON_ENABLE_HIDRAW` lists all three
   ids (`wheelbri.sh`'s log line).
4. Unmap the TSS, Start again: only the TMX and the TH8A appear.
5. Target RGT, Start: one device, 044F:B653.

## Step 2: RGT in Race Driver: GRID (from `rgt-test-plan.md` step 7)

GRID starts in its prefix (`oalinst.exe` run there once, `linux-test-plan.md` step 5); VSync on.

1. Mode Virtual, AXES 5 / Clutch, GRID's RGT friction set in the game folder's `forcefeedback/devicesetup.xml`
   (Games tab, Game file: **Add**; the file is under `steamapps/common/Grid`, not the prefix). Also **Add** the RGT's
   replay controls (preset 5): flashback and jump-in from the wheel's buttons in a race. The Force button switches
   the centring spring off and on, and its state is kept at the next Start. Launch option: `/home/deck/wheelbri/wheelbri.sh --target tm_rgt %command%`.
   - Log: `PROTON_ENABLE_HIDRAW=0x044F/0xB653`; the virtual RGT made; the rig hidden.
   - GRID: the RGT by name, its preset; steering (270), throttle, brake, clutch; buttons as on Windows.
   - FFB: felt, no lock-to-lock swing; the ffb log's levels change.
2. AXES 5 / Levers: the levers as second brake and throttle (the right lever is a Dial on Linux: GRID still reads it).
3. Mode Shim: `wheelbri.sh --target tm_rgt --shim %command%` (32-bit shim), put in before and taken out after;
   5 / Clutch: inputs and FFB as in point 1; no `-2147483648` in the shim log.

## Step 3: TMX in ACC (Mode Virtual)

1. Launch option: `/home/deck/wheelbri/wheelbri.sh --target tm_tmx %command%`.
2. ACC: its TMX preset; steering 900 (450 each side), direction, full lock; throttle, brake, clutch full range, not
   inverted; buttons and hat as on Windows (`target-tmx.md`: 4 LB, 6 LSB, 11 RSB, 12 RB).
3. A short drive: FFB felt; telemetry: the effects ACC plays (Windows: constant and damper) reach the wheel.
4. PEDAL MODE Swapped while running (used at once): throttle and clutch swap in ACC; back to Normal. A launch-option
   run on a copy of the config (`--log-level`, or the Logs tab Level not warn) cannot take it while running: start with
   `wheelbri.sh --virtual --target tm_tmx --tmx-pedals swapped %command%` instead, then without `--tmx-pedals`.
5. The Xbox button mapped (its own group): pressed in a menu, ACC sees it; never pressed by itself.

## Step 4: TMX with the TH8A and TSS in DiRT Rally 2.0 or GRID (2019) (B3 in a game)

Only if one fits on the Deck (step 0.6); else record "no space" and the step 1 result stands for B3.

1. Launch option as in step 3, the TH8A and TSS mapped.
2. The game lists the TMX, the shifter and the handbrake with their presets (`tm_tmx`, `tm_shifter`, `tm_tss_hb`),
   nothing set by hand, as on Windows.
3. A stage or lap: gears 1-7 and R, the clutch (manual with clutch: the car stalls on a bad start), the TSS lever
   (the HBP), FFB.

## Step 5: TMX in Mode Shim (optional)

NFS Heat is the TMX game that takes the shim on Windows (`tmx-test-plan.md` step 6); on Linux it is not installed and
NFS games on Linux are untried (`games.md`). Only if installed: `wheelbri.sh --target tm_tmx --shim %command%`,
step 3 points 2 and 3.

## Step 6: Game Mode and robustness (both Targets)

1. Game Mode, the launch option only: WheelBri starts with the game and stops with it; Deck controls still work in
   menus. Once with the RGT (GRID), once with the TMX (ACC).
2. Quit the game: the rig unhidden, no force left, the virtual devices gone (`ls /dev/hidraw*`).
3. During a drive with force playing: `pkill -9 -f wheelbri-service`. The force stops at once (the kernel drops the
   effects); the virtual wheel stays centred with pedals released after 1.5 s (`InputFeed::kStaleMs`).

## Per-run checklist (every game x Target x Mode)

1. Game sees the wheel by name / its preset (the accessories too, where mapped).
2. Steering direction and rotation.
3. Throttle, brake, clutch full range, no inversion.
4. Buttons and hat per the Target's doc; no Xbox / Steam button pressed by itself.
5. FFB felt; the ffb log's levels change; telemetry asked = played.
6. Quit: rig back, no stuck force.
7. Logs kept: `~/.local/state/wheelbri/` (`wheelbri-service-*`, `telemetry-*`, `ffb-*`, the shim's under Mode Shim).

## Results

Step 0:

| Check | Result | Pass |
|---|---|---|
| 1-6 | as `linux-test-plan.md` S0 (`f04892d`, SteamOS 3.9.5, kernel 7.2.7, udev rules with the 044F ids, 95 GB free: DiRT Rally 2.0 does not fit) | yes |

| # | Step | Target | Game | Mode | Inputs | Buttons | FFB | Notes |
|---|---|---|---|---|---|---|---|---|
| 1 | 1.5 | RGT | none | Virtual (app Start) | | | | yes: one device, 0006:044F:B653 "RGT Force Feedback Pro" (hidraw13, kernel: hid-generic, no errors); pipeline R3 -> RGT; 5 axes with clutch; Force button off at Start; `wheelbri-uhid` at debug from the app's Level. One "kernel dropped input events" warning at Start (state read again). `wheelbri-uhid`'s status line said "the G920" for every Target: fixed (names the Target) |
| 2 | 2.1 | RGT | Race Driver: GRID | Virtual, 5 / Clutch | yes: steering 270 lock to lock, throttle, brake (telemetry `out_*` 0..65535); clutch not used (the RGT has no shifter; `out_clutch` stayed released) | yes, as on Windows; replay controls: flashback, X jumps in, back and forward (user) | yes (user): constant only, 11165 packets, 0 failed. Force button: spring on / off three times (service log) | Game file: both sets in (`devicesetup.xml` RGT `baseFriction` 0.0; preset 5 with the RGT's replay lines; `.before-wheelbri` copies next to them). Launch option with `--log-level debug`: the service ran on `wheelbri-tm_rgt-run.ini`, 75 debug lines. Game profile `grid` is the G25's: not used for the RGT (as meant). Quit clean (wheelbri.sh log: RGT removed, service stopped at 14:09:54) |
| 3 | 2.2 | RGT | Race Driver: GRID | Virtual, 5 / Levers | yes: left lever (rig HBP, axis 7) as the second brake, Slider 0 0..65535; right lever (rig clutch pedal, axis 6) as the second throttle, Slider 1 0..65535 (telemetry); steering | | yes; Force button spring on / off three times (service log); 6836 packets, 0 failed | The R3's 270-degree hard stop did not hold while the centring spring was on (telemetry: the wheel at the axis' end 5.6% of rows, run 2.1: 0.5%); with nothing running it stops. The user has seen this before with the spring: not an issue (user, 2026-12-21). WheelBri never sets the wheel's lock. Game ended with code 130 |
| 4 | 2.3 | RGT | Race Driver: GRID | Shim (32-bit), 5 / Clutch | yes: the RGT by name; steering, throttle (`out_*` 0..65535), brake (max 0.97 pressed) | yes, replay controls too (user) | yes (user); 11076 packets, 0 failed; Force button spring on / off (service log) | Shim put in and taken out (wheelbri.sh log); shim log at debug (from the service), no `-2147483648`; one warning: Wine's dinput8 has no `GetdfDIJoystick` (GRID does not call it). Watchdog stops in menus (1.4% of rows). Quit from the game's menu: code 0 |
| 5 | 6.1, 6.2 | RGT | Race Driver: GRID | Game Mode, Virtual, 5 / Clutch | yes: steering, throttle, brake full range (`out_*` 0..65535), clutch released | yes: Deck controls in the game's menus (user) | constant only, 18148 packets, 0 failed, 0 watchdog stops; Force button spring on / off (service log); felt: user to confirm | Launch option only: service, virtual RGT, rig hidden, game, then on quit (code 0) RGT removed and service stopped in the same second (wheelbri.sh log, 14:50:29-14:55:42); all effects stopped; `/dev/hidraw*` back to hidraw0-12. Service log: no warnings or errors. The Deck's `wheelbri-uhid` is from 13:59, before the status-line fix: still says "the G920". 6.3 (`pkill -9` at 16:36:23, throttle held down): the force stopped at once, no force left on the wheel (user); `wheelbri-uhid` went neutral 1.5 s later (its log, 16:36:24.947), but GRID kept the throttle full: `neutralReport()` left the levers at 0, and the RGT's Slider 1 (the right lever, GRID's second throttle) read held down. Fixed (the levers at rest); 6.3 run again on the new build: after the kill GRID let go of the throttle, nothing stuck (user). Later run (16:12): Continue pressed on the Deck's A at the title screen: GRID took Steam's pad, ignored the wheel and the keyboard (it asked no force, level 0); pressed on the keyboard, the wheel works (user). The game's choice, in `games.md` |
| 6 | 3.1-3.3, 3.5 | TMX + TH8A + TSS | ACC | Virtual | yes: ACC's TMX preset, ACC lists the TMX, "T500 RS Gear Shift" and "TSS Handbrake"; throttle, brake, clutch 0..65535 (telemetry); steering 0..1 linear as the G923's (same raw, same `out_steer`), the left lock not reached in this run (`out_steer` min 14672) | yes: every TMX button 1-12 pressed and reaching the game as its own button (telemetry `out_buttons` bits 0-11), which are exactly the buttons the preset binds (`controls.json`: 0-11; gears, lights, wiper, radio, MFD, pause, pit limiter, camera, TC); hat 8 ways. Xbox (rig MENU, 37) reaches the game as button 13 (`out_buttons` 0x1000); the preset binds nothing to it: no action (user) | yes, close to the G923 (user); 57072 packets, 0 failed, watchdog 0%; constant and damper as the G923 | Code of `6b38396`, launch option `wheelbri.sh --virtual --target tm_tmx --log-level debug %command%`; quit clean (wheelbri.sh: game ended 16:33:22 code 0, TMX removed, service stopped). Steering felt about twice as quick on the G923 as on the TMX (user): the G923 run had the R3 at 270 (`my-g923.ini` `target_rotation_deg = 270`), this one at 900 (service logs, "rotation ... set on the wheel too"); WheelBri's steering output is the same for both. Braking felt better than with the G923 (user): the brake reaches the game the same in both runs (same raw, same `out_brake`, linear), so it is ACC's preset or the quick steering. 3.4 (PEDAL MODE while running) not done: a launch-option run with `--log-level` runs on a copy of the config, so the app's changes wait for the next start; `wheelbri.sh --pedals swapped` now sets it at start |
| 7 | 3.1-3.3 again, 3.4 at start | TMX + TH8A + TSS | ACC | Virtual | yes: R3 and ACC's Steer Lock both 900: steering like the G923's at 900 (user); trail braking as good (user). `--pedals swapped` (20:20-20:22, `wheelbri-tm_tmx-run.ini`; service log "the TMX's throttle and clutch swapped at Start"): the clutch pedal is the throttle, the throttle pedal the clutch (user) | as row 6 | yes, the same amount as the G923 (user); 27279 packets, 0 failed, 0 watchdog stops (swapped run) | Code of this branch. Plain run 19:27-19:31 on `my-tm_tmx.ini` itself (no copy). Quit clean both runs (code 0) |
| 8 | 3.4 | TMX + TH8A + TSS | ACC | Virtual (app Start, then the launch option) | yes: PEDAL MODE switched in the app while ACC ran: Swapped at 20:45:02, Normal at 20:45:26 (service log "swapped now", "as they are now"); throttle and clutch swapped in the game at once (user) | | | Code of this branch. The app's Start on `my-tm_tmx.ini`; `wheelbri.sh %command%` used that session ("a WheelBri session is already running: using it") and hid the R3 from ACC (0x346E/0x0005): ACC listed only the TMX |
| 9 | 6.1, 6.2 | TMX + TH8A + TSS | ACC | Game Mode, Virtual | yes: 900 degrees, steering feels right (user); steering, throttle, brake, clutch full range (telemetry `out_*`) | yes, all checked (user); telemetry: buttons 1-12, Xbox (13) and the hat reach the game | yes, with details (user); constant and damper, 90403 packets, 0 failed, 0 watchdog stops, nothing capped | Launch option only, on `my-tm_tmx.ini` itself: service, virtual TMX with TH8A and TSS, R3 hidden, game (20:35:16-20:42:01). Quit (code 0): the three devices removed, service stopped, `/dev/hidraw*` back to hidraw0-12. No warnings or errors in the service and `wheelbri-uhid` logs. SteamOS kernel 7.2.15 |
| 10 | 4 | TMX + TH8A + TSS | DiRT Rally 2.0 | Virtual | yes: every axis and the TSS lever checked in the game's controls (user); throttle, brake, clutch, handbrake 0..65535 (telemetry); no problem reported | yes, checked in the game's controls (user); TH8A on a stage: R and gears 1-6 (user). Gear 7 seen in the game's controls (user), not driven: the car has 6 | constant and friction, 3871 updates, 0 failed; fine, comparable to the other Targets (user) | Launch option only (`--target tm_tmx --mode virtual --log-level debug`), 20:01:41-20:04:47. Quit clean (code 0), virtual devices removed; no warnings in the service log |

## Done when

Every step has a row or a recorded blocker; README Status (the RGT's and TMX's Linux lines), `games.md` (GRID,
ACC and the others tried on Linux), `target-rgt.md` and `target-tmx.md` Known changed to match; `rgt-test-plan.md`
step 7 and `tmx-test-plan.md` B3 and step 7 marked done with a pointer here.
