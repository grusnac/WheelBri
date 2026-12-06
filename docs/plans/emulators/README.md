# Emulators: plan index

Status: 01, 10, 11, 12, 13 and 14 done (2026-12-01), 15, 20, 21, 22, 23, 24 and 25 done (2026-12-02), 26, 27, 40 and
41 done (2026-12-03), 30 done (2026-12-04).

Goal: an emulator for every device WheelBri reads (the rig: wheel base and accessories) and every device it presents
(the Targets and their accessories), so a test can run the app, poke every button, lever and axis, check what the game
would get, and take the docs' screenshots.

Each plan below is one session. Start a session with: "Do `docs/plans/emulators/<file>`". Every plan names what to
read first, what it depends on, and when it is done.

## Order

| # | Plan | Depends on |
|---|---|---|
| 01 | `01-foundation.md`: rig device model, target probe, catalogue, test library | nothing |
| 10 | `10-rig-wheel-base.md`: wheel base (steering, rim buttons, D-pad, paddles, FFB) | 01 |
| 11 | `11-rig-pedals.md`: pedals (throttle, brake, clutch) | 01 |
| 12 | `12-rig-h-shifter.md`: H-pattern shifter (7 gears + reverse) | 01 |
| 13 | `13-rig-sequential-shifter.md`: sequential shifter (+ / -) | 01 |
| 14 | `14-rig-handbrake.md`: handbrake (axis and button) | 01 |
| 15 | `15-rig-button-box.md`: button box | 01 |
| 20 | `20-target-g920.md`: G920 + Driving Force Shifter | 01 |
| 21 | `21-target-g923.md`: G923 (+ TrueForce state) | 01, 20 |
| 22 | `22-target-g25.md`: G25 (orders, combined pedals, shifter unit) | 01 |
| 23 | `23-target-g27.md`: G27 | 01, 22 |
| 24 | `24-target-rgt.md`: RGT (modes, levers, Force button) | 01 |
| 25 | `25-target-tmx.md`: TMX wheel (pedal swap, accessory presence) | 01 |
| 26 | `26-target-th8a.md`: TMX's TH8A shifter (its own device) | 01, 25 |
| 27 | `27-target-tss.md`: TMX's TSS handbrake (its own device) | 01, 25 |
| 30 | `30-screenshots.md`: docs screenshots from the real window | 01 (10-15 for full scenes) |
| 40 | `40-integration.md`: everything plugged in, real session, full matrix | all above |
| 41 | `41-rig-device-limit.md`: the rig's device limit from 4 to 16 (wheel + 15 accessories); app code | 01, 15 |

After 01, the 1x and 2x plans are independent of each other and can run in any order or in parallel sessions.

## Shared terms (used by every plan)

- **Rig device emulator** (`EmulatedRigDevice`, 01): a device WheelBri reads, described as data (`RigDeviceSpec`):
  name, vid:pid, `DeviceKind` (`DeviceLabels.hpp`: wheel, pedals, shifter, handbrake, button box, other), axes,
  buttons, hat, and each control's "It is" (`kAxisNames` / `kButtonNames`, `Rig.hpp`). It feeds the same state to
  `PushLoopRig` (real loop, virtual clock) and to `FakeDevices` (real app, UI tests).
- **Persona**: one concrete device as data (e.g. "Moza R3", "HGP shifter over USB"). Personas are fixtures, not
  products WheelBri knows: WheelBri only sees axes, buttons and what each "is".
- **Target probe** (`TargetProbe`, 01): reads what a Target presents, by the names the Target's spec gives
  (`DeviceProfile.cpp`: `buttonNames`, accessories), at two levels: the `TargetReport`, and the HID input report the
  game reads (`packInputFor`, `packAccessoryInput`, `HidWheelDevice.hpp`).
- **Target entry** (`TargetEntry`, 20): a target as its `docs/target-*.md` describes it (named buttons and game
  numbers, unused numbers, HID axes and ranges, hat, gears, options, rotation) in `tests/emulators/targets/`, listed in
  `targetEntries()`. `tests/TargetTest.cpp` runs the shared checks (`TargetWalk.hpp`) on every entry: a 2x plan adds
  its entry, and its target's extras in a `Target<Name>Test.cpp`.
- **Rig setup**: up to `Rig::kMaxDevices` (16) devices: the wheel and 15 accessories (`WheelState.hpp`,
  `kMaxInputDevices`; plan 41), each vid:pid once. A shifter or handbrake may come through the base (its controls on
  the wheel device) or as its own USB device; both are setups.

## Rules for every session

- Root `CLAUDE.md` and `tests/CLAUDE.md` first; `.claude/rules/ui.md` when touching the window or UI tests.
- Show the user a short sketch of the interface (types, function names, one example test) before writing code.
- Test code only, unless a plan says otherwise (40's runSession move and session seam, 30's capture are the
  exceptions, each named).
- Build, then test as a separate step, output filtered (root `CLAUDE.md`, "Build and test"). New `*Test.cpp` goes in
  a test program (`tests/CMakeLists.txt`) or the configure fails in CI.
- No third-party library. Fixed version tags for anything fetched.
- Facts about a real wheel come from the Target's spec and `docs/target-*.md`, never guessed. Where they are marked
  unverified (G27 order, G923 extra buttons), the probe checks WheelBri's spec, and the test says so in a comment.
- End: list changed files, one `git add ... && git commit -m "..."` per small commit.
