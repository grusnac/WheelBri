# Plan: emulators 10, rig wheel base

Status: done (2026-12-01). As built: the R3 as Windows reports it (8 axes, 128 buttons, 1 hat; the D-pad as
buttons 4-7); each persona has a configurable rotation (`RigDeviceSpec::rotationDeg`, `turnDeg`); a full-rim persona
(Menu, View, RSB, LSB, Xbox, hat, button 127) stands for the 128-button one. Index: `docs/plans/emulators/README.md`.
Depends on: 01 (rig device model, target probe, `wheelbri_emulators`).
Read first: root `CLAUDE.md`, `tests/CLAUDE.md`, `01-foundation.md` ("What to build").

## What it emulates

The device the rig calls the wheel (`Rig::wheel`: the first device of kind wheel). It is the only device that plays
force feedback, and accessories plugged into the base show up as its controls.

- Axes: Steering (`kAxisNames`), plus the pedal and handbrake axes when those come through the base.
- Buttons: A, B, X, Y, Menu, View, RSB, LSB, Xbox, L Paddle, R Paddle, D Up/Right/Down/Left when the D-pad is
  buttons; plain "Button"s; gear or shift buttons when a shifter comes through the base.
- Hat: the D-pad as a hat (the other way a base reports it).
- Force feedback: what the loop's `FfbController` sends to the wheel (`IFfbSink`).

## Personas

| Persona | What |
|---|---|
| R3 alone | The user's base (Moza R3): steering, Xbox-style rim, paddles, D-pad. Button numbers: read them from the user's own Rig file if present in `captures/` or ask the user for `%LOCALAPPDATA%\wheelbri\rigs\*.ini`; never invent them. |
| R3 + through-base | The same, with the HGP shifter's 7 + R gears and the handbrake on the base (the user's setup: shifter and handbrake plugged into the R3). Indexes from the same Rig file. |
| D-pad as buttons | A rim whose D-pad is four buttons, not a hat. |
| Bare base | Steering only, no buttons (a rim with nothing mapped). |
| 128 buttons | A base using button 127 (`MapperConfig::kMaxSourceButtons`). |

## What to build

1. The personas above in `tests/emulators/rig/WheelBase.cpp`, registered in the catalogue.
2. FFB on the UI side: `FakeWheel::openForceFeedback` gives null today (`tests/ui/UiFakes.cpp`). Give it a recording
   sink (reuse `RecordingFfbSink` from `PushEmulators.hpp`, wall clock) behind a `FakeDevice` flag, default off so
   current tests don't change.
3. Helpers: `turn(fraction)`, `sweep(from, to, over)` built on `EmulatedRigDevice::move("Steering", ...)`.

## Tests (`RigWheelBaseTest.cpp`)

For each of the six targets, through `PushLoopRig` with the persona auto-mapped from its Rig:
- Steering -1 / 0 / 1 reaches the probe's steering at the target's rotation (`DeviceIdentity::rotationDeg`).
- Every core button the target has (`coreButton`) and the D-pad (hat and buttons persona) shows on the probe by the
  target's name for it.
- Menu, View, LSB, RSB, Xbox: not auto-mapped (`AutoMap.hpp`): nothing pressed on the probe until the test maps them.
- Through-base persona: gears reach the target's gear buttons (`gearButton`); Gear 7 only where the target has one;
  the handbrake axis only on the TMX (`hasHandbrake`).
- A game constant force on the socket reaches the recording sink (one target is enough: FFB is target-agnostic).

## Done when

Personas in the catalogue, tests pass on Windows and Linux, nothing else changed in behaviour.

## Not in this plan

Separate USB pedals, shifters, handbrake (11-14). Target-specific orders and modes (2x).
