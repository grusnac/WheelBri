# Linux test plan: Targets RGT and TMX (plan, 2026-12-06)

Status: **plan, nothing run yet (2026-12-21).** Run as part of `linux-test-plan.md` Sweep 2 (S0 first, then S1.4,
S2.7, S4.1, S5). Goal: prove the Thrustmaster Targets on Linux (Steam Deck, Proton) in one session:
the RGT (its Linux step, `rgt-test-plan.md` step 7) and the TMX with its TH8A and TSS Handbrake (`tmx-test-plan.md`
B3 and step 7). Both pass on Windows 11 (their plans' Results). Results go here; the two plans point to this one.

Rig: Moza R3 base and pedals with the clutch add-on, Moza HGP shifter and HBP handbrake. On Windows they come in
through the R3 (gears on its buttons 112-119, the handbrake on axis 7). On Linux the kernel gives a joystick at most
80 buttons, so through the base the gears are expected to be lost: `linux-test-plan.md` S0 checks it and, if so,
the HGP (and the HBP if needed) goes over its own USB. The TH8A and TSS need those Rig controls.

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
4. PEDAL MODE Swapped while running (used at once): throttle and clutch swap in ACC; back to Normal.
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
| | | |

| # | Step | Target | Game | Mode | Inputs | Buttons | FFB | Notes |
|---|---|---|---|---|---|---|---|---|
| | | | | | | | | |

## Done when

Every step has a row or a recorded blocker; README Status (the RGT's and TMX's Linux lines), `games.md` (GRID,
ACC and the others tried on Linux), `target-rgt.md` and `target-tmx.md` Known changed to match; `rgt-test-plan.md`
step 7 and `tmx-test-plan.md` B3 and step 7 marked done with a pointer here.
