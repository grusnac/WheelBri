# All Targets test plan: the fewest games (plan, 2026-12-22)

Status: **not run yet.** Goal: check every Target on Windows with as few games as possible: **two**, DiRT Rally 2.0 and
Race Driver: GRID. For a full round before a release, or after a change that touches every Target.

Rig: Moza R3 base, pedals with the clutch add-on, HGP shifter, HBP handbrake.

Test only through the app's normal flow: pick the Target, set the mapping, Start. Linux has its own plans
(`linux-test-plan.md`, `linux-thrustmaster-test-plan.md`).

## Which game proves what

Decided (2026-12-22): the G923 is tested only in a game that uses TrueForce.

| Target | Main game | Second game |
|---|---|---|
| **G920** | DiRT Rally 2.0 | GRID (2019), ACC |
| **G923** | DiRT Rally 2.0 | ACC (both also do TrueForce) |
| **G25** | Race Driver: GRID | DiRT Rally 2.0, GRID Autosport |
| **G27** | DiRT Rally 2.0 | GRID Autosport |
| **RGT** | Race Driver: GRID | GRID Autosport |
| **TMX + TH8A + TSS** | DiRT Rally 2.0 | GRID (2019) |

The main games, with the Mode to test and why:

| Target | Game | Mode | Why this game |
|---|---|---|---|
| G923 | DiRT Rally 2.0 | Virtual | its own preset, and TrueForce |
| G920 | DiRT Rally 2.0 | Virtual | its own preset |
| G27 | DiRT Rally 2.0 | Virtual | its own preset; GRID (2008) is known for its G25 preset only |
| TMX + TH8A + TSS | DiRT Rally 2.0 | Virtual | presets for the wheel, the shifter and the handbrake |
| G25 | Race Driver: GRID | Virtual, Shim | its own preset; replay controls, sequential mode |
| RGT | Race Driver: GRID | Virtual, Shim | its own preset; DiRT Rally 2.0 and GRID (2019) have none |

From the games' files (`input/actionmaps/`, `input/devices/device_defines.xml`, `input/`, `forcefeedback/`), read
2026-12-22. Having a preset does not prove that it works: the steps below do.

Spare games, only when one of the two cannot be used or a result needs a second game:

