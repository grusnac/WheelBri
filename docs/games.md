# Games

The games WheelBri was tested with and what each needs. Rig: Moza R3 base and pedals with the clutch add-on, on Windows 11
and on a Steam Deck (SteamOS 3.8 and 3.9, Proton 11).
Using the app: [user-guide.md](user-guide.md); launch options on Linux: [linux.md](linux.md); the Targets: [targets.md](targets.md).

| Game | Target | Mode Virtual | Mode Shim | Built-in profile |
|---|---|---|---|---|
| [Assetto Corsa Competizione](#assetto-corsa-competizione) | all four; TMX | works | not supported | none |
| [DiRT Rally 2.0](#dirt-rally-20) | all four; TMX | works | not supported | none |
| [GRID (2019)](#grid-2019) | TMX | works | not tried | none |
| [NFS 2015](#nfs-2015) | G920 | works | works | pedal remap |
| [NFS Payback](#nfs-payback) | G920 | works; needs G HUB | not recommended | 180 degrees |
| [NFS Heat](#nfs-heat) | G920; TMX | works | works | detection only (warns as a G923) |
| [NFS Unbound](#nfs-unbound) | G920 | works | works | its hidden settings: force 1.0, spring 0.8, rotation |
| [Race Driver: GRID](#race-driver-grid) | G25; RGT | works (RGT: a lap and force feedback, with its friction set; buttons not checked) | works (32-bit; RGT checked on the Steam Deck only) | game files: replay controls; the RGT's friction |

"Works" means wheel, pedals, buttons and force feedback were checked in the game. Built-in profiles apply with Target
G920 only, by themselves while the game runs.

## Assetto Corsa Competizione

- **Set up:** pick the Target's preset in the game's controls. For the G25 and G27 use the Mapping tab's **Order:
  Native**: ACC's presets read the wheel's own button numbers.
- **Mode Shim:** not supported by the game; use Mode Virtual.
- **Target TMX:** its preset is in the list; the game has no H-pattern shifter or handbrake, so the TH8A and TSS
  are not used here.
- **Linux:** runs under Proton with Mode Virtual, all four Targets and the TMX
  (Steam Deck, Game Mode too).
- **TrueForce (Target G923, Windows):** ACC then plays its TrueForce force on your wheel. It sends no damping, as to
  a real G923.
  - The Mapping tab's **TrueForce: On** (under Target), and in `my-g923.ini` `[steering] target_rotation_deg` at the
    rotation you want (360 tested).
  - Logitech G HUB must be installed (it need not run): ACC loads Logitech's TrueForce SDK from its folder
    (`C:\Program Files\Logi\trueforce\<version>`). At Start the service log says whether it is there.
  - The Live tab shows ACC's force as Steering force and its road texture as Vibration.
  - In ACC: Steer Lock **2700**, so the car turns fully at your rotation; Gain 100% felt right.
  - Keep the wheel's own software closed while you play. With it open the wheel nudges as a track loads.
  - The road texture plays as a vibration ([G923](target-g923.md#trueforce)); not yet checked on a rig.

## DiRT Rally 2.0

- **Set up:** pick the Target's preset in the game's controls. G25 and G27: **Order: Logitech** (its G25
  handbrake "Button 7" is R Wheel).
- **Mode Shim:** not supported by the game; use Mode Virtual.
- **Linux:** runs under Proton with Mode Virtual, all four Targets and the TMX (its TH8A and TSS Handbrake too).
- **Target G923 with TrueForce on:** the game opens the TrueForce interface itself, so its force comes as one
  TrueForce force with a texture (Live tab: Steering force and Vibration). With TrueForce off, or as a G920, it sends
  its effects one by one: steering force and friction.
- **Target TMX:** the game picks its TMX preset, and its `tm_shifter` and `tm_tss_hb` presets for the TH8A and the
  TSS Handbrake when they are mapped (H-pattern with clutch, handbrake: nothing set by hand). With Thrustmaster's
  own driver in place its force is about half and the friction comes as a damper
  ([target-tmx.md](target-tmx.md#force-feedback)).

## GRID (2019)

- **Set up:** Target TMX; the game picks its TMX preset, and its presets for the TH8A and the TSS Handbrake when
  they are mapped (gears, sequential on both, handbrake).
- **Mode Shim:** not tried.

## NFS 2015

- **Set up:** nothing; keep the game's wheel controls at their defaults.
- **Profile:** the game reads a G920's pedals from other axes than a real G920 reports them; the profile swaps them.
- **Known:** changed wheel controls show `NFS 2015: RESET ITS WHEEL CONTROLS`. Force feedback is sometimes off at the
  start of a race (`GAME FFB OFF: ALT-TAB`): Alt+Tab out and back. Keyboard button prompts, no rev lights.
- **Linux:** both Modes under Proton (Steam Deck, Game Mode too).
- **Target G923:** not used by the game in either Mode. Its wheel support knows the G920, G29, T300 and T150; it
  takes another controller (the Deck's pad) instead. Use the G920.

## NFS Payback

- **Set up:** install Logitech G HUB, and set your wheel's software to **180** degrees for this game.
- **Profile:** 180 degrees while the game runs (change it in the Games tab).
- **Mode Shim:** the game reads wheels through Logitech's SDK DLL; use Mode Virtual.
- **Known:** the SDK loads the helper DLL named in the registry. If that entry still points at the removed Logitech
  Gaming Software, the game ignores every wheel. Point it at G HUB's DLL from an Administrator PowerShell, game closed
  (use your G HUB's version folder):

  ```powershell
  reg add "HKLM\SOFTWARE\Classes\CLSID\{63BD165D-1584-4E75-AB56-08330350545F}\ServerBinary" /ve /t REG_SZ /d "C:\Program Files\Logi\wheel_sdk\9_1_1\logi_steering_wheel_x64.dll" /f
  ```

  Slow steering is the game's own handling; 180 degrees helps.

## NFS Heat

- **Set up:** nothing; no Logitech software needed. Played at 360 degrees.
- **Profile:** no values of its own; it is recognised when it starts, and the Games tab warns when the Target is the
  G923.
- **Target:** G920, or TMX (the game lists it; both Modes). As a G923 the D-pad does nothing (the game predates the
  G923; real G923 owners report the same).
- **Force feedback:** constant force, spring, damper and two vibrations (sine, square), the same for the G920 and
  the TMX; as the TMX the game's damper is about twice as strong. The constant force stays modest (up to about 50%):
  raise the game's or the wheel's strength for more. It can stop until you Alt+Tab, as in NFS 2015.

## NFS Unbound

- **Set up:** before the first race, game closed: Games tab, NFS Unbound, **Save to file** (**Locate...** first if
  the file is not under Documents).
- **Profile:** writes force feedback 1.0, spring 0.8 and the steering rotation into the game's hidden settings
  (original kept as `PROFILEOPTIONS.before-wheelbri`).
- **Target:** G920. As a G923 the game falls back to a generic layout (A opens the friend list).
- **Known:** the game quits without stopping its forces; WheelBri stops them half a second later.

## Race Driver: GRID

- **Target:** **G25**, Order Logitech (the game has its own G25 preset). Mode Shim uses the 32-bit shim.
- **Target G27:** not listed in the game's controls: GRID offers only the controllers it has a preset for (G25, MOMO,
  Driving Force Pro, RGT, RumblePad 2, Xbox pads), and has none for the G27. Use the G25.
- **G25 shifter in Sequential:** GRID's G25 preset shifts up and down with the paddles and reads the stick's Gear 1
  and Gear 2 as 1st and 2nd, as with a real G25. To shift with the stick, bind Gear Up and Gear Down to it in the
  game's controls.
- **Target RGT** (Mode Virtual: a lap driven, force feedback as with the G25 once its friction set is in; GRID's RGT
  preset, from the game's files, not yet checked for the rest): it reads the throttle on Rz or Slider 1
  and the brake on Y or Slider 0, and has no clutch: the layout of **5 axes** with **Levers**, where the levers are a
  second throttle and brake. With Clutch, the clutch pedal (Slider 0) would brake. A test build was taken as the RGT, its
  pedals and menu buttons worked ([target-rgt.md](target-rgt.md)).
- **RGT with Thrustmaster's driver installed:** no force feedback at all. Its 2018.FFD.2 package registers its force
  feedback driver for 64-bit programs only, and GRID is 32-bit. Uninstall the package to play GRID on the RGT.
- **RGT force feedback:** GRID gives the RGT a negative friction (`forcefeedback/devicesetup.xml`, baseFriction -25,
  to lighten a real RGT's belt and gears). On a wheel with little friction of its own, such as a direct drive, it pushes
  the wheel the way it moves: at the start line it swings lock to lock by itself. Games tab, GRID, **Game file**: the
  RGT's friction set, **Add to file** (game closed) puts the G25's 0 there; **Remove from file** puts GRID's back. Shown
  with Target RGT only.
- **Set up:** VSync on (or the frame rate capped): above about 144 Hz the game sends a broken force, which WheelBri
  plays as none. The game sends no centring and turns the wheel's off: set the G25's **Centring spring** on the
  Mapping tab.
- **Linux:** both Modes under Proton (Steam Deck, Game Mode too). First run OpenAL's installer in the game's prefix:
  without it the game does not start (`OpenAL32.dll` missing).
- **Steam Deck, Game Mode:** the game takes as its controller whatever presses Continue at the title screen: press it
  on the wheel (A), not on the Deck's controls or the wheel and the keyboard are ignored. If the wheel does nothing,
  switch the game's controls from the secondary controller to the primary, where the wheel is listed.
- **Buttons:** Instant Replay is Red 3. In a replay the wheel and pedals rewind and fast forward; pause, cameras and
  the Flashback are keys only (F1, F7/F8, F12).
- **Replay controls on the wheel:** Games tab, GRID, **Game file**, the replay set, **Add to file** (game closed).
  G25 (preset 1): A pause, X Flashback, Y exit, paddles cameras, D-pad rewind / fast forward. RGT (preset 5): the same
  Rig buttons (Button 6, 4, 3), Button 8 exits too, Shifter + / - next / previous lap. RGT: checked on the Steam Deck.
- **Force feedback needs 144 Hz or less, and vsync on:** at a 300 Hz refresh rate the game's own force sum breaks
  (it hands DirectInput -2147483648, not a force), with vsync on or off and with every Target: no force feedback at
  all, or one stuck full force that WheelBri's guard fades out. 144 Hz with vsync on works.
- **Known:** Alt+Tab in fullscreen during a race crashes the game (its own Direct3D 9 bug); pause first, then
  Alt+Tab: no crash, forces off while paused and back on resume. Windowed
  (`fullscreen="false"` in `Documents\Codemasters\GRID\hardwaresettings\hardware_settings_config.xml`) may avoid it.
  For 1440p, delete `system\hardware_settings_restrictions.xml` (editing it crashed the game at start).

## NFS Underground, Underground 2, Most Wanted (2005), Carbon

- **Set up:** nothing; set the wheel controls in the game's own menu.
- **Profile:** combined pedals (every Target): the games read throttle and brake from one axis, and with separate
  pedals their menus scroll by themselves. Underground and Most Wanted are both `speed.exe`: the Games tab lists them
  apart (**NFS U1**, **NFS MW**). A `speed.exe` with `dimap.dll` in its folder is Underground, any other Most Wanted.
- **Carbon:** no built-in profile.
- **Known:** Mode Shim, G25: all four work. Separate pedals scrolled the menus in Underground and Most
  Wanted; combined pedals fix it.
- **Steering dead zone:** the games ignore the first part of the turn each way (the Widescreen Fix's
  `LeftStickDeadzone = 0` and taking the Fix out changed nothing). Set **Anti-dead zone** for the game (Games tab) to
  just under where the car starts to turn: checked in all four, Mode Shim, G25.

## Widescreen Fixes (ThirteenAG)

- Mode Shim works next to them: Start puts the shim in as `dinput8Hooked.dll` beside their Ultimate ASI Loader.
- **July 2023 builds and older:** their loader is older, and Start renames it to `d3d9.dll` (**Remove shim** gives
  it its name back). Checked in NFS Carbon and NFS Most Wanted (32-bit, G25).

## Not yet tried

- **On Linux:** GRID (2019), NFS Heat, Unbound and Payback (Payback is not expected to work: Proton has no Logitech DLL).
- **Windows 8.1 and 10** (Mode Shim only).
- **Other games** that support one of the Targets' wheels should work in Mode Virtual. One that reads the pedals differently
  needs a small game profile, as NFS 2015 does.

## Reporting a game

Set the Logs tab's **Level** to debug (Linux, launch option alone: `--log-level debug`), play, and send that run's files
(`wheelbri-service-...`, `telemetry-...`,
`ffb-...`, and `wheelbri-shim-...` or `wheelbri-driver-...`) with the game, Target, Mode, date and what the wheel,
pedals and buttons did.
