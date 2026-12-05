# Target TMX

The **Thrustmaster TMX PRO Force Feedback**: the TMX base and rim (Xbox One and PC) with the three-pedal T3PA set.
900 degrees, three pedals, Xbox-style buttons. For games that have a preset for the TMX, such as DiRT Rally 2.0 and
GRID (2019). All Targets: [targets.md](targets.md).

| | |
|---|---|
| Ids | 044F:B67F, "Thrustmaster TMX Racing Wheel" (the name Thrustmaster's driver gives it, and the one games look for) |
| Buttons | 13 (the 13th: Xbox, on the base), D-pad as a hat |
| Rotation | up to 900 degrees, as the real wheel |
| Modes | Virtual (Windows 11, Linux) and Shim |
| Extras | PEDAL MODE (Normal / Swapped), as the wheel's MODE button; centring spring |
| Force feedback | Windows' HID PID driver, no Thrustmaster software needed |
| Tested | not yet tested in a game |

The TMX PRO is the TMX with the T3PA pedals: Thrustmaster's driver knows one TMX only (044F:B67F), so the two look the
same to games. The clutch is always there, as the T3PA has one.

## When to pick it

- The game has a preset for the "Thrustmaster TMX Racing Wheel" and none for a Logitech wheel WheelBri offers.
- DiRT Rally 2.0 and GRID (2019) have one (from the games' files, not yet checked in the games).

## Set up

1. Mapping tab: **Target TMX**, **Mode** Virtual (or Shim for a DirectInput game).
2. The Rig maps A, B, X, Y and the paddles (below). Map LB, RB, View, Menu, LSB, RSB and Xbox yourself.
3. **Steering rotation**: the game's full lock, at most 900; the same in your wheel's software.
4. **PEDAL MODE** (Normal by default): as the real wheel's MODE button (held 2 seconds; its light red when normal,
   green when swapped), Swapped trades the throttle and the clutch. Thrustmaster says to keep it normal with the T3PA.
   Used at once, while running too.
5. **Centring spring** (0-100%, off by default): a spring to the centre on top of the game's forces, as Thrustmaster's
   Control Panel's Auto-Center "by the wheel" ("by the game" is 0). Used at once, while running too.

## Axes

| Wheel | Throttle | Brake | Clutch |
|---|---|---|---|
| X | Rz | Y | Slider 0 |

- As the real wheel and DiRT Rally 2.0's TMX preset (from the game's files).
- The pedals rest at the top of the range, as a real TMX's.
- With PEDAL MODE Swapped, Rz carries the clutch and Slider 0 the throttle.
- **Combined pedals** (Mapping tab) apply as on the other Targets.

## Buttons

Numbers as the game and the app count them (from 1). `target_N` in the INI is the number minus 1. There is one order,
the one Thrustmaster's driver gives. Names as two games' TMX presets give them (Project Motor Racing, Forza Horizon
5); places from the PC mapping page in Thrustmaster's TMX PRO manual.

| # | Button | On the wheel | From the Rig |
|---|---|---|---|
| 1 | L Paddle | left paddle | Left paddle |
| 2 | R Paddle | right paddle | Right paddle |
| 3 | X | upper left pod, inner | X |
| 4 | LB | lower left pod, outer | |
| 5 | A | upper right pod, inner | A |
| 6 | LSB | lower left pod, inner | |
| 7 | View | bottom spoke, left | |
| 8 | Menu | bottom spoke, right | |
| 9 | B | upper right pod, outer | B |
| 10 | Y | upper left pod, outer | Y |
| 11 | RSB | lower right pod, inner | |
| 12 | RB | lower right pod, outer | |
| 13 | Xbox | on the base | |
| hat | D-pad | left of the hub | D-pad |

Not checked on a real TMX: the manual's Xbox page calls the lower pods' inner buttons LB and RB, the games' presets
the outer ones. The numbers are right either way.

## Force feedback

- **Windows**: Windows' HID PID driver plays the game's effects on the virtual TMX; WheelBri plays them on your rig
  through its safety limits. No Thrustmaster software is needed.
- **With Thrustmaster's driver installed** (its package for Windows 10 and 11): its force feedback driver (`tmpid.dll`)
  is loaded for the virtual TMX too and sends the same HID PID reports as Windows' driver, which WheelBri reads. Its
  wheel driver (`tmhidusb.sys`) never binds the virtual TMX. Not yet tested with a game. The Mapping tab's gear after
  the Mode buttons turns amber when the driver is there (Target TMX, Mode Virtual), and Start says so in the log.
  WheelBri never changes or removes Thrustmaster's registry entries: its own carry a mark, and only those go at Stop,
  in the uninstaller and in `clean-pc.ps1`.
- **Thrustmaster's package on a PC that never had a real TMX**: the package registers its force feedback driver but
  puts `tmpid.dll` in place only when a real TMX is plugged in, so games get no force feedback on the virtual TMX
  (DiRT Rally 2.0). The gear stays grey and Start warns in the log. To use Windows' driver, remove the
  `OEMForceFeedback` key under `System\CurrentControlSet\Control\MediaProperties\PrivateProperties\Joystick\OEM\VID_044F&PID_B67F`
  in HKCU and HKLM. In HKCU, `reg delete` is refused; PowerShell's `Remove-Item -Recurse` works.

## Shadow view

The TMX from the front: the curved paddles, Y X and A B on the upper pods in their colours (letters printed above
them), the D-pad, the lower pods with LB and RB printed under them, View and Menu on the bottom spoke, the game's
number on each button, the base's Xbox button where it shows through the wheel, lower right, the three pedals.

![The Shadow view with Target TMX, running](images/live-shadow-tmx.png)

## Known

- Not yet tested in a game. DiRT Rally 2.0 is the reference game, GRID (2019) the second check.
- Linux: built, not yet tested. `wheelbri.sh --target tm_tmx`; Proton reads it raw with
  `PROTON_ENABLE_HIDRAW=0x044F/0xB67F` (`wheelbri.sh` sets it). Force feedback through the kernel's HID PID driver,
  as the other Targets. With the TH8A or the TSS Handbrake mapped, `wheelbri.sh` adds `0x044F/0xB660` and
  `0x044F/0xB695` (run `install-udev-rules.sh` again once for them).