| Game | Has presets for | Note |
|---|---|---|
| GRID (2019) | G920, G923, G25, G27, TMX, TH8A, TSS | stands in for DiRT Rally 2.0 (78 GB against 110); its program names TrueForce settings, engine and surface apart: not tried |
| ACC | all but the RGT | TrueForce; no H-pattern shifter, no handbrake |
| GRID Autosport, GRID 2 | G25, G27, RGT | about 12 GB each; not tried; RGT `baseFriction` -25 as in GRID (2008), with no set in the Games tab: expect the wheel to swing |
| NFS Heat | G920, TMX | Mode Shim, 64-bit (GRID's is 32-bit) |

## Step 0: preconditions (check, don't assume)

1. Start the app from MSYS2 UCRT64, repo root: `scripts/make/app.sh`. Note the commit (`git rev-parse --short HEAD`).
2. DiRT Rally 2.0 and Race Driver: GRID are installed (GRID was not on 2026-12-22).
3. Logitech G HUB is installed (it need not run). Without it TRUEFORCE is greyed and step 1 cannot pass.
4. Thrustmaster's driver is not installed. Moza Pit House is closed.
5. Rig tab: Reverse, Gear 1-7, Handbrake, clutch named. Logs tab: Level debug.
6. GRID: VSync on, 144 Hz or less (above that the game sends a broken force).
7. No WheelBri `dinput8.dll` in DiRT Rally 2.0's folder.

Between Targets: quit the game, **Stop**, change the Target, **Start**, start the game. Each Target is then its own log
run. Set the R3's rotation in Moza's app to the Target's before the first Start: 900, for the RGT 270.

## Step 1: DiRT Rally 2.0, G923 (TrueForce)

1. Mapping tab: Target G923, Mode Virtual, **TrueForce: On**, Steering rotation 900. Start.
2. Service log: `Logitech's TrueForce SDK is installed` and `TrueForce interface ... created`.
3. The game offers its G923 preset. Per-run checklist, in a stage.
4. Live tab while driving: **Steering force** and **Vibration** both move. Vibration flat on gravel: no texture, fail.
5. H-pattern with the clutch: gears 1-6 and R. Handbrake: button 2 (B).
6. Stop, **TrueForce: Off**, Start, a short run: force feedback felt, now as single effects (steering force, friction).

## Step 2: DiRT Rally 2.0, G920

1. Target G920, Mode Virtual, 900. Per-run checklist with its G920 preset.
2. H-pattern with the clutch: gears 1-6 and R. Handbrake: button 2 (B).

## Step 3: DiRT Rally 2.0, G27

1. Target G27, Mode Virtual, **Order: Logitech**, 900. Per-run checklist with its G27 preset.
2. H-pattern with the clutch: gears 1-6 and R. Handbrake: button 7.
3. The lower wheel buttons (20-23): each lights in the Shadow view and shows in `joy.cpl`.

## Step 4: DiRT Rally 2.0, TMX with the TH8A and TSS

1. Target TMX, Mode Virtual, 900, gears and Handbrake mapped. Start: `joy.cpl` lists the TMX, "T500 RS Gear Shift" and
   "TSS Handbrake".
2. Per-run checklist with its TMX preset.
3. Gears 1-7 and R on the TH8A, the lever on the TSS: they work with nothing set by hand in the game.

## Step 5: Race Driver: GRID, G25

1. Games tab, GRID, Game file: the G25's replay set, **Add to file** (game closed).
2. Target G25, Mode Virtual, **Order: Logitech**, 900, Centring spring 50%. Per-run checklist.
3. H-pattern: gears 1-6 and R. Mode switch to Sequential: Shifter + / - change gear. Back to H-pattern.
4. In a replay: A pauses, X is the Flashback, Y leaves, D-pad rewinds and fast forwards.
5. Mode Shim (GRID's folder ticked), a short run: inputs and force feedback as in Mode Virtual.

## Step 6: Race Driver: GRID, RGT

1. The R3 to 270 in Moza's app. Games tab, GRID, Game file: the RGT's friction set and replay set, **Add to file**.
2. Target RGT, Mode Virtual, AXES 5, PEDAL SET Clutch, 270. Per-run checklist: no swing lock to lock at the start line.
3. Shifter + / - change gear. In a replay: Button 6 pauses, 4 is the Flashback, 3 leaves, the D-pad rewinds and fast
   forwards.
4. PEDAL SET Levers, a short run: the right lever is a second throttle, the left a second brake.
5. Mode Shim, a short run: inputs and force feedback as in Mode Virtual.

## Step 7: robustness (once, G25 in GRID, Mode Virtual)

1. Drive with force on, then end the game from a second screen or a timer; from MSYS2 UCRT64:
   `sleep 30; taskkill //F //IM grid.exe`
2. The wheel goes slack within two seconds. Stop: the R3 is back in `joy.cpl`, the virtual G25 gone.

## Per-run checklist

1. The game names the wheel or offers its preset.
2. Steering direction and full lock.
3. Throttle, brake, clutch: full range, not inverted (the RGT in GRID: note what the clutch pedal does).
4. A, B, X, Y, D-pad and paddles in the menus and the car.
5. Force feedback felt; the Live tab shows what the game asks and what reaches the wheel.
6. After Stop: rig back, virtual wheel gone, no force left.
7. Log, after each run: `scripts/run_summary.sh --find problems` shows no error;
   `scripts/telemetry_summary.sh` shows the pedals' full range.

## Results

| # | Step | Commit | Target | Game | Mode | Inputs | Buttons | FFB | Stop clean | Notes |
|---|---|---|---|---|---|---|---|---|---|---|

## Done when

Steps 1-7 each have a row or a recorded blocker, and README Status and `games.md` match what was proven.
