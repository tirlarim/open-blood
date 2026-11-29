# Sensor calibration

[Protocol contents](../../PROTOCOL.md)

## Manual sensor calibration on firmware `0x13`

WorkShop exposes integer levels 1–16 in **Calibration** mode. The manual
level is 16 minus the low nibble of the code. Bit 6 selects Calibration
mode. The WorkShop trace showed `0x8c` when switching to **Preset** and
`0xcc` when returning to level 4 in **Calibration**. Moving the slider
to level 1 in Calibration sent `0xcf`.

WorkShop displays level 16 and disables the slider in **Preset**. In a
separate test, selecting Preset with a previous manual level of 1 sent
`0x8f`. Returning to Calibration restored level 1 in WorkShop and sent
`0xcf`. Only the mode bit changed. The low nibble retained the manual
level while Preset was selected.

The zero-padded `07 13` request reads the active code in byte 8 of the
feature reply. To apply a level, use `07 13 00 00 80 00 00 00 <code>`,
with bit 7 set in the code as in WorkShop's live writes. The live reply
can include that bit. The mode and level use the same encoding after USB
power-up.

The low byte of word 31 in the selected CPI profile holds the startup code.
On the test A70, custom word `0x241f` originally held `0x004c` for level
4. Factory word `0x1985` held `0xff00` for Preset mode. WorkShop sent
`07 0a` after moving the slider to 1. The flash image remained unchanged,
and the mouse loaded level 4 after reconnecting. The next WorkShop launch
reapplied the level it had remembered and uploaded a CPI block with
`0x004f` at word `0x241f`. The startup upload changed this word and the
two checksums.

`bloody calibration-set` saves the code with bit 7 clear to the custom
CPI block, updates its two checksums, and verifies the block before the
live `07 13` update. The A70 reported level 8 immediately and again after
reconnecting. The full flash comparison found changes at words
`0x2402`, `0x2403`, and `0x241f`. Restoring level 4 reproduced the
original flash image.

## Automatic sensor calibration on firmware `0x13`

WorkShop first shows the instructions. After confirming them, the operator
holds the left mouse button and moves the mouse in a Z pattern. Pressing
the button starts the measurement. Releasing it ends the measurement and
updates the displayed Calibration level.

The table shows the feature reports from one run. All reports are 64 bytes
with zero padding. The mouse was in Preset mode before the measurement.

| Stage | Report prefix |
| --- | --- |
| Start measuring | `07 12 00 00 00 00 00 00 80` |
| Read before stopping | Request `07 13`, reply `07 13 00 00 00 00 00 00 8c 8d 00` |
| Stop measuring | `07 12` |
| Apply the result | `07 13 00 00 80 00 00 00 cd`, then `07 0a` |

In the `07 13` reply, byte 8 still held the Preset code `0x8c`. Byte 9
held the measurement `0x8d`. The firmware's `0x12` handler at `0x12fc`
sets the measurement enable bit. While enabled, the sensor loop at
`0x1c08` tracks the minimum of a five-bit value taken from the sensor
samples. When it records a new minimum, it sets bit 7 on the result.
The Z pattern is the operator's movement instruction. The measured value
comes from the sensor samples.

In this run, WorkShop used the measured offset `0x0d` to form code
`0xcd` with the Calibration mode bit set. The slider displayed
`16 − 13 = 3`. After stopping, a later `07 13` reply reported
the active code `0xcd` and idle measurement value `0x1f`. Read the result
before stopping, because the firmware resets the measurement when disabled.

After WorkShop closed and USB power was disconnected, the A70 returned to
the original level 4. A full flash comparison reproduced the initial image.

### Measuring on macOS

`bloody calibration-auto` brackets the movement with two Enter presses.
WorkShop uses the left button to control the same measurement interval.
The host sends stop before starting a new measurement and checks for the
idle value `0x1f`. On completion it reads byte 9, sends stop, and
checks for the idle value again. On cancellation it stops and checks
the idle value before returning. A result requires bit 7 and a
five-bit offset from 0 to 15. The optional `--save` uses the existing
manual write path for the resulting level.

On macOS, a Z sweep with the left button held produced level 5. With
`--save`, the active and saved levels both read back as 5. The flash diff
covered the calibration byte and its two checksums. Restoring level 4
reproduced the baseline image. A separate Z sweep with the buttons
released produced level 3. Ctrl+C and closed input also returned the
sensor to the idle value `0x1f`.

A run with the A70 held above the surface returned level 16. The reply
cannot distinguish this case from a level 16 result obtained on a
surface. The command rejects missing and out-of-range codes.
