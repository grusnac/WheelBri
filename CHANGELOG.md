# Changelog

## 1.0.6 (2026-12-25)

- Linux: a guide of its own, [docs/linux.md](docs/linux.md): set up in the app, then play with the app and a short launch
  option (recommended) or with the launch option alone.
- G920 and G923: the shifter's reverse is button 12 (was 19), where DiRT Rally 2.0's presets for both read it: reverse
  did not engage there. Saved mappings carry over; a game where you bound reverse yourself needs it bound again.
- The app started from a command prompt needs no options: it opens as you left it. `--target` opens it on that Target
  (`--mode`: `virtual` when left out), with options for its settings, in the game's launch option (`wheelbri.sh`) too:
  `--steering-rotation`, `--combined-pedals`, `--centring-spring`, `--button-order` (`--order` before), `--g25-shifter-mode`,
  `--g923-trueforce`, `--rgt-pedals`, `--tmx-pedals`. An option the Target does not have, or a wrong value, is an error:
  from a launch option it is said on screen and the game does not start. One left out is its default.
- Linux: the app and the launch option (`wheelbri.sh`) are separate. The app opens with everything as you left it; the
  launch option starts from the defaults (the G920, its settings, log level warn) and takes only your rig and mapped
  controls from the app. While the app's session runs, `wheelbri.sh %command%` uses that session, as before.
- Linux: when WheelBri's system setup is missing (a SteamOS update removes it) or the service or the virtual wheel
  cannot start, the game's launch option says so on screen, in Game Mode too, and what to run; before, the game
  just did not start.
- Linux: `wheelbri.sh --log-level` sets how much one game's run logs.
- Linux: controls you map in the app reach a game started by `wheelbri.sh` while it runs, also with another button order
  (it ran on a copy of the mapping then).
- G25: sequential mode. A mapped Mode switch button changes between H-pattern and Sequential, as the real G25's dial; two
  mapped buttons shift up and down. The mode is kept for the next session.
- TrueForce set in a mapping for a wheel without it, or without Logitech's files on the PC, is off, and the log says why.
- Force feedback: a WheelBri closed by force or crashed no longer leaves its last force on the wheel (a Moza R3 held
  it until switched off): on Windows every effect now ends on the wheel within 0.4 s (a slow vibration: 1.2 s)
  unless WheelBri renews it.
- TMX: Thrustmaster's package installed on a PC that never had a real TMX left games without force feedback
  while the gear said its driver was there (its DLL is put in place only for a real TMX). Now the gear stays grey and
  Start warns, naming the registry keys to remove.
- Rig: up to 16 devices, the wheel and 15 accessories (was the wheel and 3), so a wheel, pedals, an H-pattern and a
  sequential shifter, a handbrake and several button boxes fit in one rig. A rig of ten or more devices keeps its
  order when it is read back. The Live tab's list names each accessory whole ("+3 more" when the line is full).
- A new Target, the Thrustmaster **TMX** (the TMX PRO: the TMX with the T3PA's three pedals): 900 degrees, its
  buttons as games' TMX presets name them, PEDAL MODE (Normal / Swapped, as the real wheel's MODE button), centring
  spring, its picture in the Shadow view. Mode Virtual (Windows, Linux) and Shim. Works in DiRT Rally 2.0, GRID
  (2019) and ACC (Windows 11, Mode Virtual), and NFS Heat (both Modes). Thrustmaster's own force feedback driver is
  supported once its files are
  in place (copied by hand on a PC that never had a real TMX): the virtual TMX then takes Thrustmaster's own HID PID
  layout, with which its driver no longer crashes the game, and its effects play (at about half Windows' driver's
  force). Windows' driver stays the recommended one.
- Mapping tab: every Target's buttons grouped by where they sit on the wheel (Paddles, Wheel, Diamond, Shifter...);
  groups with nothing mapped are left out, named on one line with **Unhide**.
- The G920's, G923's and TMX's Xbox button: mappable in its own group (Xbox; never auto-mapped), drawn in the Shadow
  view.
- Changes while running, for every Target: a session started on WheelBri's default mapping uses your own mapping from
  your first change; Combined pedals, Centring spring, the RGT's AXES and PEDAL SET and the TMX's PEDAL MODE are used
  at once (Order and TrueForce still at the next Start).
- Centring spring: played as a force from the wheel's position, no longer as a spring effect, which made a Moza
  wheel drop its rotation limit (Pit House's steering angle) so it turned past its lock.

## 1.0.5 (2026-11-24)

- A new Target, the Thrustmaster **RGT**: its two levers and axis modes (3 or 5 axes), the pedal set (Clutch or
  Levers; with Levers, Start waits until both levers are mapped), its picture in the Shadow view. Works in Race
  Driver: GRID, Mode Virtual. With Thrustmaster's own force feedback driver installed, WheelBri leaves it in place and
  plays the force it sends (64-bit games only).
- Game files: a game profile can put lines into the game's own settings file and take them out again, from the Games
  tab (Game file). GRID: replay controls on the G25, and the G25's friction for the RGT (GRID's own RGT preset swings
  the wheel lock to lock). GRID's replay controls (Flashback too) on the RGT as well, in its own preset (preset 5).
