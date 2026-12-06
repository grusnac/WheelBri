# Plan: emulators 11, rig pedals

Status: done (2026-12-01). As built: the user's Moza pedals only plug into the R3, so their persona is the
R3 with axes 2, 5, 6 (`mozaPedalsThroughBase`, released at -1: the user's `--print` and telemetry); the own-USB
pedal sets (`usbPedals`, `twoPedals`, `restHighPedals`) are fixtures; `pedal(device, kind, 0..1)` and `pressAll`
press from where each pedal rests; combined pedals are tested on every target that offers them (the TMX too). Index: `docs/plans/emulators/README.md`.
Depends on: 01.
Read first: root `CLAUDE.md`, `tests/CLAUDE.md`, `01-foundation.md` ("What to build").

## What it emulates

Pedals as their own USB device (`DeviceKind::Pedals`), axes "It is" Throttle, Brake, Clutch (`kAxisNames`). Pedals
through the base are the wheel base's axes (10).

## Personas

| Persona | What |
|---|---|
| Moza pedals + clutch | The user's: three axes. Axis indexes and resting values from the user's Rig file / a `wheelbri-service --list`; never invented. |
| Two pedals | Throttle and brake only (no clutch: the clutch stays at rest on every target). |
| Rest high | A pedal set that reads 1.0 released (needs Invert on the Mapping tab: Invert is never taken from the Rig). |

## What to build

1. The personas in `tests/emulators/rig/Pedals.cpp`, in the catalogue.
2. Helper `press(kind, 0..1)` is enough (01); add `pressAll(throttle, brake, clutch)` for readable tests.

## Tests (`RigPedalsTest.cpp`)

Base persona "R3 alone" (10) if done, else the generic wheel (01), plus the pedals, auto-mapped, each target:
- Throttle, brake, clutch at 0, 0.5, 1 reach the probe's axes (0..1 after `pedalsReleasedAtMax`).
- Combined pedals on (`[pedals] combined`, G920/G923/G25/G27): throttle and brake on one axis (`combinedPedals`,
  `withCombinedPedals`); both pressed cancel. Not offered for the RGT (its modes decide, 24).
- Rest-high persona without Invert: the probe sees full pedal at rest (proves Invert stays manual); with Invert set
  in the mapping: at rest.
- Two-pedal persona: clutch at rest on every target.

## Done when

Personas in the catalogue, tests pass on Windows and Linux.

## Not in this plan

RGT pedal sets and levers (24), TMX pedal swap (25).
