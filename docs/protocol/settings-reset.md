# Settings reset in normal mode on firmware `0x13`

[Protocol contents](README.md)

The WorkShop button-page Reset sent the following zero-padded 64-byte
reports to the normal device. The captured brightness was 3.

| Request prefix | Effect |
| --- | --- |
| `07 2f 01 24` | Clear the custom CPI marker at word `0x2400`. |
| `07 2f 01 26` | Clear the custom button marker at word `0x2600`. |
| `07 11` | Read active brightness. |
| `07 11 00 00 80 00 00 00 03` | Set the same brightness. |
| `07 0a` | Save the settings record. |
| `07 00` | Restart the device. |

The first Mac dump after the WorkShop Reset showed both markers cleared.
The uploaded contents, including the F8 pair, were still present. Firmware
loads the factory CPI record at `0x1966` or the factory button record at
`0x199c` when the corresponding custom marker is disabled. WorkShop later
recreated enabled profiles with its own values.

`bloody reset` keeps the current brightness, writing it to the settings
record if it differs from the saved level. It clears and verifies the
custom markers that are set, sends `07 00`, and waits for a new USB
registry entry at the same location with a working normal-mode HID
interface.

A mouse that never got a custom record holds firmware code at both
addresses, for example `2d00` and `6092`. On families `02b0`, `02b4`,
`02b8`, `02d4`, `04a4`, `04bc`, and `04cc` the factory LED effects follow
that code. OpenBlood therefore clears a word only if its low byte is `a4`
or if it is `ffff`, which an interrupted save leaves.

Mice with separate LEDs get WorkShop's default button record instead of a
cleared button marker, since their LEDs can stay dark without a custom
record. OpenBlood writes it without the [sequences that stop key
presses](left-click-programming.md#records-that-hold-these-sequences). See [the notes on their factory
effects](custom-records.md#factory-effects-of-the-separate-leds).

On the A70, macOS read `09da:5575` after the restart, the active CPI preset
was factory preset 1, the button profile was factory, and brightness
remained 3. The only flash changes were `a4a4` to `0000` at words `0x2400`
and `0x2600`. Writing back the original profiles restored the initial
flash image byte for byte. On 2026-12-29, `bloody reset` on an A70 whose
firmware had just been installed changed no word of its flash, in either
programming mode. After the first save, a reset cleared only the markers.
This path starts in normal mode. Sending
`07 00` to the bootloader previously left the device in bootloader mode.
