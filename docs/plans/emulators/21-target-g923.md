# Plan: emulators 21, target G923 (+ TrueForce state)

Status: not started (2026-12-01). Index: `docs/plans/emulators/README.md`.
Depends on: 01, 20 (copies its structure).
Read first: root `CLAUDE.md`, `tests/CLAUDE.md`, `01-foundation.md`, `20-target-g920.md`, `docs/target-g923.md`.

## What it emulates

The virtual G923 for Xbox One and PC (`g923Spec`: the G920's spec, 046D:C26E): the G920's 19 buttons, then Plus,
Minus, Dial Right, Dial Left, Dial Enter (24 buttons, no padding). Their order is unverified (`docs/target-g923.md`):
the tests check WheelBri's spec and say so. Plus the TrueForce interface: the service sends the steering state to the
driver on UDP 41331 (`kTrueForceStatePort`, `TrueForce.hpp`; sent from `service/src/main.cpp`, search
`kTrueForceStatePort`), only with `trueforce = true` (`[emulator]`, `config/g923.ini`; the app's switch wins).

## What to build

1. `tests/emulators/targets/G923.cpp`: catalogue entry (buttons, options: combined pedals, TrueForce on/off).
2. TrueForce state: find whether the code that sends it runs inside `ServiceLoop` (then `PushLoopRig` can record it)
   or only in `runSession` (then it is 40's to check end to end). Write down which in this plan's Status line before
   coding.

## Tests (`TargetG923Test.cpp`)

- Everything `TargetG920Test` checks, for 24 buttons (share the walking code, don't copy it).
- Plus, Minus, Dial Right, Dial Left, Dial Enter: each one bit, HID buttons 20-24.
- Dial turned (Dial Right pressed and released quickly several times): each press shows once.
- TrueForce (if the loop sends it): steering moved reaches the recorded state with the right rotation; off: nothing
  sent.

## Done when

Tests pass on Windows and Linux; Status line says where TrueForce state is checked.

## Not in this plan

TrueForce's stream from the game (G923 capture tool, `tools/g923-capture/`).