- Games tab, Game file: each set is a table (action, the Target's button, what drives it from the Rig, the key that
  still does it) instead of the file's raw lines and notes, which are now in each row's hover.
- The steering rotation stops at the Target's real maximum. Auto-map also maps an H-shifter's gears from the Rig.
- Mapping tab: a gear after the Mode buttons (Mode Virtual) says which force feedback driver plays the virtual wheel's
  effects. The page scrolls when it is taller than the window (mouse wheel, Page Up / Page Down, Home / End, the bar
  at the right). No status line at the bottom: why a change was not taken shows in red next to MAPPING.
- Shadow view: short gear names on the gate.

## 1.0.4 (2026-11-14)

- The rig reads up to 128 buttons per device (before: 64), so a Moza HGP shifter on the R3 base (gears on buttons
  112-119) can be named and mapped. On the Rig tab, buttons past 63 fold until named; the button tiles are smaller.
  On Linux the kernel gives a joystick at most 80 buttons, so the HGP's gears do not reach WheelBri there.
- No more red notice above the tabs, nor the green "your own / default mapping" line at the bottom of the Mapping tab:
  they covered its lowest row. What blocks Start is in the status next to it and, clicking the greyed Start, in Before
  Start, where what is left to do is now red.

## 1.0.3 (2026-11-11)

- Anti-dead zone, for games with a steering dead zone of their own (old NFS games ignore the first part of the turn):
  as soon as the wheel leaves the centre the game gets a set amount of steering, 0 to 50% (`[steering]
  anti_deadzone`); for every game on the Mapping tab, or per game on the Games tab (`<game>.anti_deadzone`). Off by
  default; a game profile may set it (`[steering] anti_deadzone`).

- NFS Underground and NFS Most Wanted (2005) are two games on the Games tab (**NFS U1**, **NFS MW**), each with its
  own values; both are `speed.exe`, told apart by `dimap.dll` in Underground's folder. Values set for **NFS U1/MW**
  before are not carried over.
