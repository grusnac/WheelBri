# Plan: emulators 25, target TMX (the wheel)

Status: done (2026-12-02): `targets/Tmx.cpp`, `TargetTmxTest.cpp`; the walk reads an accessory's buttons and report
only when the entry lists them (the TMX's: plans 26, 27). Index: `docs/plans/emulators/README.md`.
Depends on: 01.
Read first: root `CLAUDE.md`, `tests/CLAUDE.md`, `01-foundation.md`, `docs/target-tmx.md`.

## What it emulates

The virtual TMX PRO (`tmxSpec`, 044F:B67F, 900°, centring spring): 13 wheel buttons L Paddle, R Paddle, X, LB, A, LSB,
View, Menu, B, Y, RSB, RB, Xbox; four axes (brake on Y, `VirtualWheel::brakeOnY`); a hat. Its accessories are their own
devices, presented only when the mapping gives them something (`mappedAccessories`): the TH8A (26) and the TSS (27).
The MODE button's swap `[tm_tmx] pedals = normal | swapped` (throttle and clutch swap before anything else). Combined
pedals optional.

## What to build

`tests/emulators/targets/Tmx.cpp`: catalogue entry (13 wheel buttons, swap, combined pedals, which accessories are
present for a mapping).

## Tests (`TargetTmxTest.cpp`)

- The 13 wheel buttons one at a time: one bit, HID report has 13 buttons; target buttons 13-24 (0-based, the
  accessories') never in the wheel's report (`reportedButtonCount`).
- Rim A/B/X/Y and paddles auto-map to A (4), B (8), X (2), Y (9), paddles (0, 1).
- Axes through the HID report with brake on Y.
- Pedals swapped: throttle input shows as clutch and back; normal: as is.
- Accessory presence: no gear/shifter/TSS mapped: no accessory; gears mapped: TH8A only; handbrake mapped: TSS only;
  both: both, in that order.

## Done when

Tests pass on Windows and Linux.

## Not in this plan

The TH8A's and TSS's own reports (26, 27).
