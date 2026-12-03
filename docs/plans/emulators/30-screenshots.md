# Plan: emulators 30, docs screenshots

Status: not started (2026-12-01). Index: `docs/plans/emulators/README.md`.
Depends on: 01. Full scenes need the rig personas (10-15) and targets (20-27); the first shots don't.
Read first: root `CLAUDE.md`, `tests/CLAUDE.md`, `.claude/rules/ui.md`, `01-foundation.md`.

## What exists now

- `docs/images/`: 29 PNGs taken by hand (app tabs, Live views, installer and uninstaller). Root `CLAUDE.md` says a new
  screen needs a screenshot "(ask the user to take it)".
- `UiWindowWin32` draws into a back buffer (`buffer_`, `bitmap_` from `CreateCompatibleBitmap`) and `BitBlt`s it to
  the screen; `UiWindowX11` draws into a pixmap (`pixmap_`).
- `ScriptedWindow` (UI tests) records rectangles and text, no pixels; no font renderer (no third-party library).

## What to build

1. **Capture** (app code, the one change outside tests): `UiWindow::capture(path, error)`, default "not supported";
   `UiWindowWin32` copies `bitmap_` after `present()` (`GetDIBits`) and writes a PNG with WIC (Windows' own imaging
   API: no library). X11: not now (docs screenshots are Windows'); say so in the header.
2. **Shot runner** `wheelbri_doc_shots` (test program, Windows only, not in `ctest`): runs the real app (`runApp`)
   in a real `UiWindowWin32` at a fixed size (the design size, `pixelSize` 1), with the emulated rig (`FakeDevices`)
   and the user's folders in a temp folder (`UserFolders`); for each scene: set up, drive the window by script (the
   `ScriptedWindow` step idea, on the real window), hold emulated inputs, capture to `docs/images/<name>.png`.
3. **Scenes** (`tests/shots/Scenes.cpp`): one per current image name in `docs/images/` that the app draws (not the
   installer ones), e.g. `mapping-base`, `rig-base`, `live-shadow-view`, `live-shadow-rgt`, `live-shadow-tmx`,
   `live-side-by-side-*`, `games*`. Then new ones: `live-shadow-<target>` for all six, with a gear, a paddle and half
   pedals held so every unit lights.
4. **Script** `scripts/make/shots.sh` (sources `common.sh`, header says what it does): builds and runs the runner;
   `--scene <name>` for one. Add it to the `scripts/make/` list in root `CLAUDE.md`.
5. Live views run the real session as plan 40's app tests do (`tests/ui/EmuAppTest.cpp`): `AppHarness`, `appSession` on
   `RecordingSessionSystem` (nothing of the PC touched, ports of its own), a rig from `matrixSetups()` plugged in
   (`RigFakes.hpp`), the controls moved by kind; Mode Virtual scenes on Windows only.

## Checks

- A UI test (`wheelbri_ui_tests`) runs every scene against `ScriptedWindow` (no pixels), so a scene that breaks fails
  in CI, not when shots are taken.
- Runner on the user's PC: each PNG opens, size = the window's, compare by eye with the hand-taken one; ask the user
  to look at them before replacing.

## Done when

`shots.sh` regenerates every app screenshot in `docs/images/`; root `CLAUDE.md`'s screenshot rule says "add a scene
to `tests/shots/Scenes.cpp`, run `shots.sh`" (installer shots still by hand).

## Not in this plan

Installer and uninstaller screenshots (another program, `installer/setup/`). Linux screenshots.
