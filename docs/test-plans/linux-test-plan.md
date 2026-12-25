# Linux test plan (plan, 2026-11-07; sweep 2 added 2026-12-21)

Status: **sweep 1 done (2026-11-07, build 1.0.1): rows 1-12 below. Sweep 2 done
([Sweep 2](#sweep-2-every-target-one-session-2026-12-21)): S0, S1.1 (G920), S1.2 (G923, rows 14-15), S1.3 (G27, row 16), S1.4 (TMX:
`linux-thrustmaster-test-plan.md` rows 6-8, PEDAL MODE live too) done. Row 16's "steering 60-70%" was the
car's lock (540, full at 270 deg each side), not WheelBri. S1.5 (live editing, row 17), S1.6 (anti-dead zone, row 18), S2.1, S2.2 (Remove skipped: user, 2026-12-23), S2.3-S2.5 (rows 19-22) done; S2.6 dropped (GRID has no G27 preset); S2.7 and S4.1 done (`linux-thrustmaster-test-plan.md` rows 2-5, 9). S3 dropped: NFS 2015 does not use the G923 (row 23). S4.2 done (row 24). S5 done (rows 25-29; reverse is button 12 on the G920 and G923 since row 26; the TMX: `linux-thrustmaster-test-plan.md` row 10). Gears 5 and 6 on the G920 and G923: rows 30-31. Sweep 2 has no steps left.** Every R3 rotation in the user's mappings is
the Target's (900; the RGT 270). Not done: NFS Heat, Unbound, Payback (not installed).

Rig: Moza R3 base and pedals with the clutch add-on (VID/PID 0x346E/0x0005 for the base); since sweep 1 also the Moza
HGP shifter (346e:001e) and HBP handbrake (346e:001f), each through the base or over its own USB.

## Status per Target on Linux (2026-12-21)

From the Results below, `linux-thrustmaster-test-plan.md` and CHANGELOG (1.0.2 to Unreleased). Proven = a row below.

| Target | Proven on the Deck | Not tried on Linux |
|---|---|---|
| G920 | ACC Virtual, Xbox button; NFS 2015 Virtual and Shim; DiRT Rally 2.0 Virtual, H-pattern from the HGP (R, 1-6); Game Mode; crash | Live editing |
| G923 | ACC Virtual, Xbox button; DiRT Rally 2.0 Virtual, H-pattern from the HGP (R, 1-6); Game Mode | Mode Shim (TrueForce: Windows only) |
| G25 | ACC Virtual (both Orders); GRID Virtual and Shim, centring spring, replay controls (Game file), H-pattern from the HGP, Sequential mode, handbrake; DiRT Rally 2.0 Virtual, H-pattern (R, 1-6), handbrake; Game Mode; kill | |
| G27 | ACC Virtual (Order Native); DiRT Rally 2.0 Virtual (Order Logitech), H-pattern from the HGP (R, 1-6), handbrake | Mode Shim |
| RGT | GRID Virtual and Shim, both PEDAL SETs, Game file; Game Mode; kill | ACC (the RGT has no ACC preset) |
| TMX + TH8A + TSS | ACC Virtual, Xbox button, PEDAL MODE at start (`--pedals`) and while running; DiRT Rally 2.0 Virtual, TH8A (R, 1-6; 7 in the game's controls) and TSS lever; Game Mode | Mode Shim |

Added since sweep 1 (1.0.1), never run on Linux, every Target:

| Feature | Since | Linux note |
|---|---|---|
| Rig up to 128 buttons; HGP gears on the R3's buttons 112-119 | 1.0.4 | the Deck's kernel 7.2.7 gives the R3 128 buttons: through the base the gears reach WheelBri as on Windows (S0.3) |
| Handbrake (HBP) | rig, 2026-12-04 | through the base: R3 axis 7, on Linux too (S0.3) |
| Rig of 16 devices; every rig device hidden | Unreleased | `wheelbri.sh` hides every `id` of the active rig |
| Anti-dead zone, Combined pedals | 1.0.3 | Mode Virtual: `--virtual-wheel-outside` |
| Game file (GRID replay controls, RGT friction) | 1.0.5 | the file is in the game's folder (`steamapps/common/Grid`), not the prefix |
| Centring spring played as a force (not a spring effect) | Unreleased | changed after the GRID rows 6, 7, 12 |
| Live editing while a game runs | Unreleased | the launch option starts the service without a window (`--ui` adds it); the run uses the app's own mapping file; a setting the launch option gives wins for the run |
| Xbox button (G920, G923, TMX) | Unreleased | |
| G25 sequential mode | Unreleased | |
| One log file set per Start | 1.0.3 | |

## What was known before sweep 1 (from the docs)

| What | State |
|---|---|
| ACC, Mode Virtual, Proton | works on this Steam Deck, Target G25 (2026-10-25); other Targets not tried |
| Steam Deck | ACC with a virtual G25 only |
| DiRT Rally 2.0 on Linux | never tried |
| NFS 2015, Heat, Unbound on Linux | never tried |
| NFS Payback on Linux | not expected to work (Proton has no Logitech DLL) |
| Race Driver: GRID on Linux | never tried |
| Mode Shim on Linux (`--shim`) | never tried in a game |
| G27, G923 on Linux | never tried (G25 in ACC only) |

## Step 0: preconditions (check, don't assume)

1. Which machine ACC was tested on (desktop Linux or the Deck): note distro and kernel.
2. On the Deck, Desktop Mode, Konsole:
   - `uname -r`: R3 force feedback needs Linux 6.15 or later (`hid-universal-pidff`). If older, FFB tests are
     blocked: record it and test only inputs.
   - `ldd --version`: the bundle needs glibc 2.39 or newer.
   - SteamOS version (Settings > System).
3. Hardware: the R3 and pedals reach the Deck through a powered USB-C hub or dock; both show in `lsusb`.
4. Install: unpack the 1.0.1 bundle, `install-udev-rules.sh`, log out and in; `id` shows group `wheelbri`;
   `/dev/uhid` is group `wheelbri`.

Stop here if any check fails; fix or record before step 1.

Step 0 results (2026-11-07, Steam Deck):

| Check | Result | Pass |
|---|---|---|
| SteamOS | 3.8.28, build 20260922.1 | - |
| Kernel | 6.18.50-valve2-1-neptune-618 (>= 6.15) | yes |
| glibc | 2.41 (>= 2.39) | yes |
| lsusb | Moza R3 racing wheel and pedals seen | yes |
| Groups before install | deck steamos-log-submitter wheel (no `wheelbri` yet) | expected |
| `deck-setup.sh` | container glibc 2.44, SteamOS 2.41: pin to the archive did not take | fixed on `main` (1828969, 1f8201f): container glibc 2.41 |
| Install | local build 1.0.1 (28c34f9) via `deck-build.sh`, not the bundle: tests pass, programs load on SteamOS | yes |
| udev rules | `install-udev-rules.sh` rerun: rules in place, `/dev/uhid` root:wheelbri 0660, `id` lists `wheelbri` | yes |
| Earlier Deck runs | logs of 2026-10-25: Mode Virtual, virtual G25 over uhid, 4 game runs; the game was ACC (user) | yes |
| ACC result machine | this Steam Deck (user) | - |
| `--list` | `346e:0005 Gudsen R3 Racing Wheel and Pedals` | yes |

## Step 1: smoke test (Desktop Mode)

1. `~/wheelbri/bin/wheelbri --target g920 --mode virtual` opens; Rig tab finds base and pedals; name the core controls.
2. Mapping tab: check axes (Linux numbers them differently from Windows); save.
3. `wheelbri-service --list` and `--print`: values move with the wheel and pedals.
4. `wheelbri-service --ffb-test`: the gentle sequence is felt on the R3.
5. Start, then `--unhide` after a forced kill (`kill -9` the service): the rig comes back.
   On Linux `--unhide` does nothing (`HideFilter::clear()` is empty there): the rig is hidden only from the game
   `wheelbri.sh` starts. So on Linux: during a game started by `wheelbri.sh`, `pkill -9 -f wheelbri-service`; no force
   is stuck, and the virtual wheel (wheelbri-uhid, a process of its own) stays with a centred wheel and released
   pedals after 1.5 s (`InputFeed::kStaleMs`) until the game ends.

Step 1 results:

| Item | Result | Pass |
|---|---|---|
| 1 App, Rig tab | opens; Rig `My rig`: R3 base and pedals, steering axis 0, throttle 2, brake 5, clutch 6 (none inverted), A/B/X/Y, D-pad, paddles 12/13 | yes |
| 2 Mapping tab | the six saved configs (G25, G27 each in both orders; G920; G923) map every button as the Target docs say; pedals and paddles from the Rig; buttons and pedals live in item 3 | yes |
| 3 `--list` / `--print` | `--list` finds the R3; `--print`: buttons and pedals move as they should; steering -1 at full left, 0 at centre, +1 at full right (user) | yes |
| 4 `--ffb-test` | spring, push left, push right, damper all felt on the R3; left is left (no `invert`) | yes |
| 5 Forced kill | service killed during ACC: force stopped at once; the G25 stays in the game and takes no input (as designed) | yes |

## Step 2: ACC on the Deck, all four Targets (Mode Virtual)

Re-proves the known-good game on new hardware first.

- Desktop Mode, terminal: `wheelbri.sh --target <t>` with `%command%` in ACC's launch options.
- Order: G920, G923, G25 (Order Native), G27 (Order Native).
- Then once in **Game Mode** with the launch option only (G920; run with G923): WheelBri starts with the game and
  stops after.

## Step 3: DiRT Rally 2.0, all four Targets (Mode Virtual)

Postponed (2026-11-07): the game needs 103 GB, the Deck has 75 GB free.

- G920, G923, G25, G27 (Order Logitech; G25 handbrake "Button 7" is R Wheel).
- Note: the game must run under Proton first (check before mapping).

## Step 4: NFS games (Target G920, Mode Virtual)

- First check each game launches under Proton at all (account login, launcher). Record blockers, don't debug them.
- NFS 2015 (built-in profile swaps pedals), NFS Heat, NFS Unbound (Games tab Save to file: check the Linux path of
  `PROFILEOPTIONS`).
- NFS Payback: one short run only, to confirm the expected failure and its log line.

## Step 5: Race Driver: GRID (Target G25)

Deck (2026-11-07): GRID did not start, with or without WheelBri: `OpenAL32.dll` missing (Proton log). Steam's
first-run step (`OpenAL\oalinst.exe`) had not run in the prefix. Fix: run it there by hand:
`STEAM_COMPAT_DATA_PATH=~/.local/share/Steam/steamapps/compatdata/12750 STEAM_COMPAT_CLIENT_INSTALL_PATH=~/.local/share/Steam
~/.local/share/Steam/steamapps/common/"Proton 11.0"/proton run ~/.local/share/Steam/steamapps/common/Grid/openal/oalinst.exe /s`.

- Mode Virtual, Order Logitech; Centring spring set; VSync on.
- Mode Shim: `wheelbri.sh --target g25 --shim %command%` (32-bit shim). With GridMTFix/other `dinput8.dll` present:
  check it is chained and given back after.

## Step 6: Mode Shim on Linux, other games

- NFS 2015, Heat, Unbound with `--shim` (G920). Check the shim is put in before and taken out after; `--keep-shim`
  leaves it.

## Step 7: Game Mode behaviour

- Launch option start and stop in Game Mode for each game that passed.
- Game crash or quit: rig unhidden, forces stopped.
- Steam's own pad is never hidden; Deck controls still work in menus.

## Per-run checklist (every game x Target x Mode)

1. Game sees the Logitech wheel by name / preset.
2. Steering direction and rotation match the wheel.
3. Throttle, brake, clutch full range, no inversion.
4. Core buttons: D-pad, A/B/X/Y, paddles; button order right for the Target.
5. Force feedback felt; Live tab shows asked (blue) and played (green).
6. Stop or quit: rig back, no stuck force.
7. Logs: Logs tab Level debug, or `--log-level debug` in the launch option without the app; keep
   `~/.local/state/wheelbri/` files of the run.

## Results

| # | Machine | Game | Target | Mode | Inputs | Buttons | FFB | Stop clean | Notes |
|---|---|---|---|---|---|---|---|---|---|
| 1 | Deck | ACC | G25 (both Orders) | Virtual | yes (clutch after the fix) | | yes, felt like on Windows (user); the logged menu run asked only 0 | yes, after the launch fix (wheelbri.sh log: runs 13:04 to 13:21 removed the G25 and stopped the service as the game ended) | ACC binds the clutch to axis 7 (Slider 1) and shows the combined pedals there (rests half, throttle up, brake down); the clutch pedal binds to nothing. WheelBri sends it (telemetry: `out_clutch` 0..65535). Proton log: ACC reads the virtual G25 over hidraw and dinput maps Slider 0 and 1 right, but reads each axis by usage (`HidP_GetUsageValue`), so both Sliders read the first. Fixed: for Proton the clutch is Usage Dial (`protonReportDescriptor`); retested with Order Native: clutch works. Launch stalled at times until Stop, then the game started with no G25: Steam's overlay `LD_PRELOAD` in wheelbri.sh's own commands, and Stop killed the service and wheelbri-uhid (Steam counted them as the game's). Fixed in wheelbri.sh (preload for the game only; no game without service and wheel); retested: starts at once, stops at once |
| 2 | Deck | ACC | G920 | Virtual | yes (wheel, throttle, brake, clutch) | yes (menus: A enters, B back; as on Windows) | yes, as on Windows (user) | yes (quits fast) | |
| 3 | Deck | ACC | G923 | Virtual | yes (wheel and pedals; driven a lot, user) | yes | yes (user) | yes (wheelbri.sh log: virtual wheel removed and service stopped as the game ended) | |
| 4 | Deck | ACC | G27 (Order Native) | Virtual | yes (pedals as expected, clutch included; a lap driven) | yes | yes, centring and vibrations as on Windows (user) | yes (wheelbri.sh log: virtual wheel removed and service stopped as the game ended) | |
| 5 | Deck, Game Mode | ACC | G923 | Virtual | works, steering included (user) | works (user) | works (user) | yes (`pgrep -a wheelbri` empty after quitting, exit code 1) | Launch option only, started from Game Mode: WheelBri started with the game and the G923 worked (user) |
| 6 | Deck | Race Driver: GRID | G25 (Order Logitech) | Virtual | yes (wheel, pedals; as on Windows, user) | yes (user) | yes once VSync was on in the game's graphics options (user); before it the game sent only none or a full left push, played as none | yes (`pgrep -a wheelbri` empty, service and virtual G25 gone at quit) | Needed OpenAL in the prefix first (above). Centring spring left at 0 |
| 7 | Deck | Race Driver: GRID | G25 (Order Logitech) | Shim (32-bit) | yes, as in row 6 (user) | yes (user) | yes, feels as in Mode Virtual (user); 22481 forces from the game, 0 failed to the wheel | yes (`dinput8.dll` and `wheelbri-shim.ini` taken out of the game folder, `pgrep -a wheelbri` empty) | No other `dinput8.dll` in the folder, so chaining not tried |
| 8 | Deck | NFS 2015 | G920 | Virtual | yes: steering, and pedals right after the fix (user) | yes (user) | yes (user) | yes (`pgrep -a wheelbri` empty) | Starts and reaches the menu under Proton. Pedals first swapped (clutch drove throttle, throttle the brake): wheelbri.sh started the service without `--virtual-wheel`, so the built-in profile was left to a shim that Mode Virtual does not have. Fixed: wheelbri.sh passes `--virtual-wheel-outside` |
| 9 | Deck | NFS 2015 | G920 | Shim (64-bit) | yes, with wheelbri.sh's keyboard hiding and no env (user) | yes (user) | yes (user) | yes (shim taken out, `pgrep -a wheelbri` empty) | No input at first: the game takes the first controller that is not an Xbox pad, and Wine listed the Keychron K8's "System Control" part (3434:0d80, a joystick to udev) before the R3, so the game polled the keyboard (shim log). With `SDL_GAMECONTROLLER_IGNORE_DEVICES=0x3434/0x0D80` the wheel works. Fixed: wheelbri.sh hides keyboards and mice with a joystick part in both Modes. Also fixed: the shim found no Linux folders under Proton 11 (`WINE_HOST_*`), so its log went into the prefix at warn |
| 10 | Deck | NFS 2015, crash | G920 | Shim (64-bit) | | | forces stopped 0.43 s after the kill (watchdog, "no word from the game for 500 ms"); wheel went slack at once, no force left (user) | yes: game killed (`kill -9`) while driving with force on; 4 s later wheelbri.sh saw it end, stopped the service, took the shim out; the R3 lists again (`--list`) | Step 7 crash item |
| 11 | Deck, Game Mode | NFS 2015 | G920 | Shim (64-bit) | yes (user) | yes; Deck controls work through the menus (user) | yes (user) | yes: quit, and once Steam's Exit game (wheelbri.sh: game ended 130, service stopped, shim taken out) | Launch option only |
| 12 | Deck, Game Mode | Race Driver: GRID | G25 | Virtual | yes: wheel and pedals, once the game's controls were switched from the secondary controller to the primary, where the wheel is listed (user) | yes; Deck controls work (user) | yes (user) | yes (virtual G25 removed, service stopped) | First runs: no wheel input though telemetry run 48 showed steering sent (`out_steer` 20556..47145) and 82 force packets from the game: the game's controls were on the other controller (set up or picked earlier, user), not a WheelBri fault. A retry at 18:20 did not count: the R3 had dropped at 18:09:48 and not come back (kernel log) |
| 13 | Deck | ACC | G920 | Virtual | yes: steering lock to lock (R3 at 270 deg in Moza's app), throttle, brake; clutch 0 to max in the game's settings (telemetry: every `out_*` 0..65535) | yes: D-pad, A/B/X/Y, paddles (user). Xbox (rig MENU, button 37) reaches the game as the G920's button 11 (telemetry raw bit 37 -> `out_buttons` 0x400, 24 rows); ACC does nothing with it | yes, as before (user); 116354 packets, 0 failed; constant and damper | yes (wheelbri.sh log: game ended 13:13:56, virtual G920 removed, service stopped) | S1.1, 1.0.5 `f04892d`. Launch option `wheelbri.sh --virtual --target g920 %command%`. The service log stays empty: a launch-option run logs at the config's level (warn), not the Logs tab's |
| 14 | Deck | ACC | G923 | Virtual | yes: ACC's G923 preset; steering lock to lock (R3 at 270: `my-g923.ini` `target_rotation_deg = 270`, service log "rotation 270 deg, set on the wheel too"; ACC's G923 entry assumes 900, so the steering was about 3x quick), throttle, brake; clutch sent but unused in ACC (telemetry: every `out_*` 0..65535) | yes: D-pad, A/B/X/Y, paddles (user). Xbox (rig MENU, button 37) reaches the game as the G923's button 11 (telemetry raw bit 37 -> `out_buttons` 0x400, 68 rows); ACC does nothing with it, in menus or driving | yes (user); 161941 packets, 0 failed, watchdog 0%; constant and damper | yes (wheelbri.sh log: game ended 16:22:36 code 0, virtual G923 removed, service stopped) | S1.2, code of `6b38396`. Launch option `wheelbri.sh --virtual --target g923 --log-level debug %command%`; service log at debug, no warnings or errors |
| 15 | Deck | ACC | G923 | Virtual | yes: steering now at 900 (`my-g923.ini` back to 900; service log "rotation 900 deg, set on the wheel too"); feels right, like the RGT in GRID (user): the quick steering of row 14 was the 270 | as row 14 | yes (user) | yes (wheelbri.sh log: game ended 19:26:18 code 0) | S1.2 again, code of this branch: the run on `my-g923.ini` itself (`--log-level` to the service, no copy). Closed: the G923 steering issue |
| 16 | Deck | ACC | G27 (Order Native) | Virtual | steering lock to lock 900 deg, direction right (user); throttle, brake 0 to max and back (user); clutch 0 to max and back (user; telemetry 0..65535); not needed driving: GT3 paddles shift without it. Steering felt 60-70% of the wheel's (user): ACC's steering bar is full at 270 deg each side, the Huracan's lock (540); turned 1:1, the R3's last 180 deg each side do nothing. On Windows ACC sets a Logitech wheel to the car's lock through Logitech's software; no range command reached the virtual G27 (uhid log: PID reports only). WheelBri's side is 1:1: service log "rotation 900 deg, set on the wheel too", `out_steer` 0..59647 for raw -1.000..+0.820 (G27 range 0..65535). ACC's `controls.json` for the G27: steerLock 900, steerLinearity 1, steerScale 1. Car: ACC's default (Lamborghini Huracan, user). Not a WheelBri fault. Not tried: Mapping tab rotation and ACC's Steer Lock both 540, for a stop at the car's lock | yes: ACC's G27 preset with Order Native, no rebinding; D-pad, paddles; the rig's A/B/X/Y act as the G27's rim buttons (user) | yes, good (user); 56896 packets, 0 failed, watchdog 0%; constant and damper | yes (wheelbri.sh log: game ended 09:48:41 code 0, virtual G27 removed, service stopped) | S1.3, 1.0.5 in `~/wheelbri` (has `--log-level`). Launch option `wheelbri.sh --virtual --target g27 --order native --log-level debug %command%`; runs on a copy of `my-g27.ini` (900 deg) with order native. `my-g27-native.ini` is at 270 but not used by the launch option |
| 17 | Deck | ACC | G920 | Virtual (app Start, then `wheelbri.sh --log-level debug %command%`) | live changes from the Mapping tab, each taken by the running session within 0.25 s of the save (service log "mapping: changed ...: in use now"): Combined pedals on at 15:25:43 (telemetry: `out_brake` rests at 32767, `out_throttle` 0..65534 carries both), off at 15:26:23 (both 0..65535 again). In ACC while on: the throttle bar at half at rest and the car did not move; full throttle barely moved it (user): the G920 preset reads the pedals apart, so at rest both throttle and brake sat half pressed, as on a real G920 in combined mode; expected, combined is for old games only; rotation 900 -> 540 at 15:26:24 (service log "the virtual wheel reports 540 deg now"); steering stays 1:1 (out/raw 1.0 before and after): the rotation is what the virtual wheel reports, the R3 stayed at 900 and ACC's lock is its preset's | G920 button 8 moved from rig 22 to rig 20 at 15:25:20: rig 20 pressed 58 rows before it (nothing sent), 38 rows after it, each sent as button 8 (`out_buttons` bit 7) | yes; 0 failed | game ended 15:27:31 code 0; the app's session left running, as it should. After the run `my-g920.ini` kept the button move and 540 (persistence; both to put back) | wheelbri.sh used the app's session ("a WheelBri session is already running: using it") and hid the R3. The mapper's "set on the wheel too" was wrong (WheelBri never sets the wheel's lock): the message now says to set the wheel's own software to it |
| 18 | Deck | (none) | G920 | Virtual (app Start) | anti-dead zone 20% while running (service log 15:34:56): the game got it (wheel 4.6% left -> `out_steer` 24965, 23.7%), but the Live tab showed the wheel as mapped. Fixed: the Live tab shows what the game gets on every Target (`Pipeline::publishedState`). Retest on that build (16:11, 20% then 5%): the Shadow view shows the jump off centre (user) | | | | S1.6 |
| 19 | Deck | Race Driver: GRID | G25 (Order Logitech) | Virtual (app Start, then `wheelbri.sh --log-level debug %command%`) | yes: steering lock to lock (`out_steer` 0..65535), throttle, brake (user) | yes: menus up, down, in, out (user) | yes, VSync on: the game's centring and the centring spring 50% both felt (user); service log "centring spring 50% ... on top of the game's forces, through the limiter", switched 0% and back live (16:20:28, 16:20:40); 8902 packets, 0 failed, watchdog 0% | yes (game ended 16:24:46 code 0; the app's session left running) | S2.1. Flashback: forward, back and pause worked from GRID's menu controls, X (jump in) and Y (exit) did not: the replay set was not added yet (GRID's own G25 preset has them on the keyboard only); row 20 |
| 20 | Deck | Race Driver: GRID | G25 (Order Logitech) | Virtual, Games tab **Add** | | yes: the flashback from the wheel: X jumps in, Y leaves, A pauses, D-pad rewinds and fast-forwards, paddles change camera (user); telemetry: G25 17 (X) and 16 (Y) sent | yes, 8754 packets, 0 failed (spring set to 0% at 16:28:11) | yes (game ended 16:32:30 code 0) | S2.2. Add at 16:27:51 on Linux: "put 12 lines into .../Grid/ActionMap/actionMapPreset1.xml (the original is kept as ...before-wheelbri)"; the file differs from the original by those 12 lines. Remove not tested: it does not test the emulator (user, 2026-12-23); the replay set stays in GRID's file |
| 21 | Deck | Race Driver: GRID | G25 (Order Logitech) | Virtual (app Start, then the launch option) | HGP through the base (rig 112-118): S2.3 H-pattern, gear by gear R to 6 (user), each reaching the game as the G25's Gear R, 1-6 (telemetry 20:00:47-20:04:18); GRID set to manual (user) | S2.4, app only: Mode switch at 20:00:45 "H-pattern now", saved (`shifter = h_pattern`); the next Start (20:08:44) came up H-pattern (kept over a Start); Mode switch again at 20:08:46: Sequential, saved; in the game: row 22. S2.5: HBP lever (rig axis 7) on R Wheel, GRID's handbrake button, as the Games tab's `grid.button_6_or = axis 7 > 100%`: the lever reached its end, R Wheel sent (106 rows) | yes, 24965 packets, 0 failed | yes (game ended 20:07:40 code 0) | Handbrake felt in the game: user to confirm. 100% fires only at the lever's very end; 30-50% is the usual point |
| 22 | Deck | Race Driver: GRID | G25 (Order Logitech), Sequential | Virtual (app Start, then the launch option) | | Sequential from Start (20:11:04): rig P (Shifter +) sent as Gear 1, rig N (Shifter -) as Gear 2, nothing else (telemetry 20:12:05-20:12:16); in GRID only 1st and 2nd (user): GRID's G25 preset (`actionMapPreset1.xml`) has Gear Up / Down on the paddles and reads Gear 1 / 2 as 1st / 2nd, as with a real G25 | | | S2.4: WheelBri as designed. Decided (user, 2026-12-23): Sequential stays as the real G25 (CLAUDE.md "Decided"); in GRID bind Gear Up / Down to the stick in the game (games.md) |
| 23 | Deck | NFS 2015 | G923 | Shim (64-bit), then Virtual | not used by the game (user: it lists only the Deck's pad and the keyboard) | | | yes (shim taken out, 20:26:05; virtual G923 removed, 20:29:18) | S3. Shim (20:25:52): EnumDevices offered the Deck's pad (28DE:11FF) and the G923 (046D:C26E); the game read the G923's capabilities once, then set up and polled only the pad. Virtual: the game opened the G923 and sent its start-up effects (spring, damper, constant, sine; 15 changes), never a force while driving; pedals never pressed. The game's wheel support (`Update/Patch/Data/Win32/globals.sb`) names the G920, G29, T300 and T150 and a generic wheel; no G923 (2020, after the game's 2016 wheel update). Not a WheelBri fault |
| 24 | Deck (SteamOS 3.9.10, kernel 7.2.15) | Race Driver: GRID, killed service | G25 (Order Logitech) | Virtual (launch option alone: `--target g25 --mode virtual --centring-spring 50 --log-level debug`) | yes until the kill; after it turning did nothing in the game (user) | yes until the kill; after it none worked (user) | the force stopped (user). Until then the game's constant force and the centring spring 50% (its own slot, 8202 updates), 0 failed. The wheel was near the centre at the kill (about 13 deg, throttle 35%), so the spring's own force was small at that moment | yes: `wheelbri-uhid` centred the wheel and released the pedals 1.5 s after the last state (12:24:21.9, 12:24:23.456); at quit (code 0) the virtual G25 removed, no WheelBri process left | S4.2: `pkill -9 -f wheelbri-service` while driving. First game run with the Target's options in the launch option |
| 25 | Deck | DiRT Rally 2.0 | G920 | Virtual (launch option alone: `--target g920 --mode virtual --log-level debug`) | the game runs and was driven; steering, pedals not reported (user) | gears 1-4 yes; 5, 6 not in this car (user; WheelBri sent both); **reverse no**: WheelBri sent button 19 (held 22 s, 14:28:48), the game's G920 and G923 (Xbox) presets read 12 | not reported | yes (code 0, virtual G920 removed) | S5.1. Changed after this run (2026-12-25, user): Gear R is button 12 on the G920 and G923. To repeat: R with the game's own preset, then a car with 5 or 6 gears, then the G923 |
| 26 | Deck | DiRT Rally 2.0 | G920 | Virtual (as row 25, reverse on button 12) | sent over the full range, all three pedals (telemetry); felt right (user) | **reverse yes** (user); gears 1-3 sent in this run (4: row 25) | 14957 updates, 0 failed; felt right (user) | yes (19:25:22, code 0, virtual G920 removed) | S5.1. R sent as button 12, 10.6 s in all |
| 27 | Deck | DiRT Rally 2.0 | G923 | Virtual (`--target g923 --mode virtual --log-level debug`) | sent over the full range, all three pedals (telemetry); felt right (user) | **reverse and gears 1-4 yes** (user); 5 sent for 1.5 s, not reported; 6 not tried | 17204 updates, 0 failed; felt right (user) | yes (19:31:33, code 0, virtual G923 removed) | S5.1. R sent as button 12, 9.7 s in all |
| 28 | Deck | DiRT Rally 2.0 | G25 (Order Logitech) | Virtual (`--target g25 --mode virtual --button-order logitech --log-level debug`) | sent: steering, throttle, brake, clutch over their range (telemetry); felt right (user) | yes: reverse, gears 1-6 (5 and 6 briefly), handbrake (user); sent on buttons 9-14, 15 and 7 | 5490 updates, 0 failed; felt right (user) | yes (19:46:41, code 0, virtual G25 removed) | S5.2 |
| 29 | Deck | DiRT Rally 2.0 | G27 (Order Logitech) | Virtual (as row 28, `--target g27`) | as row 28 | as row 28 | 6312 updates, 0 failed; felt right (user) | yes (19:50:19, code 0, virtual G27 removed) | S5.2 |
| 30 | Deck | DiRT Rally 2.0 | G920 | Virtual (as row 26) | as row 26 | yes: R and gears 1-6, in the game's input settings and on a stage (user); sent on buttons 12 and 13-18 (telemetry) | 2484 updates, 0 failed | yes (20:16:09, code 0, virtual G920 removed) | Gears 5 and 6, a car with 6 gears |
| 31 | Deck | DiRT Rally 2.0 | G923 | Virtual (as row 27) | as row 27 | yes: R and gears 1-6, in the game's input settings and on a stage (user); sent on buttons 12 and 13-18 (telemetry) | 3873 updates, 0 failed | yes (20:19:57, code 0, virtual G923 removed) | As row 30 |

## Sweep 2: every Target, one session (2026-12-21)

One pass on the Deck, grouped by game so each game is set up once. Every run: the per-run checklist above; results
as rows 13 on in Results (RGT and TMX rows in `linux-thrustmaster-test-plan.md`). Test only through the app's normal
flow: Rig and Mapping tabs in the app (Desktop Mode), the game from its launch option `wheelbri.sh`.

Order (decided 2026-12-21): the 270-degree Target first, with the R3 at 270 in Moza's app: the RGT
(`linux-thrustmaster-test-plan.md` steps 1.5, 2, 6 for the RGT). Then the R3 to 900 for the others (G25, G27,
G920, G923, TMX). Launch options carry `--log-level debug`.

### S0: build and rig (Desktop Mode)

1. `git pull` on `main`, `deck-setup.sh` container, `deck-build.sh`: tests pass; note the commit.
2. `uname -r`, `ldd --version`, SteamOS version; `install-udev-rules.sh` again (the TH8A and TSS ids are new).
3. HGP and HBP through the base: `wheelbri-service --list` (button count) and `--print` while shifting into each gear
   and pulling the handbrake. Record: do gears 1-7 and R show (buttons 112-119)? Which axis is the handbrake?
4. If the gears do not show: plug the HGP over its own USB (gears on buttons 5-11, R on 4); Rig tab: the HGP as its
   own device. Same for the HBP if its axis does not show (own USB: axis 2). Record which way each went.
5. Rig tab: name Reverse, Gear 1-7, Handbrake; save. Logs tab Level debug.

### S1: ACC (G920, G923, G27, TMX)

ACC has no H-pattern shifter (gears up / down only): the H-pattern gears are in S2 (G25, G27) and S5 (G920, G923).

1. G920 Virtual: the per-run checklist; the Xbox button mapped, pressed in a menu.
2. G923 Virtual: as point 1 (Xbox button too).
3. G27 Virtual, Order Native (ACC's presets read the wheel's own numbers): inputs, buttons.
4. TMX: `linux-thrustmaster-test-plan.md` steps 1 and 3 (Xbox button too).
5. Live editing (G920, game running, launch option with `--log-level debug`, no Target options): in the app
   (`bin/wheelbri --target g920 --mode virtual`, Mapping tab) change a button, Combined pedals, steering rotation; the game gets each
   at once (service log: the config read again); after quit the change is still in the Mapping tab. The rotation
   changes what the virtual wheel reports, not the steering (always 1:1): set the wheel's own software to it too. Needs the build
   where `wheelbri.sh` passes `--log-level` to the service instead of copying the config.
6. Anti-dead zone 20% on the Mapping tab: the Live tab (Shadow view) shows the jump off centre; back to 0.

### S2: Race Driver: GRID (G25, G27, RGT)

1. G25 Virtual, Order Logitech, Centring spring 50%: the spring felt (now a force), no turn past the lock.
2. G25 Game file: Games tab, GRID's folder found, **Add** the replay controls; in a race: A pauses a flashback, X jumps
   in; **Remove**: the file back as it was (diff against a copy).
3. G25 H-pattern from the HGP: gears 1-6 and R in GRID.
4. G25 sequential mode: Mode switch button to Sequential, Shifter + / - change gear; back to H-pattern; the mode kept
   after a new Start.
5. G25 handbrake (mapped to a button past a set point or as GRID binds it): pulls the handbrake.
6. G27: dropped. GRID lists only controllers it has a preset for, and it has none for the G27 (it opened the virtual
   G27 and sent it force feedback, but its controls showed only the Deck's pad and the keyboard: user, 2026-12-23).
7. RGT: `linux-thrustmaster-test-plan.md` step 2 (its Game file sets too).

### S3: NFS 2015 (G923 Shim)

1. G923 Mode Shim (64-bit): dropped, NFS 2015 does not use the G923 (row 23); the G920 is its Target (rows 8-11).

### S4: Game Mode and robustness

1. Game Mode, launch option only: one RGT run (GRID), one TMX run (ACC): `linux-thrustmaster-test-plan.md` step 6.
2. One kill test (`pkill -9 -f wheelbri-service`) with the spring force on (G25, GRID): no force left.

### S5: DiRT Rally or DiRT Rally 2.0 (whichever fits: `df -h`)

The G920 and G923 H-pattern gears are tested here, not in GRID (decided 2026-12-21).

1. G920 and G923 Virtual: H-pattern from the HGP (gears 1-7 and R, with clutch), the per-run checklist.
2. G25, G27 Virtual (step 3 above); TMX with TH8A and TSS (`linux-thrustmaster-test-plan.md` step 4, DiRT Rally 2.0).

S0 results:

| Check | Result | Pass |
|---|---|---|
| S0.1 build | `f04892d` (1.0.5): 2363 tests pass (a run beside a second `deck-build.sh` failed `AppRun.ShimsKeptAtStop`: the two share `build-deck/` and the UI tests' `/tmp` folders; alone, twice, all pass) | yes |
| S0.2 system | SteamOS 3.9.5 (20261023.100), kernel 7.2.7-valve2-2-neptune, glibc 2.43; udev rules again (044F B653, B660, B67F, B695 in) | yes |
| S0.3 HGP, HBP through the base | R3 lists 128 buttons on this kernel (not 80); gears reach WheelBri: R button 112, gears 1-7 buttons 113-119 (0-based, as on Windows); HBP is axis 7 (full range). `--print` shows only axes 0-3 and 32 buttons: checked with a raw evdev capture | yes |
| S0.4 own USB | not needed: both through the base | n/a |
| S0.5 Rig tab | `My rig`: Reverse, Gear 1-7, Handbrake named; Logs Level debug | yes |

## Done when

Every row above has a result; README Status and games.md updated with what was proven (with the Deck, kernel and
SteamOS version noted). Sweep 2: every S step has a row or a recorded blocker; the status tables at the top updated.
