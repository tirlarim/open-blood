# Settings reset in normal mode on firmware `0x13`

[Protocol contents](../../PROTOCOL.md)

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
record if it differs from the saved level. It clears and verifies both
custom markers, sends `07 00`, and waits for a new USB registry entry at
the same location with a working normal-mode HID interface.

On the A70, macOS read `09da:5575` after the restart, the active CPI preset
was factory preset 1, the button profile was factory, and brightness
remained 3. The only flash changes were `a4a4` to `0000` at words `0x2400`
and `0x2600`. Writing back the original profiles restored the initial
flash image byte for byte. This path starts in normal mode. Sending
`07 00` to the bootloader previously left the device in bootloader mode.
