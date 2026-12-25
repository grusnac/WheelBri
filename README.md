# WheelBri

WheelBri presents your rig (a wheel and its pedals, shifter or button box) to PC games as a racing wheel they know,
today a Logitech **G25**, **G27**, **G920** or **G923** or a Thrustmaster **RGT** or **TMX**, so games that don't know your wheel
accept it, with force feedback. It is not tied to one wheel maker. Windows and Linux
(Proton, Steam Deck). Built and tested with a **Moza R3**; other wheels should work but are untried.

## Documentation

| Page | Read it for |
|---|---|
| [Install](docs/install.md) | Windows: setup wizard, uninstaller, scripted install, Windows 8.1 and 10 |
| [Linux and the Steam Deck](docs/linux.md) | install, set up, launch options, Game Mode, troubleshooting |
| [User guide](docs/user-guide.md) | set up the rig, map it, play, force feedback, troubleshoot |
| [Capabilities](docs/capabilities.md) | everything WheelBri can do, on one page |
| [Targets](docs/targets.md) | which wheel to pick: [G920](docs/target-g920.md), [G923](docs/target-g923.md), [G25](docs/target-g25.md), [G27](docs/target-g27.md), [RGT](docs/target-rgt.md), [TMX](docs/target-tmx.md) |
| [Games](docs/games.md) | what was tested and what each game needs |
| [Building](docs/building.md) | build, drivers, packaging, code layout |
| [Changelog](CHANGELOG.md) | what changed in each release |

## How it works

1. **Rig tab**: touch each control and say what it is (Steering, Throttle, A, Left paddle...). A rig is up to 16
   devices: the wheel and 15 accessories (pedals, shifters, handbrake, button boxes), each with its own USB id.
2. **Mapping tab**: pick the **Target** (the wheel games see) and the **Mode**, check the mapping.
3. **Start**, then start the game and pick the Target's wheel.

Two Modes:

- **Virtual** (recommended): a virtual wheel (the Target) every game sees; your rig is hidden from games while it runs.
  Windows 11 and Linux.
- **Shim**: a `dinput8.dll` next to one game's `.exe` answers as the wheel inside that game. For older DirectInput
  games only: modern ones (ACC, DiRT Rally 2.0) and games that read the wheel through Logitech's SDK DLL don't take
  it. The only Mode on Windows 8.1 and 10.

## Status

