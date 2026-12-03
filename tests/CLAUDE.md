# tests/

Loaded when working in `tests/`; the root CLAUDE.md still applies.

- GoogleTest with fakes (see `PipelineTest.cpp`) + `wheelbri_ui_tests` (scripted window).
- Windows-only code: tested in the Windows binary, or under Wine from Linux.
- Fuzz targets (`tests/fuzz/FuzzTargets.cpp`): `RobustnessTest` feeds fixed inputs every build, `wheelbri_fuzz`
  searches longer. `WE_BUILD_FUZZ` is Clang only (`CXX=clang++`); the whole build gets address + UB checks. Run:

```bash
build/tests/wheelbri_fuzz -max_total_time=600 <corpus folder>
```

- `tests/emulators/` (`wheelbri_emulators`, both test programs): `PushLoopRig` (the real loop, any target), rig
  devices driven by "It is" (`RigDevice.hpp`), `RigSetup`, `TargetProbe` (report and HID level, `HidFields.hpp`),
  `Catalogue.hpp`. New persona: a `RigDeviceSpec` function in `emulators/rig/` (wheel bases: `WheelBase.hpp`, with
  `turn`, `turnDeg`, `sweep`; pedals: `Pedals.hpp`, with `pedal`, `pressAll`; H-pattern shifters: `HShifter.hpp`,
  with `shiftTo`, `neutral`; sequential shifters: `SequentialShifter.hpp`, with `up`, `down`; handbrakes:
  `Handbrake.hpp`, with `pull`; button boxes: `ButtonBox.hpp`, with `mapEveryTargetButton`, as main or secondary
  source; `numberedBox(n)` fills a rig up to and past `Rig::kMaxDevices`), listed in `personas()` (`Catalogue.cpp`). The
  integration matrix's rigs: `matrixSetups()` (S1 separate USB .. S6 one device too many; `EmuSetupTest`). `pokeAll`
  (`Poke.hpp`): every control of a setup alone, through the loop, checked against what the Mapping tab reads in the
  mapping (`usesOf`); one report lists every mismatch (`EmuPokeTest`).
  A new target option that moves a pedal: its route in `pokeRoute`. The matrix: `EmuLoopTest` (every setup x target x
  option through the loop, `variants()`), `EmuAppMatrix` in `EmuAppTest` (the real app and session, `appCases()`).
  Targets: an entry per target in `emulators/targets/` (from its
  `docs/target-*.md`; an accessory's buttons only when the entry lists them, else they and its report are left out),
  walked by `TargetWalk.hpp`'s checks in `TargetTest.cpp` (parametrized; a new entry goes in
  `targetEntries()`, walked in every button order it offers, `TargetEntry::orders`, and as its maker's identity too,
  `TargetEntry::maker`; `walkAll` for every recorded state, the TrueForce interface's too:
  `TargetOptions::trueForce`). A rig button mapped by hand: `mapRigButton`; an axis (the RGT's levers): `mapRigAxis`
  (`Catalogue.hpp`). UI side: `tests/ui/RigFakes.hpp`; a fake wheel's force feedback: `FakeDevice::forceFeedback`
  (`FakeFfb`). Plans: `docs/plans/emulators/`.
- The real session in the real app (`EmuApp`, `tests/ui/EmuAppTest.cpp`): `appSession` on `RecordingSessionSystem`
  (`ui/SessionFakes.hpp`: touches nothing of the PC, records what the session asked), ports of the test's own in the
  configs, the game's state read back with `TargetProbe`. The app harness both it and `AppRun` use: `ui/AppHarness.hpp`.
  Mode Virtual: Windows only (on Linux the app starts `wheelbri-uhid`); the stand-in's `helper` and `hideState` set the
  privileged steps and the hide filter, `AppSettings::privilegedAvailable` and `windowsBuild` the app's own checks.
- Tests running a `wheelbri-uhid` take `UhidTestLock` (`ctest -j` must not run two at once).
- Every `*Test.cpp` must be in a test program; one only Windows or only the other systems build goes in
  `WE_WINDOWS_ONLY_TESTS` / `WE_NOT_WINDOWS_TESTS` (`tests/CMakeLists.txt`), or the configure warns (fails in CI).
- Sanitizer run (CI "Sanitizers (Linux)"): Debug with `-fsanitize=address,undefined`,
  `LSAN_OPTIONS=suppressions=tests/lsan-suppressions.txt` (Xlib's leftovers after `ZzDisplayGoesAway`).
