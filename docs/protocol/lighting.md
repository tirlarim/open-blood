# Lighting

[Protocol contents](README.md)

## Brightness changes on firmware `0x13`

On the WorkShop 8 lighting tab, the operator changed the level from maximum
through the four choices and returned to maximum. The value at offset 8 in
`07 11 00 00 80 00 00 00 <level>` followed `03 → 02 → 01 → 00 → 03`.
All five observed brightness requests and their follow-up calls succeeded.
Every report was 64 bytes. The rest of the brightness report was zero padding.

For each change, WorkShop sent these three reports in order:

| Request prefix | Meaning |
| --- | --- |
| `07 11 00 00 80 00 00 00 <level>` | Brightness request with level `0–3`. |
| `07 0a` | Save the settings record. Also observed at startup. |
| `07 03 03 0b` | Additional follow-up observed after GUI changes. Its function is unconfirmed. |

WorkShop then exchanged `0x05`, `0x2f`, `0x0e`, `0x0f`, and `0x0c`.
The capture does not determine which follow-up reports are required to apply
the brightness or retain it after disconnecting the mouse.

After the last GUI change, the native Windows ARM64 probe sent the zero-padded
read request `07 11`, validated the reply header, and read level `3` from
byte 8. The probe also verified configuration usage `0x04ec` and firmware
version `0x13`.

### Native confirmation on macOS

Sending only `0x11` changed the readback from 3 to 2. Full flash dumps
before and after the live change matched byte for byte. After the zero-padded
`07 0a` report, a new dump showed one changed byte at offset `0x7c08`,
the low byte of word `0x3e04`. Its value went from `03` to `02`.
Restoring and saving 3 returned this flash byte to `03`. The CLI omits
`07 03 03 0b` because `07 11` followed by `07 0a` was sufficient for
readback and storage. The firmware's save routine writes the settings record
starting at word `0x3e00`. It may commit other live settings in that record.