| What | State |
|---|---|
| Mode Virtual, Windows 11, all four Targets | **works** in ACC and DiRT Rally 2.0; G920 in four NFS games, G25 in Race Driver: GRID |
| Mode Shim, Windows 11 | **works** in NFS 2015, Heat, Unbound (G920) and Race Driver: GRID (G25) |
| Logitech's force feedback drivers (Windows) | **work** in ACC: G HUB's for the G920 and G923, its older-wheel driver for the G25 and G27 in Logitech order |
| TrueForce (G923, Windows 11) | **works** in ACC and DiRT Rally 2.0; needs G HUB installed; road texture not yet felt on a rig |
| G HUB with the virtual G923 | sees it and its effects play; the rotation G HUB sets is not applied |
| Steam Deck (SteamOS 3.8 and 3.9, Proton), Mode Virtual | **works** in ACC (the four Logitech Targets, TMX), NFS 2015 (G920) and Race Driver: GRID (G25, RGT), Game Mode too; in DiRT Rally 2.0 (the four Logitech Targets, TMX; H-pattern shifter), Desktop Mode |
| Steam Deck (SteamOS 3.8 and 3.9, Proton), Mode Shim | **works** in NFS 2015 (G920) and Race Driver: GRID (G25, 32-bit), Game Mode too; GRID with the RGT, Desktop Mode |
| Linux, not tried | NFS Heat, Unbound, Payback, GRID (2019) |
| Windows 8.1 and 10 (Mode Shim only) | built, **not yet tried** |
| Target RGT (Thrustmaster), Windows 11 | **works** in Race Driver: GRID, Mode Virtual: a lap driven, force feedback as with the G25 once the Games tab put the G25's friction in GRID's file (GRID's own RGT preset swings a low-friction wheel lock to lock); Mode Shim, its levers and other games **not yet tried**; on the Steam Deck in GRID, Mode Virtual (Game Mode too), Mode Shim and its levers |
| Target TMX (Thrustmaster), Windows 11 | **works** in DiRT Rally 2.0, GRID (2019) and ACC, Mode Virtual, with its TH8A shifter and TSS Handbrake in DiRT Rally 2.0 and GRID; NFS Heat in Mode Virtual and Mode Shim; with Thrustmaster's own driver (manual steps) its force feedback plays at about half strength; on the Steam Deck in ACC (Game Mode too) and DiRT Rally 2.0 (with its TH8A and TSS Handbrake), Mode Virtual |
| Button orders | from public sources; **not yet checked on real wheels** (the RGT's rim buttons: not known) |
| G25 sequential mode (SHIFTER, Mode switch) | **works** in Race Driver: GRID (Windows 11); in the tests (emulated rig, both orders) |

## What's new in 1.0.6

- **Thrustmaster TMX** Target, with the TH8A shifter and TSS Handbrake; works in DiRT Rally 2.0, GRID (2019), ACC and
  NFS Heat.
- **Steam Deck**: tried with every Target. In Desktop Mode the app opens as you left it; in Game Mode the launch option
  sets the Target and its settings itself ([docs/linux.md](docs/linux.md)).
- **G25 sequential mode**, with a mapped button to switch between it and the H-pattern.
- **Rig**: up to 16 devices (was 4).
- **While you play**: more of the mapping changes at once; buttons are grouped as they sit on the wheel.
- **Safer force feedback**: a WheelBri that crashed no longer leaves its last force on the wheel (Windows).

## What's new in 1.0.5

- **Thrustmaster RGT** Target, with its levers and pedal set; works in Race Driver: GRID (Mode Virtual).
- **Mapping tab**: scrolls when it does not fit; a gear after Mode says which force feedback driver drives the virtual
  wheel.

## What's new in 1.0.4

- **Rig**: up to 128 buttons per device, so a Moza HGP shifter on the R3 base can be mapped (Linux: at most 80).
- **Cleaner screens**: no red notice above the tabs, no green line under the mapping; the greyed Start's list shows
  what is left in red.

## What's new in 1.0.3

- **Old NFS games** (Underground, Underground 2, Most Wanted): combined pedals on every Target, built in for them;
  **anti-dead zone** for their steering dead zone, on the Mapping tab or per game.
- **Underground and Most Wanted** are two games on the Games tab, though both are `speed.exe`.
- **Mapping tab**: sliders for the centring spring and anti-dead zone; the lower options in a two-column grid.
- **Windows installer without PowerShell**: needs nothing installed first.
- **Logs**: new files at every Start.

## What's new in 1.0.2

- **Steam Deck tested**: ACC (all four Targets), NFS 2015 and Race Driver: GRID, in Game Mode too.
- **Linux clutch on the G25 and G27** works under Proton.
- **`wheelbri.sh`**: no more stalls in Steam's launch option; waits for the wheel and says when it is missing;
  `--order` picks the G25's or G27's button order.

## What's new in 1.0.1

- **Safer force feedback settings**: a config can only make the safety guards gentler, never looser.
- **Mapping tab**: the Target, Order and TrueForce rows line up.
- **Docs**: brought up to date with 1.0.0, with a command-line reference.

## What's new in 1.0.0

The first stable release. Since 0.9.9:

- **Windows setup wizard and Uninstaller**: a graphical installer with a checklist and log, a Start menu folder and
  restart choice; an Uninstaller where every box follows one rule (ticked is kept) for settings, logs, the shim in
  games and the drivers' certificate.
- **Logitech's own force feedback drivers**: G HUB's for the G920 and G923, its older-wheel driver for the G25 and G27
  (Logitech order), as on the real wheels.
- **TrueForce for the G923**: games' torque, damping and road texture on your wheel; a switch on the Mapping tab.
- **G25 and G27 for real games**: Logitech and Native button orders with a mapping each, combined pedals, centring
  spring; the G25 works in Race Driver: GRID.
- **Live tab**: the Shadow view draws every Target as the real wheel; Side by side editing while a game runs.
- **Easier mapping**: the Rig's roles map the core controls on every Target; a searchable source picker; up to 8
  extra controls per button.
- **Mode Shim chains other mods' `dinput8.dll`** (ReShade, Widescreen Fix) instead of overwriting them, also on Linux.
- **Safer**: force feedback limits per sender, signed drivers with a throwaway certificate per release, the Helper
  and installer locked to Administrators, `/dev/uhid` for the group `wheelbri` only on Linux.

Full list: [CHANGELOG.md](CHANGELOG.md).

## Install

Releases: <https://github.com/grusnac/WheelBri/releases>. Full details: [docs/install.md](docs/install.md).

| System | File |
|---|---|
| Windows 11, 64-bit | `WheelBri-<version>-setup.exe` (or the `.zip`: run `wheelbri-setup.exe`, or [without installing](docs/install.md#windows-run-from-the-zip-without-installing)) |
| Windows 8.1, 10, 64-bit | the same; Mode Shim only |
| Linux x86-64 (glibc 2.39 or newer), Steam Deck | `wheelbri-linux-x86_64.tar.gz` |

### Windows

1. Close WheelBri and any game. Run `WheelBri-<version>-setup.exe` and approve the Administrator prompt.
2. Follow the wizard: install folder (default `C:\Program Files\WheelBri`), options (Start menu folder, desktop
   shortcut, Firefox's game controllers off, open WheelBri at the end), **Install**.
3. Restart Windows when the Finish page asks (Windows 11).

It installs the app, the virtual wheel and hiding filter drivers with their certificate, and the **WheelBri Helper**
service, so the app runs as a normal user. Windows 8.1 and 10 get Mode Shim only, with nothing to install
first: setup brings the Universal C Runtime they may lack ([install.md](docs/install.md#windows-81-and-10)).

**Upgrade:** run the new setup; your rig, mappings and settings stay.

**Uninstall:** Start menu > WheelBri > **Uninstaller** (or Settings > Apps). Tick what to keep: rig, mappings and
settings (ticked by default), logs, the shim in game folders, the drivers' certificate. Everything unticked goes.

### Linux and the Steam Deck

```bash
tar -xzf wheelbri-linux-x86_64.tar.gz -C ~
```

```bash
~/wheelbri/install-udev-rules.sh
```

Log out and in, then set up your rig and mapping in the app, once:

```bash
~/wheelbri/bin/wheelbri
```

Each game needs a Steam launch option, which hides your real wheel from it:

- **With the app (recommended)**: `~/wheelbri/wheelbri.sh %command%`, and press **Start** in the app before the game.
- **Without opening the app**: `~/wheelbri/wheelbri.sh --target g920 --mode virtual %command%`. It uses the rig and
  mapping you saved in the app.

Everything else (all options, Game Mode, troubleshooting, uninstall): [docs/linux.md](docs/linux.md).

Next: [User guide](docs/user-guide.md).

## Licence

Copyright (C) 2026 Grigore Rusnac.

WheelBri is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License
as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later version.
It is distributed in the hope that it will be useful, but **without any warranty**; without even the implied warranty
of merchantability or fitness for a particular purpose. See [LICENSE](LICENSE) for the full text.

Parts come from other projects under their own licences: [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
Security problems: please report them privately ([security policy](https://github.com/grusnac/WheelBri/security/policy)).
Nothing is copied from GIMX (GPLv3). `tools/uhid` is written from the kernel's `linux/uhid.h`, the HID descriptor
comes from HIDMaestro's builder (MIT), HID++ from its public description.
WheelBri never ships Logitech's or Thrustmaster's files.

### Trademarks

WheelBri is an independent project, **not affiliated with, endorsed or sponsored by any wheel maker**, Logitech
and Thrustmaster included. Logitech, G HUB, G25, G27, G920, G923 and TrueForce are trademarks of Logitech;
Thrustmaster is a registered trademark of Guillemot Corporation S.A., and RGT, TMX, TH8A and TSS are its product
names; Moza is a trademark of its owner; other wheel and brand names are trademarks of their owners. The names are
used only to say which wheels WheelBri presents your rig as, and which it was tested with.

### Safety

Force feedback moves a motor that can hurt hands, wrists and thumbs. WheelBri limits what games send, but you use it
at your own risk: keep your wheel's own torque limit set, hold the rim with open thumbs, and stop a session (or switch
the wheel off) if anything behaves oddly.
