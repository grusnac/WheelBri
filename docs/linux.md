# Linux and the Steam Deck

Everything about WheelBri on Linux: install it, set it up, play, fix it. The app itself (every tab) is in the
[user guide](user-guide.md); what each game needs, in [games.md](games.md). Tested on a Steam Deck; what works is in
the [README](../README.md#status).

- [In short](#in-short)
- [Install](#install)
- [1. Configure in the app](#1-configure-in-the-app)
- [2. Play](#2-play): [with the app](#with-the-app-recommended) or
  [with the launch option alone](#with-the-launch-option-alone)
- [Launch options](#launch-options)
- [Game Mode](#game-mode)
- [Mode Shim](#mode-shim)
- [Troubleshooting](#troubleshooting)
- [Files and logs](#files-and-logs)
- [Upgrade and uninstall](#upgrade-and-uninstall)

## In short

1. **Configure once in the app**: your rig and the mapping. Only the app can do this.
2. **Give each game a launch option** in Steam. It hides your real wheel from the game, so the game sees only the
   Target. Every game needs it, also when the app runs.
3. **Play**, one of two ways. They are separate: the app opens as you left it; the launch option alone, made for Game
   Mode where the app's window is out of reach, says everything itself and starts from the defaults:

| | With the app (recommended) | Launch option alone |
|---|---|---|
| Launch option | `~/wheelbri/wheelbri.sh %command%` | `~/wheelbri/wheelbri.sh --target g920 --mode virtual %command%` |
| Before the game | open the app, press **Start** | nothing: the app stays closed |
| Who runs the virtual wheel | the app, until you press **Stop** | the launch option, until the game ends |
| Target and its settings | the app's | the launch option's; what it leaves out is the default |
| Rig and mapping | the app's | the ones saved in the app for that Target |
| Good for | Desktop Mode, changing things while you play | Game Mode, once everything is set up |

## Install

Needs an x86-64 system with glibc 2.39 or newer (`ldd --version`); for an older one, or on the Deck if you like,
[build it](building.md#linux). On the Steam Deck, do this in Desktop Mode, in Konsole.

1. Download `wheelbri-linux-x86_64.tar.gz` from the [releases](https://github.com/grusnac/WheelBri/releases) and
   unpack it into your home folder (it makes `~/wheelbri`):

   ```bash
   tar -xzf wheelbri-linux-x86_64.tar.gz -C ~
   ```

2. Run the system setup, once per machine. It uses `sudo`: on a Deck without a password, set one with `passwd` first.

   ```bash
   ~/wheelbri/install-udev-rules.sh
   ```

   It adds you to the group `wheelbri`, the only one that may create the virtual wheel (`/dev/uhid`), lets games open
   that wheel and lets WheelBri read your rig.

3. Log out and in, or restart the Deck.

4. Moza R3: force feedback needs the kernel's `hid-universal-pidff` (Linux 6.15 or newer). This prints its details
   when it is there:

   ```bash
   modinfo hid-universal-pidff
   ```

**After a SteamOS update** run `install-udev-rules.sh` again: the update removes the system setup. No logging out this
time. The launch option says so on screen when it is missing.

## 1. Configure in the app

**This comes first, whichever way you play.** The launch option has no way to set up a rig or map a control: it uses
what the app saved. Without it, nothing is hidden from the game, and WheelBri's default mapping does not fit, because
Linux numbers a wheel's axes differently from Windows, where that mapping was made.

Open the app in Desktop Mode and pick the Target you want games to see ([which one?](targets.md#which-one)):

```bash
~/wheelbri/bin/wheelbri
```

1. **Rig tab**: touch each control and say what it is ([how](user-guide.md#set-up-your-rig)).

   ![Rig tab](images/rig-base.png)

2. **Mapping tab**: move the wheel and every pedal and check each axis; map the other buttons
   ([how](user-guide.md#map-it-to-the-target)).

   ![Mapping tab](images/mapping-base.png)

Changes are saved at once. **Each Target has a mapping of its own**: to use another Target later, pick it in the app
and check its mapping once.

The app opens as you left it. Started with `--target`, a Target setting you leave out goes back to
[its default](user-guide.md#the-app); your mapped controls stay as they are.

## 2. Play

Set the launch option in Steam: the game's **Properties > Launch Options**.

### With the app (recommended)

The app runs the virtual wheel; the launch option only hides your real wheel from the game.

```
~/wheelbri/wheelbri.sh %command%
```

1. Open the app, check the Target and that the Mode is **Virtual**, press **Start** and wait for **Running**.
2. Start the game and pick the Target's wheel in its controls.
3. Change the mapping while you play, if you like: it reaches the game at once. The Live tab shows what the game gets.
4. After the game, press **Stop**.

- **Leave `--target` out here.** The app's session decides the Target. A launch option that names another one prepares
  the game for a wheel that is not there.
- **To change the Target**: quit the game, press Stop, pick it in the app, press Start. The launch option stays the
  same.
- **Forgot to press Start?** The launch option then runs WheelBri itself, as [without the app](#with-the-launch-option-alone):
  the G920 with every setting at its default, not what you picked in the app. Quit the game, press Start, play again.

### With the launch option alone

The app stays closed. The launch option starts WheelBri before the game and stops it when the game ends.

```
~/wheelbri/wheelbri.sh --target g920 --mode virtual %command%
```

- **It depends on the app's configuration**: it uses your rig and your mapping for that Target, saved in the app. Set
  up each Target you name here [in the app](#1-configure-in-the-app) first.
- **The Target and its settings are not taken from the app.** Left out, the Target is the G920 and a setting is its
  default, so add the ones you use:

  ```
  ~/wheelbri/wheelbri.sh --target g25 --mode virtual --centring-spring 50 %command%
  ```

- It changes nothing in the app: the settings are for that run.
- Close the app's session first (**Stop**): a running one is used instead, with its own Target and settings.

## Launch options

| Launch option | What the game gets |
|---|---|
| `wheelbri.sh %command%` | the app's running session; without one, the G920 with your G920 mapping, every setting at its default |
| `wheelbri.sh --target g25 --mode virtual %command%` | the G25 with your G25 mapping, every setting at its default |
| `wheelbri.sh --target g25 --mode virtual --button-order native %command%` | the same, with the G25's own button order (ACC) |
| `wheelbri.sh --target tm_rgt --mode virtual --rgt-pedals levers-5 %command%` | the RGT with its two levers (map both first) |
| `wheelbri.sh --target tm_tmx --mode virtual --steering-rotation 540 %command%` | the TMX at 540 degrees |
| `wheelbri.sh --target g920 --mode shim %command%` | the G920 through the shim, for older DirectInput games |

Put `~/wheelbri/` in front of each.

| Option | Left out | What it does |
|---|---|---|
| `--target g25\|g27\|g920\|g923\|tm_rgt\|tm_tmx` | `g920` | The wheel the game sees. |
| `--mode virtual\|shim` (or `--virtual`, `--shim`) | `virtual`, whatever the app has | [Mode Shim](#mode-shim) must always be named. |
| `--steering-rotation DEGREES` | 900; RGT: 270 | 90 to 900; RGT: 90 to 270. |
| `--combined-pedals` | separate pedals | Throttle and brake on one axis. Not on the RGT. |
| `--centring-spring PERCENT` | off | 0 to 100. G25, G27, RGT, TMX. |
| `--button-order logitech\|native` | `logitech` | G25, G27. |
| `--g25-shifter-mode h-pattern\|sequential` | `h-pattern` | G25. |
| `--rgt-pedals clutch\|levers-5\|levers-3\|levers-2` | `clutch` | RGT ([its axes](target-rgt.md#axes)). |
| `--tmx-pedals normal\|swapped` | `normal` | TMX: throttle and clutch trade places. |
| `--config FILE` | your mapping for the Target | Another mapping file. |
| `--hide VID/PID[,VID/PID...]` | every device of your rig | What to hide from the game, e.g. `0x346E/0x0005` for a Moza R3. |
| `--log-level warn\|info\|debug\|trace` | `warn` | How much this run logs. |
| `--game-folder DIR` | the folder of the game's `.exe` | Mode Shim: where the shim goes, for a game started through a launcher. |
| `--keep-shim` | | Mode Shim: leaves the shim in the game's folder afterwards (testing). |
| `--ui`, `--no-ui` | a window only from a terminal | Shows WheelBri's live window while the game runs, or not. |
| `--help` | | Prints the options. |

- **With `--config`**, the Target and the settings you leave out are that file's, not the defaults above.
- **While the app's session runs**, only `--mode`, `--hide` and the shim's options count: the rest is the session's.
- **TrueForce** (`--g923-trueforce`) works on Windows only; the G923 works here without it.
- A wrong option is said on screen, and the game does not start.

Without `%command%`, from a terminal, `wheelbri.sh` starts WheelBri with its live window and waits for Enter or Ctrl+C.

## Game Mode

The launch option is all it needs: WheelBri starts with the game and stops with it. Configure in Desktop Mode first,
then name the Target and its settings in the launch option: the app's are not used. When something is wrong, it says
so on screen instead of starting the game.

Steam's own pad is never hidden: the Deck's controls keep working in the game. Leave Steam Input on.

## Mode Shim

For older DirectInput games only ([which](games.md)). The launch option must say it, whatever the app's Mode is:

```
~/wheelbri/wheelbri.sh --target g920 --mode shim %command%
```

It puts `dinput8.dll` (32 or 64-bit, as the game) and `wheelbri-shim.ini` into the game's folder before the game starts
and takes them out after. Another mod's `dinput8.dll` is kept and used too; next to the Ultimate ASI Loader the shim is
named `dinput8Hooked.dll`.

## Troubleshooting

When the game does not start, the reason is on screen and in `~/.local/state/wheelbri/wheelbri-sh.log`.

| What you see | What to do |
|---|---|
| "The wheel is not connected" | It waits 10 s for the wheel. Plug it in, start the game again. |
| The system setup is missing | A SteamOS update removed it: run `~/wheelbri/install-udev-rules.sh` again. |
| "WheelBri cannot use this launch option" | Correct the option the message names. |
| `Permission denied` on `/dev/uhid` | Run `install-udev-rules.sh`, log out and in. `No such file`: `sudo modprobe uhid`. |
| The game lists two wheels | The launch option is missing, or no rig is saved in the app: only the rig's devices are hidden. |
| The game sees no wheel | Playing with the app: press Start before the game, in Mode Virtual, and take `--target` out of the launch option. |
| Wrong pedal or button | Check the mapping of *this* Target in the app; each has its own. |
| A setting or the Target from the app has no effect | They count only while the app's session runs: press Start before the game, or add them to the launch option. |
| No force feedback on a Moza R3 | `modinfo hid-universal-pidff`: it needs Linux 6.15 or newer. |
| `--shim` refuses another mod's `dinput8.dll` | It is for the other processor and cannot run in that game: remove it, or use Mode Virtual. |

Still no wheel in the game: put `PROTON_LOG=1 WINEDEBUG=+hid,+dinput` before the launch option and look for the
Target's id ([list](targets.md); G920: `046d:c262`) in `~/steam-<appid>.log`.

To check the rig without a game, with the app stopped (`--print` shows each control live, `--ffb-test` plays a gentle
force):

```bash
~/wheelbri/bin/wheelbri-service --list
```

Keyboards and mice with a part Linux takes for a joystick (e.g. a Keychron's "System Control") are hidden from the game
as controllers; they still type.

## Files and logs

| What | Where |
|---|---|
| The app's choices and your rigs | `~/.config/wheelbri/app.ini`, `~/.config/wheelbri/rigs/` |
| One mapping per Target | `~/.config/wheelbri/configs/my-<target>.ini` |
| Logs | `~/.local/state/wheelbri/` (`wheelbri-sh.log`: the launch option's) |

`$XDG_CONFIG_HOME` and `$XDG_STATE_HOME` are used when set.

## Upgrade and uninstall

**Upgrade:** unpack the new bundle over `~/wheelbri`. Your settings stay.

**Uninstall:** take the launch option out of your games, then:

```bash
~/wheelbri/install-udev-rules.sh --remove
```

Then delete `~/wheelbri`, and for a clean start `~/.config/wheelbri` and `~/.local/state/wheelbri`.
