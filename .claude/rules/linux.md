---
paths:
  - "tools/uhid/**"
  - "scripts/linux/**"
---

# Linux, Proton and the Steam Deck

## Proton

- Proton reads each HID axis by usage (`HidP_GetUsageValue`): two axes with the same usage both read the first. The
  uhid descriptor for Proton has no shared usages; the clutch is Usage Dial (`protonReportDescriptor`).
- Wine lists keyboards and mice that have a joystick HID part (e.g. Keychron "System Control") as controllers, and
  games take the first that is not an Xbox pad. `wheelbri.sh` hides them in both Modes
  (`SDL_GAMECONTROLLER_IGNORE_DEVICES`); keep that.
- Wine 11 / Proton 11 hand Unix variables to Windows code as `WINE_HOST_<name>` (`HOME`, XDG): the shim reads both.
- Old games may miss Steam's first-run installers in the prefix (GRID: OpenAL); the fix per game is in `docs/games.md`.

## `wheelbri.sh` (Steam launch option)

- Steam preloads its overlay (`LD_PRELOAD`) into everything a launch option starts and counts each process as the
  game. The preload goes to the game only (WheelBri's own commands stall with it), and no game starts without the
  service and the virtual wheel running.
- Mode Virtual starts the service with `--virtual-wheel-outside`, so game profiles apply without a shim.
- Log level: `--log-level`, else the app's Logs tab Level (`app.ini` `log_level`), to the service's `--log-level`, so
  the run keeps the app's config file and live changes reach it; the service hands it on to `wheelbri-uhid` and the
  shim.
- The Target's options (`AppCommandLine.hpp`, the app's own) go to the service as they are, which lays them over the
  config each time it reads it; the script checks none itself (`--check-options`, `options_ok`). A wrong option is
  never ignored: on screen, and no game. With `--target` the ones left out are defaults (`--target-defaults`); without
  it, or with `--config`, as saved.

## Steam Deck

- A SteamOS update removes what `install-udev-rules.sh` put into `/etc` (the group stays): `wheelbri.sh` checks
  first (`setup_ok`) and says so on screen (`tell_user`, zenity). Every reason it starts no game gets a `tell_user`:
  in Game Mode nobody sees the log.
- R3 force feedback needs kernel 6.15+ (`hid-universal-pidff`). Builds run in the `deck-setup.sh` container, pinned to
  SteamOS's glibc.
- "No input in the game", check in this order: kernel log (the rig drops on a USB hub and may not come back),
  `wheelbri-service --list`, telemetry `out_*` (is the service sending?), then the game's own controller choice
  (secondary vs primary, Steam's pad, a keyboard). Only then suspect WheelBri.