- Every Start begins new log files with the next number (the app's log, telemetry-*, ffb-*), so each session has
  files of its own; before, a run of the app wrote all its sessions into one.

- Combined pedals, as Logitech's "Report Combined Pedals", on every Target: for every game on the Mapping tab, or per
  game on the Games tab. Built-in profiles turn them on for NFS Underground, Underground 2 and Most Wanted (2005),
  whose menus scrolled by themselves with separate pedals. The state packet to the shim and the drivers is version 2:
  update the shim and the drivers together with the app.

- Windows: the installer needs no PowerShell any more and starts on a bare Windows 7 SP1, 8, 8.1, 10 or 11. The setup
  wizard does the install and the uninstall itself (only the Windows 11 drivers' own steps stay PowerShell scripts),
  and on Windows 7, 8 and 8.1 installs Microsoft's Universal C Runtime (KB2999226), which `Setup.exe` now carries,
  when it is missing. The package's `win7` prerequisite scripts, `Setup.cmd`, `Uninstall.cmd`, `install.ps1` and
  `uninstall.ps1` are gone: scripted installs use `wheelbri-setup.exe --quiet` and `Uninstaller.exe --uninstall
  --quiet` ([install.md](docs/install.md#without-the-wizard)). Windows 8 and 8.1 are supported (Mode Shim only).
- Windows: the install's log is one file per run (`wheelbri-install-<date>-<NN>.log`) in WheelBri's log format.

## 1.0.2 (2026-11-07)

- Linux: `wheelbri.sh --order logitech|native` picks the G25's or G27's button order; by default the app's Mapping tab
  Order, as the app's Start uses it (before, only the mapping file's).
- Linux: the G25's and G27's clutch works under Proton. Proton's DirectInput read both Sliders from the first one, so
  the clutch showed the combined pedals (in ACC: half at rest, up with the throttle, down with the brake). The virtual
  wheel now gives Proton the clutch as a Dial, which games still see as Slider 1.
- Linux: a game started with `wheelbri.sh` in Steam's launch option no longer stalls until Stop, and Stop no longer
  ends the virtual wheel before the game starts without it: Steam's overlay preload now goes to the game only, and
  `wheelbri.sh` does not start the game when the service or the virtual wheel has ended.
- Linux: `wheelbri.sh` does not start the game when the rig's wheel is not connected (after waiting 10 s for it)
  and says so on screen, in Game Mode too.

## 1.0.1 (2026-11-06)

Changes since 1.0.0.

- Mapping tab: the Target, Order and TrueForce rows' buttons line up after the longest label ("TrueForce" no longer
  runs into Off).
- Force feedback: `[ffb] max_slew_per_second` (1 to 50) and `frozen_force_s` (0.5 to 60 s) can only make the safety
  guards gentler; a value that would loosen them is reported and the default kept.
- Windows package: the README's and the notices' links to the licence open `LICENSE.txt`.
- CI: ShellCheck also checks the Linux scripts users run (`scripts/linux/*.sh`).
- Docs: corrected and brought up to date with 1.0.0; a command-line reference in the user guide; `SECURITY.md`;
  a licence line (SPDX) in every source file.

## 1.0.0 (2026-11-05)

The first stable release. Changes since 0.9.9.

### Install and uninstall (Windows)

- **Setup wizard** (`wheelbri-setup.exe`, started by `WheelBri-<version>-setup.exe`): Welcome, Install folder, Options,
  Ready, Installing (checklist and log, Copy log, Open log folder), Finish (restart now or later).
- **Uninstaller** (`Uninstaller.exe`, Start menu, Settings > Apps): what to keep, one rule for every box (ticked is
  kept): rig, mappings and settings; logs; the shim in game folders (chained mods get their names back); the drivers'
  certificate.
- `install.ps1`: `-StartMenuFolder`, `-Restart Now|Later|Ask`, `-Progress`. Elevated, it installs from a copy only
  Administrators may change.
- Each release signs its drivers with its own code-signing certificate, the private key deleted after signing; the
  installer trusts only the one the package names and removes earlier ones once unused.
- The uninstaller and `clean-pc` remove a G25/G27 force feedback entry a crash left behind.

### Targets

- **G25**: real axes and buttons for Race Driver: GRID, combined pedals on Slider 0, no longer a "car controller" to
  DirectInput; works in GRID in both Modes.
- **G25 and G27**: **Logitech** and **Native** button orders, each with its own mapping; **Centring spring** 0-100%;
  clutch on Slider 1 on every system.
- Every Target in the axis layout games' presets read.
- Button numbers shown as the game counts them (from 1 in Logitech order, from 0 in Native).

### Force feedback

- **Logitech's drivers on Windows**: G HUB's HID++ force feedback driver for the G920 and G923; G HUB's older-wheel
  driver for the G25 and G27 in Logitech order, playing Logitech's classic commands. Each copy of the driver keeps its
  own effect slots.
- **TrueForce for the G923** (Mode Virtual, Windows): the SDK's torque stream as a constant force, its damping as a
  damper, the road texture as a vibration. A **TrueForce** switch on the Mapping tab, greyed without G HUB's
  TrueForce SDK.
- **G HUB's HID++** for the virtual G923: G HUB sees it, every answer in report 0x12 as a real G923.
- Safety: slew on periodic offsets and magnitudes, a cap on all effects together, slots and a watchdog per sender, a
  silent game's small held force stopped, a push to zero or across centre always delivered, a lone full push treated
  as none (GRID).
- Per-game and master force settings retired: strength lives in the wheel's own software.

### App

- **Live tab** with the **Shadow view**: each Target drawn as the real wheel, with shifter, pedals and the G923's
  dial; **List** shows mapped buttons and the last one pressed.
- **Side by side**: the editor and Live in one window; every mapping change used at once while running.
- **Rig roles map the core controls** (Steering, pedals, D-pad, A, B, X, Y, paddles) on every Target.
- Source and secondary pickers with a find box, a scrolling list and rig touches; a control used elsewhere moves in
  one click; up to 8 secondaries per button, levers with a 0-100% threshold.
- Games tab: per-game button changes and secondaries; NFS Heat recognised (a warning when the Target is the G923).
- Live tab's force feedback monitor: per kind of effect, what the game asks and what reaches the wheel.
- One Start / Stop button; a notice above the tabs says what blocks Start; Start ends on the Live tab.
- Mode Shim alone and locked where Mode Virtual cannot run, its hover text naming the Windows.
- A wheel another program holds open (Firefox) is hidden anyway: Start reconnects its USB port.

### Mode Shim

- Another mod's `dinput8.dll` is chained, not overwritten, and given back on **Remove shim**; **Chain mod** on the
  Games tab; Linux `--shim` does the same.
- The hide filter is in the device stack only while Mode Virtual runs.

### Linux

- `/dev/uhid` for the group `wheelbri` only, not every program of the user at the seat.
- Reproducible bundle tarball.

### Quality and security

- CI builds and tests on Windows and Linux, builds the Windows installer and the Linux bundle, and publishes a release
  for a `v<version>` tag; clang-tidy, sanitizers, ShellCheck on the build scripts, and the fuzz targets' fixed inputs
  (`RobustnessTest`); tests run in parallel.
- Helper: driver scripts never write in a folder a user controls; its log only to an accepted caller. System DLLs and
  programs loaded from fixed places only.
- Many fixes found by an audit of the code (bounds-checked byte order, handle leaks, threads ended before exit).

### Docs

- A page per Target, an install page and a capabilities page.

## Earlier

0.2 to 0.9.9 (from 2026-09-30): see the `v0.*` tags.
