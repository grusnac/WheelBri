# Plan: emulators 40, plug everything in

Status: done (2026-12-03; all tests pass on Windows and Linux). Index: `docs/plans/emulators/README.md`. As built:
`runSession` in `service/src/Session.cpp`; what a session asks of the PC behind `SessionSystem` (`SessionSystem.hpp`, a
step before 2: Mode Shim needs it too); the app's own checks for Mode Virtual as `AppSettings::privilegedAvailable`
and `windowsBuild`. Tests: `EmuApp` (Mode Shim; Mode Virtual on Windows only: on Linux the app starts
`wheelbri-uhid`), `matrixSetups()` (S2 is one device: the base carries the pedals, the HGP and the handbrake),
`pokeAll`, `EmuLoopTest` (114 cases, 0.6 s), `EmuAppMatrix`. App level, `ctest -R EmuApp`: Windows 24 tests 11.1 s,
Linux 15 tests 5.8 s.
Depends on: 01, 10-15, 20-27 (30 optional, its Live scenes need this).
Read first: root `CLAUDE.md`, `tests/CLAUDE.md`, `.claude/rules/ui.md`, `driver/CLAUDE.md` ("what the driver does"
only), `01-foundation.md`, the catalogue (`tests/emulators/Catalogue.hpp`).

## Goal

The real app, running the real session, on emulated rigs, for every target: a test presses every control of the rig
and checks what the game gets, sees it on the Live tab, and changes the mapping live.

## What exists now

- `AppRun` runs the real app with `FakeSession` (no real pipeline). `App` takes `Settings::runSession` (`App.hpp`),
  the seam.
- The real `runSession` is in `service/src/main.cpp` (with `main`), so the UI test program can't link it. It uses
  `startWheelBackend()` (UI tests already link a fake one over `FakeDevices`), `PrivilegedSteps` (helper), the hide
  filter and `createVirtualWheel` in Mode Virtual, `UdpLoopbackPublisher` for the state.
- `PushLoopRig` runs the real loop with a virtual clock but no app.

## Steps

1. **Move `runSession`** (and what only it uses) out of `main.cpp` into `service/src/Session.cpp/.hpp`, no behaviour
   change; `wheelbri.exe`, `wheelbri-service.exe` link it as before. Build both, run all tests. Own commit.
2. **Mode Shim end to end**: link `Session.cpp` into `wheelbri_ui_tests`; an `AppRun` fixture whose
   `runSession` is the real one with `virtualDevice = false` (Mode Shim: no helper, no hide, no virtual wheel). The
   state goes out on UDP 127.0.0.1: the test config sets `state_port` / `ffb_port` to free ports per test (so `ctest
   -j` can't collide), and a receiver in the test (`IStateReceiver`) decodes `StatePacket` → `TargetReport` → `TargetProbe`.
   The game's FFB: the test sends `FfbPacket`s to `ffb_port`; the base persona's recording sink (10) gets them.
3. **Mode Virtual, without the driver**: the Windows virtual wheel can't be created in a test. Add a test seam where
   Session creates its state publisher and virtual devices (an interface the real code fills with the driver/helper
   path, the test with a recording publisher), and a `PrivilegedSteps` stand-in that says "done". Check the hide and
   driver steps still run in the real build (their own tests stay as they are). Linux: optional later, the real
   `wheelbri-uhid` read back through hidraw (`UhidWheelTest` shows how; take `UhidTestLock`).
4. **Rig setups** in the catalogue (each ≤ 16 devices, `Rig::kMaxDevices`, plan 41; each vid:pid once):
   - S1 separate USB: R3 + pedals + HGP + handbrake;
   - S2 through the base: R3 with HGP and handbrake on it + pedals (the user's rig);
   - S3 sequential + box: R3 + pedals + sequential + 32-button box;
   - S4 minimal: generic wheel alone;
   - S5 full rig: R3 + pedals + handbrake + HGP + sequential + box + box with hat (7 devices, every rig persona at
     once; `RigLimitTest` has it at loop level);
   - S6 too many: the R3 + 16 numbered boxes (`numberedBox`), one past the limit (the Rig file leaves the last out,
     the rest works).
5. **Poke everything** (`pokeAll(setup, target, options)`): for every control of every device, press / move it alone,
   wait for the next state, check the probe shows exactly what the mapping says (auto-mapped by "It is", the rest
   mapped by the box helper, 15) and nothing else; then release and check rest. Report every mismatch at once (one
   failure listing all), not the first only.
6. **The matrix** (parametrized gtest):
   - Loop level (`PushLoopRig`, virtual clock, fast): every setup x every target x every option (G25/G27 order, combined
     pedals, RGT 2 x 3 modes, TMX swap). This is where the full coverage lives.
   - App level (real time, slower): every target with S2 in Mode Shim and Mode Virtual; S1, S3, S5, S6 with the G920 and
     the TMX. Checks: Start reaches "Running", the Live tab (Shadow and List) shows the pressed control (texts in
     `ScriptedWindow`), the Mapping tab changed while running changes the next state (`LiveMapping`), Stop ends clean.
   - Keep the app level under 60 s in total; measure with `ctest --test-dir build -R Emu --timeout 120` and say the time.
7. **Screenshots** (30): switch its Live scenes to this real session.
8. **Docs and rules**: `tests/CLAUDE.md`: how to add a persona, a setup, a target to the matrix; root `CLAUDE.md`:
   "New target = ..." gets "+ its catalogue entry (`tests/emulators/targets/`)"; "A loop change comes with a scenario
   in `PushLoopTest`" stays.

## Done when

Every target passes the loop matrix and the app-level runs on Windows (MSYS2 UCRT64) and Linux (Mode Shim; Mode
Virtual where step 3 covers it); CI time stated; the README Status is not changed (emulators don't prove games).

## Not in this plan

Games reading the device (still the test plans in `docs/test-plans/`), the UMDF driver's own report path (its tests
in `driver/`), the shim inside a game.
