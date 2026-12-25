# WheelBri user guide

How to set up your rig, map it to a Target (the wheel games see) and play. Installing: [install.md](install.md). Everything WheelBri
can do on one page: [capabilities.md](capabilities.md). Per-game notes: [games.md](games.md).

- [Set up your rig](#set-up-your-rig)
- [Map it to the Target](#map-it-to-the-target)
- [Change the mapping while you play](#change-the-mapping-while-you-play)
- [Play](#play)
- [Shadow view](#shadow-view)
- [Games tab](#games-tab)
- [Linux and the Steam Deck](#linux-and-the-steam-deck)
- [Force feedback](#force-feedback)
- [Logs](#logs)
- [Command line](#command-line)
- [Troubleshooting](#troubleshooting)

Two choices decide how WheelBri works:

- **Target**: the wheel games see. **G920** (default) and **G923** for modern games; **G25** and **G27** for
  older ones, or games whose presets know only those; **RGT** and **TMX** (Thrustmaster) for games with a preset for
  them. Which to pick, and each one's buttons: [targets.md](targets.md)
  ([G920](target-g920.md), [G923](target-g923.md), [G25](target-g25.md), [G27](target-g27.md), [RGT](target-rgt.md),
  [TMX](target-tmx.md)).
- **Mode**: **Virtual** creates the Target as a virtual wheel every game sees and hides your rig while WheelBri runs;
  use it unless a game needs otherwise. **Shim** puts a `dinput8.dll` next to one game, for older DirectInput games.
  On a Windows too old for Virtual's driver there is no Virtual button: Shim is locked, and its hover text says why.
- **The gear** after the Mode buttons (Mode Virtual): which force feedback driver plays the virtual wheel's effects.
  Amber: the Target maker's own driver (G HUB's for the G920 and G923; G HUB's older-wheel one for the G25 and G27, in
  the Logitech order; Thrustmaster's for the RGT, in 64-bit games only, and for the TMX). Grey: Windows' driver. Its hover text says
  which, and for the G923 whether G HUB's TrueForce files are there.

The tabs are along the bottom: Rig, Mapping, Live, Games, Logs (keys R, M, S, G, L; **B** puts Mapping and Live side by
side), with the status and **Start** / **Stop** at the right. Point at any button to see what it does. Every change is
saved at once; on the Rig tab **Undo** goes back one change at a time. On Mapping, the light left of **Default** is
green for WheelBri's mapping, violet for your own, and blinks red when a change could not be saved (point at it to see
why). The first time, the app opens on the Rig tab; once you have a
rig, on Mapping. Start shows the Logs while the session comes up, then Live; a game with a profile opens the Games tab
on it when it starts.

## Set up your rig

![Rig tab: a Moza R3 with its axes and buttons named](images/rig-base.png)

1. With **Detect** on, touch a control: turn the wheel, press a pedal **all the way**, press a button. Its popup opens.
2. Give it a **Name** and pick what it **is** (Steering, Throttle, Brake, Clutch, a button...), then **OK**.
3. Repeat for every control you use, and name each device.

![The popup for an axis](images/rig-axis-mapping.png)

![The popup for a button](images/rig-button-mapping.png)

What a control **is** maps it by itself on every Target: Steering, the pedals, the D-pad, **A**, **B**, **X**, **Y**,
the paddles (on the G25 and G27, A B X Y go on the shifter's black buttons) and the gears, **Gear 1** to **Gear 7**
and **Reverse**, on the Target's shifter (the Logitech Targets have 6 gears and R: Gear 7 maps nowhere). Each belongs to one control: a choice
underlined in amber is another control's already (point at it to see whose), and picking it moves it here. Every other
button you map yourself.

Once a device has named controls, the unnamed ones fold into one line; **Show all** / **Named only** switch. Buttons
past 63 (a Moza base reports 128: its shifter's gears are 112-119) fold until named; with Detect on, shift into a gear
to name it.

The device with Steering is the wheel and plays the force feedback. WheelBri has no dead zones: set those, and the
wheel's rotation, in the wheel's own software. For a game with a dead zone of its own, see
**Anti-dead zone** below.

## Map it to the Target

![Mapping tab with Target G923, TrueForce on](images/mapping-base.png)

1. Pick the **Target** and **Mode** at the top (fixed while running; the rest can change while you play:
   [Change the mapping while you play](#change-the-mapping-while-you-play)). When the page is taller than the
   window, everything under the top rows scrolls: mouse wheel, Page Up / Page Down, Home / End, or the bar at the
   right. If a change is not taken, the reason shows in red next to **MAPPING** (point at it for all of it).
2. Check each axis, D-pad direction and button comes from the right control. Click a source to change it: move the
   control on your rig, or type to find it. **RIG** next to a source means it comes from the Rig tab. Greyed sources
   are used elsewhere (point at one to see where); clicking one moves it here.

   ![Picking what drives Steering](images/mapping-axis.png)

   ![Picking what drives a button](images/mapping-buttons.png)

3. Tick **Invert** for a pedal that reads pressed at rest (never automatic).
4. The blue **+** at the end of a button's row adds more controls that activate it (up to 8), e.g. a handbrake lever:
   it activates the button past the point you set, from 0% (as soon as it moves) to 100% (only at its end). They show
   as **or ...** in the row; click one to change them.
5. Set **Steering rotation** to the game's full lock, and your wheel's software to **the same number**.

**Combined pedals** (every Target but the RGT, off by default): throttle and brake on one axis, the throttle's, resting in the
middle; the brake's axis rests in the middle. As Logitech's "Report Combined Pedals", for old games that read them so
(NFS Underground, Most Wanted: their menus scroll by themselves otherwise). Those games have it on by themselves
(Games tab); turn it on here only for another such game. Pressing both pedals cancels out. A game that reads
them apart (ACC) sees throttle and brake both half pressed at rest.

**Anti-dead zone** (every Target, 0 = off by default): for games that ignore the first part of the turn each way
(old NFS games). As soon as the wheel leaves the centre, the game gets this much steering (0 to 50%), and the rest of
the turn is scaled to fit, so full lock stays full lock. Set it at or just under the game's dead zone: above it, the
car twitches as the wheel crosses the centre. Best set per game (Games tab). The Live tab shows the steering the
game gets.

**G25 and G27 only:**

- **Centring spring**: that wheel's own spring to the centre on top of the game's forces, 0 to 100% (off by default).
  For games that send no centring of their own, such as Race Driver: GRID.
- **Order**: how the game numbers the buttons. **Logitech** (default) for games of that era; **Native** for
  newer games' presets, such as ACC's. Each order has its own mapping. The first Native mapping starts as a copy of
  the other with its buttons in amber: their numbers changed, so check them against the game; **Got it** clears the
  marks. On Windows, with G HUB installed, Logitech also means Logitech's own force feedback driver, as a real G25 or
  G27 had; Native, or Logitech without G HUB, Windows' ([G25](target-g25.md#force-feedback)).

**G25 only:**

- **SHIFTER**: as the G25 shifter's dial. **H-pattern** (default): the gears as mapped. **Sequential**: the buttons
  mapped to **Shifter +** and **Shifter -** (Buttons, SHIFTER) press Gear 1 and Gear 2, and the gears press nothing.
  The button mapped to **Mode switch** flips it while running; it stays as you left it, saved for the next Start
  ([G25](target-g25.md#sequential-mode)).

**G923 only:**

- **TrueForce** (Windows, Mode Virtual): **On** gives the virtual G923 TrueForce, as a real one: games that use it
  (ACC, DiRT Rally 2.0) send their force through it. **Off**: a G923 without it, whose games send their effects one by
  one, as to a G920. On needs Logitech G HUB installed (it need not run); without it On is greyed and says so. Takes
  effect at the next Start. More below, under force feedback, and in [target-g923.md](target-g923.md#trueforce).

**RGT only** (instead of Combined pedals; all used at once, while running too):

- **AXES**: what the RGT's pedal axes report, as the real wheel's mode switch. **5** (default): each pedal and lever
  on its own axis. **3**: brake and throttle on their own axes, each with its lever. **2**: throttle and brake on one
  axis. The table: [target-rgt.md](target-rgt.md#axes).
- **PEDAL SET**: as the real pedal base's switch. **Clutch** (default): the clutch pedal on Slider 0, the levers not
  reported; always 5 axes, so 2 and 3 are greyed. **Levers**: the two levers instead of the clutch.
- **Left lever**, **Right lever**: two more axis rows. Map them yourself (the Rig never does). With Levers, Start
  waits until both are mapped, and their rows show in amber until then; picked while running, the running axes and
  pedal set stay until both are mapped. The rows the pedal set does not report are
  greyed: the clutch's with Levers, the levers' with Clutch.
- **Centring spring**: as the G25's above. The RGT's **Force** button (Buttons, FORCE) switches it off and on while
  running; the next Start keeps it as you left it.
- With Thrustmaster's own driver installed, the gear after the Mode buttons is amber: it drives the virtual RGT's force
  feedback, in 64-bit games only ([target-rgt.md](target-rgt.md#force-feedback)).

**TMX only** (both used at once, while running too):

- **PEDAL MODE**: as the real wheel's MODE button (held 2 seconds; its light red when normal, green when swapped).
  **Normal** (default); **Swapped**: the game gets the clutch as the throttle and the throttle as the clutch.
  Thrustmaster says to keep it normal with the T3PA pedals.
- **Centring spring**: as the G25's above.
- **Force feedback:** use it without Thrustmaster's software (Windows' driver: full force). Thrustmaster's own driver
  works once its files are copied into place by hand; the gear after the Mode buttons is then amber, and its force is
  about half. Its package installed without those files: the gear stays grey, Start warns, and games get no force
  feedback until you copy them or remove its entries. Steps: [target-tmx.md](target-tmx.md#force-feedback).

The Target's buttons show **the numbers the game uses**: from 1 in Logitech order (as `joy.cpl` and games count), from
0 in Native (`joy.cpl` shows those one more). To see which one the game gets, use the [Shadow view](#shadow-view)
on the Live tab while running. Each Target's buttons: [targets.md](targets.md).

**Default** goes back to WheelBri's mapping.

## Change the mapping while you play

The Mapping tab stays the editor while WheelBri runs. Every change is saved as you make it, and the running session
uses it at once: no Stop and Start. That is every button and its extra controls, the axes, Steering rotation,
Combined pedals, Anti-dead zone, Centring spring, the RGT's AXES and PEDAL SET, the TMX's PEDAL MODE and the G25's
SHIFTER. Target,
Mode, Order and TrueForce stay as Start set them (each means another device or button numbering for the game), and
Default waits for Stop. What you change stays saved for the next Start.

- **Live** (**S**), next to Mapping, shows the session at work: the [Shadow view](#shadow-view) or List, and the
  game's [force feedback](#force-feedback). It is greyed until Start. Change something on Mapping, then look at Live.
- **Side by side** (**B**, or the button on Live): the editor left and Live right, in one window. The window lays out
  two pages wide, so text is smaller: best maximised or full screen. Other tabs use the whole window; **B** again goes
  back. It is remembered.

  ![Side by side, maximised: the Mapping tab and the Shadow view](images/live-side-by-side-shadow.png)

  ![Side by side, maximised: the Mapping tab and the List view](images/live-side-by-side-list.png)
- **Steering rotation**: the editor's slider or a preset. WheelBri still passes the wheel through 1:1: set the same
  number in your wheel's own software. The virtual wheel reports the new rotation at once
  (whether a running game reads it again is up to the game); a game file's rotation changes at its next **Save to
  file**.

Waits for the next Start (the log says so): a source on an accessory the session did not open, and anything edited by
hand outside the Mapping tab (target, ports, `[buttons] order`, `[ffb]` but its centring spring). Running with
WheelBri's default mapping, your first change makes your own mapping, and the session uses it from then on.

## Play

Press **Start** before the game, and **Stop** when done. Start the game only once the status says **Running**: by
then everything is ready. On Linux the game's Steam launch option does this for you
([Linux and the Steam Deck](#linux-and-the-steam-deck)).

The bar next to Start shows the Target, the Mode and, in Mode Shim, the game, in amber when the game does not support
the Target. When Start is greyed out, the status next to it says why; click the greyed Start to list what is left (in
red).

**Mode Virtual**

1. Close the wheel maker's software if it holds the wheel.
2. Press **Start**. On Windows the wheel reconnects once to hide it from games (don't unplug anything). If a program
   has the wheel open and will not let go (often a web browser: Firefox opens every game controller), Start
   reconnects the wheel's USB port, as if it were unplugged, and the program loses it. Only if the USB hub cannot do
   that does Start fail, naming the program: close it and press Start again.
3. Start the game and pick the Target's wheel in its controller settings. On Linux the game still sees your rig too,
   unless it starts with WheelBri's launch option ([Linux](#linux-and-the-steam-deck)).
4. **Stop** reconnects the wheel unhidden.

**Mode Shim**

1. On the Games tab, add your games: pick one and press **Choose folder...** (or **Add game...** for one WheelBri does
   not know), and choose the folder with its `.exe`.
2. Press **Start**. Each listed game gets the right shim (32 or 64-bit, next to the Ultimate ASI Loader if present).
   Another mod's `dinput8.dll` (a Widescreen Fix, ReShade) is chained, never overwritten: it is renamed to
   `dinput8-chain.dll`, the shim goes in its place and hands DirectInput on to it, so the mod keeps working. **Remove
   shim** gives it its name back. An old Ultimate ASI Loader (a Widescreen Fix from July 2023) is renamed
   to `d3d9.dll` instead. Only a mod built for the other processor than the game is left alone (that game is left
   out), or an old ASI Loader when `d3d9.dll` is taken.
3. Start the game and pick the Target's wheel. If it runs 2 minutes without a word from the shim, WheelBri warns you:
   check its folder on the Games tab and restart the game.
4. At **Stop**, choose whether to delete the shims from the games' folders.

**Hot swap** (Games tab, on by default): changing the Target in Mode Shim updates every game folder with the shim;
restart a running game to get it. With a wheel that is not a Moza, set `source_vid` in the game folder's
`wheelbri-shim.ini` to your wheel's vendor id (the first 4 characters of its `vid:pid` in the Rig tab). Do not use
both Modes for one game.

## Shadow view

While WheelBri runs, the Live tab (**S**) shows the Target as the game sees it: a drawing modelled on the real wheel,
with its pedals and shifter, every control lit while the game gets it pressed. It shows what the game
receives after your mapping, so it is the place to check a mapping in action.

![The Shadow view with Target G923, running](images/live-shadow-view.png)

- **Buttons** light while pressed. On each is its number as the game counts it (from 1 in Logitech order, from
  0 in Native); on the G920 and G923, what is printed on the real button instead (A B X Y, LSB / RSB, View, Menu,
  Xbox, the G923's + and -), and nothing on their paddles.
- **Beside each button**: the label you gave its control in the Rig tab, or the wheel's own name (Red 2, a gear) when
  the control has none.
- **Faint** controls have nothing mapped to them: the quick way to spot what is left to map.
- **Steering**: an arc round the rim grows as you turn, reaching its end at full lock; a mark shows where the rim's top
  is.
- **Pedals** fill as you press them; the **D-pad** lights its arms.
- **RGT levers**: their tabs behind the rim fill as you move them, with what drives each beside it; with PEDAL SET
  Clutch they are faint and say "off: Clutch".
- **Shifter**: the knob sits in the gear the game sees engaged (G25 and G27 with their button panel; G920 and G923
  with the Driving Force Shifter's gate).
- **G923 dial**: its left or right teeth light as it turns.
- **Pressed now**, on the right: every control pressed at this moment, as "your control -> the Target's".

**Shadow** / **List** in Live's header (or **S** again) switch views; right of them, **Side by side**
([Change the mapping while you play](#change-the-mapping-while-you-play)). **List** shows every axis of your rig as
it reads them, next to what the Target reports, and only the mapped buttons (the Target's and the rig's), with **Last
pressed** naming the Target's button you pressed last and what drives it ("G920 7 Menu <- Rig 35 Start"). Use it when a
control does nothing in the Shadow view: Last pressed also names an unmapped button, so List shows whether the rig sees
it at all.

![The List view with Target G923, running](images/live-list-view.png)

## Games tab

![Games tab, Axes and buttons sub-tab, nothing changed yet](images/games.png)

Values for one game at a time, kept per Target. A few games have a built-in profile applied while they run (NFS 2015,
NFS Payback, NFS Unbound); built-in profiles work with **Target G920 only**, your own values with every Target. NFS
Heat is recognised too: it has no values, only a warning when the Target is the G923.

1. Pick the game on the left. Tags show what is in its folder (`shim g920`, `+ASI` next to the ASI Loader, `+mod`
   chained to another mod, `no shim`, `other mod`: **Chain mod** chains it now, `old ASI`: Start renames it to
   `d3d9.dll`), `! not G923`
   when the game does not support the Target, `running` for the one WheelBri sees now. **Add game...** picks a game's
   `.exe` and names it after its folder; the game is its `.exe`'s full path, so games whose `.exe` shares a name (`speed.exe`) stay apart; one with a built-in profile gets its own copy of it. A name shown twice is marked **! not unique**: rename that game's folder. **Remove** takes one you added off the list (its files stay). Its **FOLDER** row: **Put shim** (or **Chain
   mod**), **Remove shim**, and **Forget folder** to drop the folder WheelBri knows for it.
2. Set its sub-tabs; **Default** goes back to the profile's or the Mapping tab's value (yours show in violet):
   - **Axes and buttons**, the axes first: steering rotation; **Anti-dead zone** (click the % to type it); per
     pedal, the axis the game reads and Normal /
     Inverted; **Combined** pedals for this game. In Mode Virtual pedals can only be swapped among the Target's own
     pedal axes.

     ![Throttle moved to another axis for this game; the amber note: in Mode Virtual only for Mode Shim](images/games-axis-remapping.png)

     Then the buttons: only the ones you change for this game; **Remove** gives one back to the Mapping tab.

     **Add button...** asks which Target button to change and adds its row, starting from the Mapping tab's values.
     Click its **this game** field to pick its control, or its **secondaries** field to add controls that activate it
     too (buttons, or a lever past a point, up to 8). Any control works, even one the Mapping tab uses elsewhere. A
     game's secondaries replace the Mapping tab's for that button; **Mapping tab's** in either popup follows the
     Mapping tab again.

     ![Picking the Target's button](images/games-buttons-selection.png)

     ![Picking the control for it in this game](images/games-buttons-remapping.png)

     ![Its secondaries: here the brake pedal past 86% presses it too](images/games-buttons-secondary-remapping-done.png)

     The row shows the Mapping tab's values and this game's; what is this game's own is in violet.

     ![A button changed for this game](images/games-buttons-remapping-done.png)

   - **Game file** (NFS Unbound): writes the game's hidden wheel settings with **Save to file** (game closed).
     Race Driver: GRID: sets of lines put into the game's own files and taken out again with **Add to file** /
     **Remove from file** (game closed; the original kept as `.before-wheelbri`): its replay controls on the wheel,
     and, with Target RGT, its friction for the RGT ([games.md](games.md#race-driver-grid)).
     Each set is a table: the game's action, the Target's button the line adds (**Wheel**), what drives that button
     now (**Rig**; amber **not mapped** means the line does nothing until you map it) and the key that still does it;
     a green dot when the line is in the file. A row's hover gives what it does and the line itself.

Values apply at once, even while the game runs. Pedal axes in Mode Shim and new games apply at the next Start.

## Linux and the Steam Deck

Installed as in [install.md](install.md#linux-and-the-steam-deck). First the app, once; then a launch option for each
game.

### 1. Set up in the app

In Desktop Mode, in a terminal, with the Target the game will see:

```bash
~/wheelbri/bin/wheelbri --target g25 --mode virtual
```

Name your controls in the Rig tab and check every axis in the Mapping tab: Linux numbers them differently from Windows,
where WheelBri's default mapping was made. Each change is saved at once, one mapping per Target. `--target` and
`--mode` are always needed; [the other options](#the-app) set the Target's settings.

### 2. The game's launch option

In Steam, the game's **Properties > Launch Options** (with your own home folder if it is not `/home/deck`):

```
/home/deck/wheelbri/wheelbri.sh --target g25 --mode virtual %command%
```

It starts WheelBri before the game and stops it when the game ends, in Game Mode too. The app need not run.

| Launch option | What the game gets |
|---|---|
| `wheelbri.sh %command%` | the Target, its settings and your mapping as the app has them; Mode Virtual |
| `wheelbri.sh --target g25 --mode virtual %command%` | the G25 with your G25 mapping; every setting left out is [its default](#the-app), whatever the app has |
| `wheelbri.sh --target g25 --mode virtual --centring-spring 50 %command%` | the same, with a centring spring of 50% |
| `wheelbri.sh --target g920 --mode shim %command%` | the G920 through the shim, for older DirectInput games |
| `wheelbri.sh --target tm_rgt --mode virtual --rgt-pedals levers-5 %command%` | the RGT with its two levers (map both first) |
| `wheelbri.sh --target tm_tmx --mode virtual --steering-rotation 540 %command%` | the TMX at 540 degrees |

A launch option changes nothing in the app: its settings are for that run. With `--target`, it alone sets them, so
changing one in the Mapping tab while the game runs waits for a launch without it; mapped controls and buttons still
reach the game at once.

| Option | Default | What it does |
|---|---|---|
| `--target g25\|g27\|g920\|g923\|tm_rgt\|tm_tmx` | the app's Target, else G920 | The wheel the game sees. |
| `--mode virtual` or `--virtual` | yes | Mode Virtual: `wheelbri-uhid` creates the virtual wheel; the game reads it raw (Proton's `PROTON_ENABLE_HIDRAW`) and your rig is hidden from it. A WheelBri shim left in the game's folder is taken out first. |
| `--mode shim` or `--shim` | | Mode Shim: puts `dinput8.dll` (32 or 64-bit, as the game's `.exe`; `dinput8Hooked.dll` next to the Ultimate ASI Loader) and `wheelbri-shim.ini` into the game's folder before it starts and takes them out after. Another mod's `dinput8.dll` is chained (as Start in the app does) and given back after; one built for the other processor is refused. |
| `--steering-rotation`, `--combined-pedals`, `--centring-spring`, `--button-order`, `--g25-shifter-mode`, `--rgt-pedals`, `--tmx-pedals` | with `--target`: [their defaults](#the-app); without it, or with `--config`: as saved | The Target's settings, as the app's own options. (`--g923-trueforce` is for Windows.) |
| `--config FILE` | your saved mapping for the Target (`~/.config/wheelbri/configs/my-<target>.ini`), else WheelBri's default | The mapping to use. |
| `--hide VID/PID[,VID/PID...]` | every device of your rig (Rig tab) | Devices hidden from the game in Mode Virtual, e.g. `--hide 0x346E/0x0005` for a Moza R3. Steam's own pad is never hidden. |
| `--game-folder DIR` | the folder of the game's `.exe` in `%command%`, else its Steam install folder | Where `--shim` puts the shim. Needed when the game starts through a launcher that hides the real folder. |
| `--keep-shim` | | Leaves the shim in the game's folder after the game ends (for testing). |
| `--ui` / `--no-ui` | window only when run from a terminal | Shows the WheelBri window while the game runs, or not. |
| `--log-level warn\|info\|debug\|trace` | the app's Logs tab Level, else the mapping's | How much the service, `wheelbri-uhid` and the shim log while the game runs. |
| `--help` | | Prints these options. |

A mistake in the options (a wrong value, one the Target does not have) is said on screen, and the game does not start.

### With the app running

If the app (Start) or `wheelbri-service` already runs a session, the launch option uses it and leaves it running: the
Target and settings are then the session's, not the launch option's. **Keep the launch option all the same.** On Linux
nothing hides the rig for the whole system as WheelBri's driver does on Windows: the launch option hides it from that
one game. Without it the game lists both the Target and your rig.

### When it does not start

It says why on screen, in Game Mode too, and in `~/.local/state/wheelbri/wheelbri-sh.log`:

- **The wheel is not connected** (it waits 10 s for it): plug it in and start the game again.
- **WheelBri's system setup is missing** (a SteamOS update removes it): in Desktop Mode run
  `~/wheelbri/install-udev-rules.sh` again.
- **A launch option it cannot use**: correct it as the message says.

### Also good to know

- In both Modes it hides from the game any keyboard or mouse that has a part Linux takes for a joystick (e.g. a
  Keychron's "System Control"): Wine lists it as a game controller, and NFS 2015 then takes it instead of the wheel.
  The keyboard still types.
- Without `%command%`, from a terminal, it starts WheelBri with its window and waits for Enter or Ctrl+C. Logs:
  `~/.local/state/wheelbri/`.

## Force feedback

**Set the strength in your wheel's own app**, once for every game (Fanatec's tuning menu, Simucube
True Drive, Thrustmaster's control panel, Logitech G HUB), and per game in the game's own settings. WheelBri passes on
all the game asks, through safety limits: no sudden jumps, a push left unchanged for 2 s (a loading screen) fades out,
forces stop when the game goes quiet, and a value that is not a force plays nothing. If WheelBri itself is closed by
force or crashes, the wheel ends its forces by itself within 0.4 s, a slow vibration within 1.2 s (Windows; on Linux
the system stops them).

The Live tab (**S**) shows a running game's force feedback, per kind of effect (steering force, vibration, centring
spring, damper, friction, inertia): what the game asks in blue, what reaches the wheel in green. In the Shadow view
it is in the right column, in List at the bottom. Both moving while the wheel feels nothing points at the wheel's own
app; both empty, the game sends no force feedback.

A few settings for every game are in `[ffb]` in your mapping file (press Start again after a change):
`%LOCALAPPDATA%\wheelbri\configs\my-<target>.ini` (Windows), `~/.config/wheelbri/configs/my-<target>.ini` (Linux).

| Setting | Default | |
|---|---|---|
| `invert` | false | `true` if forces pull the wrong way |
| `game_effects` | true | `false` turns game force feedback off |
| `centring_spring` | 0 | G25 and G27: their centring spring, 0 to 100% |
| `ignore_lone_full_push` | true | a full push with no other forces for 2 s plays as none (Race Driver: GRID) |
| `max_slew_per_second` | 50 | how fast a force may change, full scale per second; 1 to 50: lower only softens hits |
| `frozen_force_s` | 2 | a push left unchanged this long fades out; 0.5 to 60 s: it cannot be turned off |

The two safety values can only be made gentler than the defaults; anything else is reported in the log and the
default kept.

**TrueForce** (Target G923, Windows, Mode Virtual): the Mapping tab's **TrueForce** switch, under Target, off by
default. On, games that use Logitech's TrueForce (ACC, DiRT Rally 2.0) send their force through it, as to a real G923:
for ACC the path closest to the real wheel. Off, their force comes as effects through Logitech's force feedback
driver, which works too. A game that uses DirectInput alone is not changed by it. It needs Logitech G HUB installed
(not running). The command-line service reads `[emulator] trueforce` from the config instead; the app's switch wins,
and starts from that line the first time. More: [target-g923.md](target-g923.md#trueforce),
[ACC](games.md#assetto-corsa-competizione).

To test the wheel, press Stop and run (Windows, Command Prompt):

```
"C:\Program Files\WheelBri\wheelbri-service.exe" --ffb-test --config "%LOCALAPPDATA%\wheelbri\configs\my-g920.ini"
```

Linux:

```bash
~/wheelbri/bin/wheelbri-service --ffb-test
```

## Logs

![Logs tab](images/logs.png)

The **Logs** tab shows what every part of WheelBri does; **O** opens the folder (`%LOCALAPPDATA%\wheelbri\logs` or
`~/.local/state/wheelbri`). Every Start begins new files, numbered (`wheelbri-service-<date>-<NN>.log` with its
`telemetry-*` and `ffb-*`): one number per session. Logs older than 2 days are deleted.

To report a problem: set **Level** to debug, repeat it, press Stop, and send that run's files with the Target, Mode,
game and what you saw. Set Level back to warn afterwards.

## Command line

### The app

`wheelbri` (`wheelbri.exe`, `~/wheelbri/bin/wheelbri` on Linux) started from a command prompt needs the Target and
the Mode; without them it does not start and says what is missing:

```
wheelbri --target g25 --mode virtual
```

| Option | Values | Without a value | Left out | Targets |
|---|---|---|---|---|
| `--target` | `g25`, `g27`, `g920`, `g923`, `tm_rgt`, `tm_tmx` | an error | an error | |
| `--mode` | `virtual`, `shim` | `virtual` | an error | all |
| `--steering-rotation` | 90 to 900 degrees; RGT: 90 to 270 | the most: 900; RGT: 270 | the most | all |
| `--combined-pedals` | none | on | off: separate pedals | all but the RGT |
| `--centring-spring` | 0 to 100 percent | 100 | off | G25, G27, RGT, TMX |
| `--button-order` | `logitech`, `native` | `logitech` | `logitech` | G25, G27 |
| `--g25-shifter-mode` | `h-pattern` (`h`), `sequential` (`s`) | `h-pattern` | `h-pattern` | G25 |
| `--g923-trueforce` | none | on; Windows, Mode Virtual, with Logitech G HUB installed | off | G923 |
| `--rgt-pedals` | `clutch`, or the two levers with 5, 3 or 2 [axes](target-rgt.md#axes): `levers-5`, `levers-3`, `levers-2` (map both levers first) | `clutch` | `clutch` | RGT |
| `--tmx-pedals` | `normal`, `swapped` (the throttle and the clutch trade places) | `normal` | `normal` | TMX |

The command line says it all: what it leaves out is the default, not what the Mapping tab had. The app **saves** these
settings as the Mapping tab's, so a centring spring of 50% is off after a start without `--centring-spring`; your
mapped controls stay as they are. It prints what it starts with. A wrong value, or an option the Target does not have,
is an error that says what is allowed. Gears, the handbrake and the Xbox button have no option: map them in the app.
You still press Start. Opened with a click (a shortcut, the Start menu), the app starts as you left it.

### The service

`wheelbri-service` (`wheelbri-service.exe` in the install folder, `~/wheelbri/bin/wheelbri-service` on Linux) runs a
session without the app; `--help` prints this list. Stop the app first: one session at a time.

| Option | What it does |
|---|---|
| `--config FILE` | the mapping to use (default: WheelBri's built-in one, Target G920) |
| `--list` | lists the game controllers it sees, then exits |
| `--mapped-accessories` | prints the Target's accessories the mapping uses (`TH8A,TSS`; empty: none), then exits |
| `--print` | shows each control's raw and mapped value live |
| `--ui` | a window showing the session (no editor) |
| `--ffb-test` | plays a short, gentle force feedback sequence on the wheel, then exits |
| `--virtual-wheel` | Mode Virtual: the virtual wheel for every game, your rig hidden; `--no-hide` leaves it visible |
| `--unhide` | after a crash: makes the rig visible to games again, then exits (Administrator on Windows) |
| `--stop-file FILE` | stops cleanly when FILE appears |
| `--old-files delete\|archive\|keep` | logs older than 2 days: deleted (default), compressed or kept |
| `--target`, `--mode` and [the app's other options](#the-app) | the Target's settings for this run, over `--config FILE`'s (with `--target-defaults` the ones left out are the defaults); `--check-options` only checks them |
| `--log-level LEVEL` | trace, debug, info, warn, error, critical or off, instead of the mapping's `[logging] level` (the file is not changed) |
| `--app` | the app's window with Start / Stop (what `wheelbri` runs); takes the app's options, `--target` and `--mode` too |

`--prepare-hide` is for the installer, `--virtual-wheel-outside` for `wheelbri.sh`, `--telemetry-tab` and `--ffb-tab` for development. Log detail per part:
`SPDLOG_LEVEL="info,service.ffb=debug"` before the command.

## Troubleshooting

Check the Logs tab first: a failed Start says why, in red.

| Status | What to do |
|---|---|
| `NO RIG` / `NO WHEEL IN THE RIG` | Name your controls in the Rig tab. |
| `NO MAPPING` | Map the Target in the Mapping tab. |
| `NOT CONNECTED: <names>` | Switch on or plug in those devices. |
| `WHEEL LOST` | A device was unplugged or switched off: plug it back in. |
| `GAME NOT USING WHEEL` | The game drives from a gamepad or keyboard: see below. |
| `GAME FFB OFF: ALT-TAB` | Alt+Tab out of the game and back. |
| `NFS 2015: RESET ITS WHEEL CONTROLS` | Reset the game's wheel controls to default. |
| `HELPER NOT INSTALLED` (Windows) | Win+R, `services.msc`, start "WheelBri Helper", or run the setup again. |

**The game sees no wheel.** Press Start *before* the game and wait for `Running`. Mode Shim: the game's FOLDER on the
Games tab must say "shim in place"; with a non-Moza wheel check `source_vid`. Also see the game in
[games.md](games.md).

**The game sees two wheels.** Mode Virtual: close the wheel maker's software and the game, replug the device, Start
again. Mode Shim hides nothing: pick the Target's wheel.

**The game drives from a gamepad or keyboard.** Close the game, unplug the gamepad, start the game again and pick the
Target's wheel.

**No force feedback, but the wheel works.** Alt+Tab if the status says so; check force feedback is on in the game and
the wheel's software and `game_effects = true`; try `--ffb-test`.

**The pedals are wrong.** Check their sources on the Mapping tab and press each: one pressed at rest needs **Invert**.
One that does not reach 100%: set its range in the pedals' own software.

### Windows

**The rig stays hidden after a crash.** Press Start and Stop once. Still hidden with WheelBri closed: run from an
Administrator Command Prompt:

```
"C:\Program Files\WheelBri\wheelbri-service.exe" --unhide
```

**The app does not start on Windows 8.1.** The Universal C Runtime (KB2999226) is missing: run the setup again
(it installs it), or install KB2999226 with Windows Update, and restart.

### Linux

**`wheelbri-uhid` stops with `Permission denied` on `/dev/uhid`.** Run `install-udev-rules.sh`, log out and in. With
`No such file`: `sudo modprobe uhid`.

**The game sees no wheel.** Put `PROTON_LOG=1 WINEDEBUG=+hid,+dinput` before the launch option and look for the
Target's id (G920: `046d:c262`) in `~/steam-<appid>.log`.

**Two wheels in the game.** Save the rig in the Rig tab (only its devices are hidden), or pass `--hide 0x346E/0x0005`.

**`--shim` refuses ("another mod's, built for the other processor").** That mod's `dinput8.dll` cannot run in the
game anyway: remove it, or use Mode Virtual.