The [macOS Python driver](https://github.com/azac/bloody-a70-macos/blob/69c5b52/driver.py#L14-L30)
for USB ID `09da:518b` uses the same `07 11` and `07 0a` sequence for
all four brightness levels.

## Lighting effects in the button profile

The [Python driver's effect sequences](https://github.com/azac/bloody-a70-macos/blob/69c5b52/driver.py#L32)
upload a 528-word block starting at `0x2600`. The first button table starts
at block offset `word[11] + 36`, as on the tested `09da:5575` device.
Apart from the checksums, the four sequences differ only in the 14 words
immediately before that table. The entire 14-word section in the verified
640-word A70 backup matches the driver's `colors_neonglare` section.
The archived dump contains that section at `0x26bb–0x26c8`.

The two checksums validate the driver's Off, Constant, and Neon Glare
blocks. For Breathing, the declared sums are `1ad5 f70a` and the
computed sums are `1ae5 f6ae`.

On `09da:5575`, a controlled WorkShop capture recorded Lights Off, Constant
Light, Breathing, and Neon Glare System. All four 640-word button blocks
validated with both checksums. The operator saw the new effect immediately
after each selection. Word 10 of the custom header points to the 14-word
section. Its end coincides with the first button table at `word[11] + 36`.
The effect code occupies the high byte of words 0, 2, 4, 6, 8, 10, and 12
within the section.

| Code | WorkShop effect |
| --- | --- |
| `00` | Lights Off |
| `01` | Neon Glare System |
| `02` | Constant Light |
| `03` | Breathing |

`bloody lighting-effect-set` updates these seven bytes in the device's own
custom profile, recalculates the two checksums, and verifies the entire
written block. Bindings and macros are preserved, except for WorkShop's
[sequences that stop key
presses](left-click-programming.md#records-that-hold-these-sequences), which
every save replaces. Lights Off disables lighting on the body. Brightness level
`0` disables the wheel lighting as well.

On macOS, all four effects matched the saved readback. During the first
Lights Off test, a flash write alone left the previous effect active until
USB reconnect. Lights Off and brightness level 2 persisted after reconnect.
Full flash comparisons found changes only in the seven effect bytes, both
button profile checksums, and the brightness byte.

After verifying the flash write, the CLI sends `07 0c` with the saved Key
Response, as WorkShop does after every upload, and then the zero-padded
64-byte report `07 17`. The firmware handler at `0x12e0` loads the lighting settings
for the current button table into RAM. On macOS, Lights Off darkened the
body immediately and left the wheel lit. Sending the same reload after
saving Neon Glare System restored the body lighting immediately. The
restored flash image matched the original byte for byte.

`bloody lighting` reads the saved effect from flash. A separate HID read
of the active effect in RAM remains unverified.

## Lighting engine in firmware `0x13`

These notes come from the Click Programming image (variant 2) and from
tests on the `09da:5575` A70.

The 14-word section holds seven 2-word entries. The firmware reads entry
`n` as `word0 = effect << 8 | R` and `word1 = G << 8 | B`. The custom
record on the test mouse stores red, green, yellow, blue, cyan, magenta, and
white, all with effect `01`. Routine `0ace` copies one entry into bank-0
RAM: `0x46` gets the effect and `0x47`–`0x49` get the three color bytes.
The entry index is RAM `0x26c`. It is loaded from the low byte of
custom-header word 4 and moves with the profile-cycling code at
`114e`–`1163`. On the tested mouse, switching CPI did not change the
lighting.

HID command `07 18` (handler `12e3`) copies report bytes 8–11 into
`0x46`–`0x49` without writing flash. `07 17` reloads the entry from flash.

The LED colour comes from three hardware PWM timers: TC0 on P4.1 drives
red, TC1 on P4.6 drives green, and TC2 on P0.3 drives blue. The board has
four LED pads marked R, G, B, and −. The main loop runs `18a5`, `18d4`, and
`18ed` with `RBANK = 1`, and `1912` then writes `256 − value` from bank-1
RAM `0x13f`–`0x141` into `TC0D`, `TC1D`, and `TC2D`. For a value of 0 it
disables that channel's PWM output and drives the pin high, which leaves
the channel dark. The firmware has no per-LED addressing, so the three
channels carry one colour at a time. The zones differ because the board
wires its LEDs to these lines differently (see the test below).

Routine `18ed` takes the colour from one of three sources:

| Condition | Colour |
| --- | --- |
| Neon Glare (effect `01`) | 7-colour ROM palette at `0x1937`, stepped by `18d4` |
| Bank-0 flag `0x3f.7` set | Bytes `0x47`–`0x49`, the colour from the profile entry or from `07 18` |
| Otherwise | Fixed `ff ff 00` |

Command `07 04` in normal mode (dispatch entry `1374`, unrelated to the
bootloader's `07 04`) sets the flag from report byte 9: bit 1 sets
`0x3f.7` and bit 0 clears it. Bits 2 and 3 of byte 8 set and clear
`0x40.7`, whose purpose is not established. The flag lives only in RAM, so
reconnecting the mouse restores the default.

The effect dispatcher at `1842` uses `0x46 & 3` and drives P4.7 with
software PWM. Each branch compares counter `0x25` with a level in `0x26`
taken from brightness `0xb4` (`00`, `40`, `80`, or `ff`). Breathing and
Neon Glare step that counter over time. The dispatcher also writes P5.6,
but `P5M` configures that pin as an input with a pull-up. Routine `1a7a`
reads it as a button.

Tests on macOS confirmed the colour path. Without `07 04`, sending `07 18`
with effect `02` stopped the animation, and colour bytes `ff 60 00`,
`00 00 ff`, and `00 00 00` left the lighting unchanged. `07 17` restored
Neon Glare. After `07 04 00 00 00 00 00 00 00 02`, `07 18` with effect `02`
and one channel at `ff` lit the test A70's four body LEDs as follows:

| LED | R only | G only | B only |
| --- | --- | --- | --- |
| Rear centre | red | green | blue |
| Right side, rear | violet | blue | off |
| Right side, front | off | red | off |
| Left side | off | green | off |

A second pass checked `00 00 00`, `ff ff 00`, `ff 00 ff`, `00 ff ff`,
`ff ff ff`, `ff 80 00`, and `20 00 00`. Every zone matched the colour
predicted by adding up its single-channel responses, and lower values dimmed
the LEDs in proportion.

Only the rear-centre LED behaves as a full RGB LED. The right rear LED
mixes its own colours from R and G, and the right front and left LEDs
follow only G. One palette colour therefore appears as several colours
around the body. With Neon Glare's yellow (`ff ff 00`) this gives yellow,
violet, red, and green, as observed. The host can choose any colour for the
rear-centre LED. The other zones follow from the same three values and
cannot be set independently.

## Profile palette firmware patch

The stock palette routine `18d4` loads `Y:Z = 0x1937 + index` and reads
two words with `MOVC`. The profile's lighting section uses the same
two-word entry layout. The `profile-palette` patch replaces the address
setup at `18de`–`18e4` with a call to a new subroutine at `0x1e00`,
in the zero-filled words after the code in both mode images:

| Word | Instruction | Purpose |
| --- | --- | --- |
| `1e00` | `CALL 0818` | Set bank-0 flag `0x42.7` when the custom record at `0x2600` is present. |
| `1e01` | `MOV A, #0x0a` | Select header word 10, the lighting section pointer. |
| `1e02` | `CALL 0820` | Point `Y:Z` at the lighting section of the custom or factory record, as `0ace` does. |
| `1e03` | `MOV A, 0x3b` | Load the palette word index from bank-1 RAM `0x13b`. |
| `1e04` | `CALL 023a` | Add the index to `Y:Z`. |
| `1e05` | `RET` | Return to the stock `MOVC` at `18e5`. |

`18de` becomes `CALL 1e00`, `18df` becomes `JMP 18e5`, and `18e0`–`18e4`
become `NOP`. The subroutine also uses bank-0 RAM `0x2c` as scratch, like
the stock callers of `0820`. Neon Glare keeps its timing and still changes
colour at the low point of each breath.

In the SN8 emulator, the stock image stepped through the ROM palette and
the patched image stepped through seven test colours written into the
custom record. `bloody switch-mode click --patch profile-palette --apply`
then installed the patched image on the test A70. After
`bloody lighting-palette-set ff0000 0000ff ff0000 0000ff ff0000 0000ff ff0000`
and `bloody restart`, Neon Glare alternated red and blue on the rear-centre
LED. The right rear LED turned violet on the red steps, and the right front
and left LEDs, which follow only G, stayed dark. The colours stay in flash,
so the mouse shows them without a host.

## Smooth palette firmware patch

The `smooth-palette` patch includes `profile-palette` and turns effect 3
(Breathing) into a linear fade through the seven profile colours.
A generator assembles both patches into
[FirmwarePatches.ixx](../../src/core/device/FirmwarePatches.ixx).

The breathing clock still runs: `186d`–`187f` move the level in bank-1
`0x136` from 0 to 255 and back, with bank-1 `0x127.7` set while it falls.
Four stock words change:

| Word | Change | Effect |
| --- | --- | --- |
| `187d`, `187e` | `XOR A, #1` → `AND A, #1`, `B0BTS0` → `B0BTS1` | The palette index in bank-1 `0x13b` advances at the low point for effects 1 and 3. |
| `1880` | `JMP 1e1c` | For effect 3, P4.7 uses the Constant Light brightness path at `184f` instead of the breathing level. |
| `18ed` | `JMP 1e10` | For effect 3, without the profile indicator (`0x3f.3`) or an effect preview (`0x137.2`), colour comes from the fade routine. |

The fade routine at `1e64` sets `t = level / 2` while the level rises
and `t = 255 − level / 2` while it falls. It reads entry `i` and entry
`i + 1` (wrapping after the seventh) from the lighting section and writes
`a + (b − a) · t / 256` for each channel to bank-1 `0x13f`–`0x141`. The
chip has no multiply instruction, so an unrolled shift-and-add loop
computes the product. One fade takes one breath, and the colour at the
low point is exactly entry `i + 1`, so consecutive fades join without a
step. The routine keeps its state in bank-3 RAM `0x310`–`0x31a`. The
firmware touches bank 3 only in its boot RAM clear at `0x0134`.

In the SN8 emulator with an accelerated clock, each channel changed by at
most 2 per tick, the colour at the high point was the mean of the two
entries, P4.7 stayed on at brightness 3, and Neon Glare and Constant Light
behaved as without the fade. On the test A70,
`bloody switch-mode click --patch smooth-palette --apply`, a rainbow
palette, and `bloody lighting-effect-set breathing` produced a smooth fade
on the rear-centre LED. The other zones fade according to the LED map.

### Effect byte

`smooth-palette` reads three fields from the effect byte of the active
profile entry, which routine `0ace` loads into bank-0 `0x46`:

| Bits | Field | Values |
| --- | --- | --- |
| 0–1 | Effect | The stock effects 0–3 |
| 2–4 | Breathing wave | 0 fade, 1 sine, 2 log, 3 steps, 4 sawtooth, 5 channel mode |
| 5–7 | Breathing speed | 0–7 |

The stock code reads the effect as `0x46 & 3` and compares the whole byte
only with its internal values 4 and 6. A wave is therefore stored only
with Breathing: Lights Off or Constant Light with wave 1 would read as 4
or 6. `bloody lighting-effect-set` clears the wave for other effects, and
`bloody` rejects a record that combines them. Stock Neon Glare compares
`0x46` with 1 at `187d` and would stop stepping its palette with any upper
bit set. `bloody lighting-wave-set` and `lighting-speed-set` therefore read
every word of the patch from the mouse first and refuse on stock firmware.
On the test A70 they refused a build without the speed routine.

### Breathing speed

Stock routine `18a5` sets the breathing speed in bank-1 `0x13d` to 2 when
effect 3 starts (`18c7`), and `186d` adds it to `0x125` on every timer-0
tick. The patch replaces that constant with a call that picks the speed
from a jump table by bits 5–7: 2 (stock), 1, 3, 4, 6, 8, 11, and 15. The
table stays within one 256-word page, as Sonix's own jump-table macro
does, although the datasheet says `B0ADD PCL, A` carries into `PCH` (see
[microcontroller](microcontroller.md#instruction-notes)).

The breathing level advances by one when `0x125` overflows, so a level
step takes `256 / speed` ticks, rounded up because the routine clears
`0x125` on overflow instead of keeping the remainder. Speeds that do not
divide 256 therefore run slightly slower than their ratio suggests: in the
emulator, speed 15 stepped 113 times per 2048 ticks instead of 120.
Finer steps would need a separate phase accumulator with a fractional
speed.

In the emulator, all eight speed fields loaded their table values, and
Neon Glare kept its speed of 4. On the test A70, switching between speeds
visibly changed the rate.

### Brightness waves

With a nonzero wave, the routine holds palette entry `i` for one breath and
multiplies each channel by `wave[t] / 256`, using the phase `t` of the
fade. The waves are 256-byte tables at `0x2000`–`0x21ff`, two bytes per
word, read with `MOVC`:

| Wave | Brightness over one breath |
| --- | --- |
| sine | `(1 − cos(2πt/256)) / 2` |
| log | `ln(1 + 63·tri(t)) / ln 64`, where `tri` rises from 0 to 1 and falls back |
| steps | 0, ⅓, ⅔, and full on the way up and down |
| sawtooth | `t / 255`, then a drop to dark |

Each wave is dark at `t = 0`, where the palette index advances, so the
colour changes while the LEDs are off. In the emulator, every tick of all
four waves equalled `colour × wave[t] >> 8`, and every colour change
happened at `00 00 00`. On the test A70, `lighting-wave-set` showed all
four waves as expected.

The brightness resolution is the 8-bit PWM of each channel, so the darkest
part of a wave moves in visible steps. The colour can change at most once
per lighting tick of the main loop.

### Channel mode

Wave 5 drives red, green, and blue with separate curves instead of a
palette. The first five profile entries then hold the channel settings,
one field per entry, with the red, green, and blue bytes for the three
channels:

| Entry | Field | Meaning |
| --- | --- | --- |
| 0 | Speed | Added to the channel's 16-bit phase at every Breathing level step |
| 1 | Curve | 0 triangle, 1 sine, 2 log, 3 steps, 4 sawtooth, 5 or higher constant |
| 2 | Phase | Offset added to the high byte of the phase |
| 3 | Low | Channel value at the bottom of the curve |
| 4 | High | Channel value at the top of the curve |

Entries 5 and 6 are unused. The hook at `1880` adds each speed to its
phase whenever the breathing level steps, so the effect byte's Breathing
speed (bits 5–7) scales all three channels. At the stock speed, a channel
with speed 128 completes one cycle per breath, and speed 1 takes 128
breaths. The routine that sets the Breathing speed clears the phases, so
the channels start together whenever the effect starts. After a change of
the channel speeds alone, the phases keep running, so channels with the same
speed can keep a different offset than their phase fields.

For each channel, the colour routine computes `p = (phase >> 8) + offset`
and writes `low + (high − low) · curve(p) / 256`, or `high` when the curve
is at 255, to bank-1 `0x13f`–`0x141`. `low` may exceed `high` to invert a
curve. Sine, log, steps, and sawtooth reuse the wave tables. Triangle is
computed and reaches 255 at `p = 127` and `p = 128`. The settings are cached in
bank-3 `0x31c`–`0x32a`, the phases are in `0x32b`–`0x330`, and `0x331` is
scratch.

`bloody lighting-channel-set` changes one channel and selects Breathing
in channel mode. Entering channel mode, by that command or by
`lighting-wave-set channels`, turns all channels off instead of reading the
palette colours as settings.

In the SN8 emulator, with a three-channel sine at speeds 37, 128, and 200
and with log, steps, constant, and inverted ranges, all 3000 ticks of each
run matched the formula, and each phase advanced by its speed per level
step. Fade, the waves, and Constant Light behaved as before. On the test
A70, five scenes matched the LED map: a three-phase sine rainbow, red
triangle only, green steps only, red and blue at speeds 128 and 32, and
steady dim red with a blue sawtooth.

### Processor time

The fade and the waves run in the firmware's main loop, which also polls
the sensor and serves USB. One lighting tick costs a few hundred
instructions for the fade and about the same again for a wave. Channel
mode reads five entries and runs three multiplications, about twice the
work of a wave. The effects
did not change the behaviour of the test mouse, but no test measured
whether they delay its reports. The `smooth-palette` patch is optional,
so users can choose between the stock lighting and these effects.

## Scroll wheel LED

### Stock firmware

The wheel LED has a red die on P5.4 and a green die on P5.5. Both pins are
plain GPIO; the three PWM timers drive the body LEDs. The images of both
modes share the wheel code at the same addresses.

The main loop calls `178f` once per USB frame, that is once per
millisecond. It returns at once while bank-0 flag `0x3f.7` (the host colour
of `07 04`) is set. Otherwise it reads a state from bank-0 `0x2f`, which
routine `07a3` sets to the active mode or profile index plus one, with bit 3
set while the profile indicator `0x3f.3` is on. The jump table at `1795`
maps the state to a colour:

| State | Code | Pins | Colour |
| --- | --- | --- | --- |
| 1 | `17fe` → `1814` | P5.4 | red |
| 2 | `17e5` → `17fb` | P5.5 | green |
| 3 | `17cc` → `17e2` | both | yellow |
| 0, 4, 5, 8 | `17a8` | none | off |
| 6, 7 | `181d`, `181a` | | alternates between two colours |
| 9–11 | `17c0`–`17c6` | | blinks the colour of state 1–3 |

In Click Programming the state follows `1`, `N`, and `3`. On the test A70
in Key Programming the wheel kept the colour of state 1 in every button
profile. Bank-0 flags `0x45.6` and
`0x45.7`, which `07` command handler `12ec` sets, select other blink
patterns.

`17fe`, `17e5`, and `17cc` gate the colour by brightness (bank-1 `0xb4`)
with the millisecond counter in bank-0 `0x15`, which the USB start-of-frame
interrupt increments at `01a5`. Level 1 lights one millisecond in eight,
level 2 four, and level 3 seven, so levels 1 and 2 flash at 125 Hz.

During a USB suspend, the bootloader calls `1634`, which jumps to `1702`.
That routine stops the timers, including T1 (`1773`), and `16c8` writes 0
to P5, so the wheel goes dark.

### Wheel colour firmware patch

The `wheel-color` patch includes `smooth-palette` and mixes red and green
at any level. It needs a faster and steadier clock than the millisecond
routine:

- Toggling the pins once per millisecond showed visible flicker at low
  levels: a level of 16 out of 256 gives about 60 pulses per second.
- The main loop passes `1653` about 156,000 times per second, but unevenly.
  Every millisecond it spends a long stretch in the sensor and USB code, and
  a pulse that starts before it lasts until it ends. Low levels flickered
  at random.
- T1 is unused in both images: its vector at `0x0110` reaches an empty
  routine through `011c`. The patch runs a first-order sigma-delta for each
  channel in the T1 interrupt. Each interrupt adds the target level to an
  8-bit accumulator and lights the pin when it carries. Level 255 stays on.

T1 counts Fcpu/2 and the interrupt reloads it to `0xff9c`. With automatic
re-count (`T1M = 0xf4`), the A70 measured about 68,600 interrupts per
second. Without automatic re-count (`0xf0`), T1 stops after each overflow
until the reload, which gave about 27,800 interrupts per second, and the
wheel stayed lit for about a millisecond at random times. A 240 fps camera
recorded those flashes at level 1 in a dark room. With automatic re-count
they disappeared, and no level from 1 to 255 of either colour showed
flicker. Measured from T1 at the start of each interrupt, the longest delay
was about 600 T1 counts, and none exceeded 1024. By instruction count, the
interrupt takes about a tenth of the processor time.

The stock code still picks the state. These words change:

| Word | Change |
| --- | --- |
| `011c` | The T1 vector calls the sigma-delta interrupt. |
| `1653` | The main-loop head starts T1 whenever it is off, as after reset or a suspend. |
| `17a8` | Off clears both target levels. |
| `17fe`, `17e5`, `17cc` | The red, green, and yellow paths skip the brightness gating. |
| `1814`, `17fb`, `17e2` | The colour points load slot 1, 2, or 3. |

A slot reads its colour from word `0x2478` of the custom CPI record. When
that word holds `5743`, words `0x2479`–`0x247b` hold slots 1–3 as
`green << 8 | red`. Otherwise the slot takes its stock colour. The level is
scaled by the brightness: all at level 3, half at level 2, an eighth at
level 1, and nothing at level 0. The routine keeps its state in bank-3 RAM
`0x340`–`0x34a`.

Every CPI record in our flash dumps, including those WorkShop wrote,
leaves words 32–35 and 53–127 at zero. The checksums cover these words, so
`bloody` recomputes them. A disabled record (word 0 = `0000`) keeps the
factory presets in use, so `wheel-color-set` creates the record disabled
when it is missing. CPI edits that rebuild the record from the factory one
carry the colours over.

In the SN8 emulator, every image started T1 from the main loop and reached
the interrupt through its vector. The pin duty matched the slot colours,
the stock colours without the marker, the four brightness levels, and the
off states. On the test A70, `wheel-color-set` changed the wheel at once and
the mouse kept its factory CPI presets. In Click Programming, `1`, `N`, and
`3` showed `ff4000`, `20ff00`, and `ff9000`. In Key Programming the wheel
showed slot 1 in every button profile.
