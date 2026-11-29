# Bloody A70 protocol

## Verified device identities

| State | VID:PID | Configuration usage | Firmware byte |
| --- | --- | --- | --- |
| Before the recovery | `09da:5575` | `ff32:04ed` | `0x0f` |
| After the recovery | `09da:5575` | `ff32:04ec` | `0x13` |
| After the second recovery | `09da:5575` | `ff32:04ef` | `0x13` |

The Windows guest lists the vendor-defined HID collection at `MI_02&COL05`
after recovery. The same unit previously appeared as `09da:d022` during the
failure. The normal configuration code in the response to `0x02` was `0x04ec`
before the recovery.

Read-only probes verified device identity, brightness 3 and the raw slot
table after the second recovery. The configuration family remained
`0x04ec`. Write and backup behavior on the `ff32:04ef` interface is
unverified.

## Verified reads on macOS

Use feature report ID `0x07` on USB interface 2. The tested macOS report length
is 64 bytes, including the ID. To read a field, send a zero-filled report
starting with the report ID and opcode, then request the reply with the same
report ID. Check the returned length and both header bytes before parsing.
Offsets in this document start at zero and include the report ID.

| Opcode | Confirmed response fields on firmware `0x0f` and `0x13` |
| --- | --- |
| `0x1f` | Bytes 10–11 hold the configuration usage in little-endian order. Byte 12 is the firmware version. |
| `0x11` | Byte 8 held the brightness level, which was 3 on the test unit. |
| `0x02` | Bytes 20–21 held the firmware family code in little-endian order. Bytes 24–55 held sixteen slot/value pairs. Physical button mappings and action codes require further verification. |

These are single read transactions. The observed slot pairs do not contain a
restorable profile.

## Memory backup on firmware `0x13`

The feature reports below are 64 bytes with zero padding. Addresses count
16-bit words. The reply echoes the eight-byte header, followed by 56 bytes of
little-endian memory words.

| Purpose | Request prefix |
| --- | --- |
| Read a memory window | `07 02 00 <address-hi> <address-lo> 60 00 00` |
| Temporarily open reads | `07 25 00 00 52 49 18 22 01` |
| Close reads | `07 25 00 00 52 49 18 22 00` |

Read address `0x0200` before opening reads and after closing them. Its
payload is all zero when closed and contains firmware bytes when open.
The CLI advances 24 words per request, verifies the eight overlapping bytes
where present, and compares two readings of the full range
`0x0000–0x3fff`. It saves 32,768 bytes with no report headers. This format
captures the memory exposed by HID. Restoration is unverified.

## WorkShop 8 startup on Windows ARM64

Captured on 2026-11-23 with the 32-bit WorkShop 8 process and firmware
`0x13`. Windows used 64-byte buffers with `HidD_SetFeature` and
`HidD_GetFeature`. The API returned success for the transactions below.
All offsets include the report ID.

* `07 1f` followed by 62 zero bytes returned a header beginning
  `07 1f 00 00 00 00 00 00 00 22 ec 04 13`. This confirms the
  configuration usage and firmware version fields on the recovered unit.
* The application sent `07 11 00 00 80 00 00 00 03` with zero padding,
  then `07 0a` with zero padding. The first report matches the brightness
  write format documented for related Bloody mice. The startup trace alone
  does not establish the effect of `0x0a` or persistence after unplugging.
* The application requested `07 2f 00 24` and `07 2f 00 26`, both with
  zero padding. Their responses echoed the first four bytes and began
  their payload with `a4 a4 ff ff` and `a4 a4 a4 a4`, respectively.
  The data behind these headers and its relationship to button assignments
  remain to be verified.
* Startup also sent opcode `0x0d`. See the CPI section for the fields
  confirmed by a controlled sensitivity change.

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

### Lighting effects in the button profile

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
written block. The remaining bytes, including bindings and macros, are
preserved. Lights Off disables lighting on the body. Brightness level
`0` disables the wheel lighting as well.

On macOS, all four effects matched the saved readback. During the first
Lights Off test, a flash write alone left the previous effect active until
USB reconnect. Lights Off and brightness level 2 persisted after reconnect.
Full flash comparisons found changes only in the seven effect bytes, both
button profile checksums, and the brightness byte.

The CLI sends the zero-padded 64-byte report `07 17` after verifying the
flash write. The firmware handler at `0x12e0` loads the lighting settings
for the current button table into RAM. On macOS, Lights Off darkened the
body immediately and left the wheel lit. Sending the same reload after
saving Neon Glare System restored the body lighting immediately. The
restored flash image matched the original byte for byte.

`bloody lighting` reads the saved effect from flash. A separate HID read
of the active effect in RAM remains unverified.

### Lighting engine in firmware `0x13`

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

## DPI on firmware `0x13`

A controlled WorkShop test switched from 1000 × 1000 DPI to 3200 × 3200
and back. The 64-byte feature transactions succeeded. WorkShop sent these
zero-padded reports before saving the profile.

| Displayed setting | Request prefix |
| --- | --- |
| 3200 × 3200 | `07 0d 00 00 00 00 00 00 04 04 40 40 48 11` |
| 1000 × 1000 | `07 0d 00 00 00 00 00 00 04 00 40 40 16 11` |

Byte 9 selects a preset by zero-based index for the observed transitions.
Byte 12 carries that preset's sensitivity code in both examples. The other
fields were constant. These measurements do not establish independent X and Y
scaling or the mapping of codes to DPI outside the two measured values.

WorkShop then read the header for word address `0x2400` with `07 2f 00 24`,
entered write mode with `07 20 00 00 00 00 00 01`, and transferred eight
chunks. The write requests start with
`07 2f 79 24 <offset> 80 00 00`, where `offset` is
`00, 10, 20, 30, 40, 50, 60, 70` in hex. Each carries 32 bytes at offsets
8–39. WorkShop finalized the block with `07 2f 01 24 00 00 00 00 a4 a4`,
sent `07 13 00 00 80 00 00 00 cc`, and left write mode with `07 20`.
The purpose of the `0x13` follow-up remains unverified.

The 256-byte upload decodes into 128 little-endian words:

| Word index | Observed meaning |
| --- | --- |
| 0–1 | Header words `ffff ffff` in both uploads |
| 2 | Sum of words at indices 4–127, modulo 65536 |
| 3 | Sum of each word at indices 4–127 multiplied by its index, modulo 65536 |
| 4 | Enabled preset count minus one |
| 5 | Saved initial preset index, changed from `4` to `0` |
| 6–20 | Triples `40 40 16`, `40 40 1a`, `40 40 23`, `40 40 2c`, `40 40 48` |
| 30 | `0011`, also sent at byte 13 of the live report |

The checksums changed from `92b3 98d6` to `92af 98c2`. Word 5 was
the only changed data word. The first two words were `0040` for each
preset in this test.

The same five entries were shown in WorkShop as 1000, 1200, 1600, 2000,
and 3200 CPI in order, with linked X and Y. The factory codes for the same
five values are `0017`, `001b`, `0024`, `002e`, and `004a`.

The saved custom block has header word 1 set to `ffff`. The confirmed
values of word 0 are `a4a4` for enabled and `0000` for disabled. Both
checksums cover words 4–127, so a disabled record can still contain valid
presets. The CLI reads the factory table at word `0x1966` and the custom
table at word `0x2400`. It uses the saved marker and checksum validation
to report the recognized profile source. The initial index comes from
flash.

With the first preset selected, disabling the fifth preset in WorkShop
changed word 4 from `0004` to `0003`. The two checksum words changed from
`92af 98c2` to `92ae 98be`. All preset triples stayed intact, including
the fifth at words 18–20 (`0040 0040 0048`). The enabled entries are the
first `word[4] + 1` slots. WorkShop exposed five custom slots and allowed
disabling them from the end of the list.
On macOS, `cpi-profile` and `raw cpi-profile` both showed the fifth entry as
disabled and retained its saved 3200 × 3200 CPI value.

### Saved X and Y sensitivity

The WorkShop resolution sliders show 100–12000 CPI in 100 CPI steps.
The `Enabled X/Y` checkbox lets the operator edit each axis separately.
One 1000 × 2000 CPI edit was captured in the WorkShop
upload. The next two pairs were verified by reading the custom record
twice directly from the device after closing WorkShop. The tests used
`ff32:04ec` with firmware `0x13` and four enabled presets.

| WorkShop X × Y CPI | X scale word | Y scale word | Shared code |
| --- | --- | --- | --- |
| 1000 × 2000 | `0020` | `0040` | `002e` |
| 2000 × 1000 | `0040` | `0020` | `002e` |
| 1500 × 2000 | `0030` | `0040` | `002e` |

The first edit also sent `07 0d 00 00 00 00 00 00 03 00 20 40 2e 11`
with zero padding. For the observed pairs, the first two preset words
scale X and Y independently in units of 1/64 of the resolution represented
by the third word. For `002e`, the observed scales `0020`, `0030`, and
`0040` map to 1000, 1500, and 2000 CPI. The matching `07 0d` fields are
bytes 10–12. The flash comparison found changes in the edited triples and
their checksums. The other preset values, count, and startup index stayed
the same.

With X and Y equal in every preset, the operator applied the profile and
then cleared `Enabled X/Y` and applied again. WorkShop sent the same
64-byte `07 0d` report and read back the same `0x2400` header with
checksums `92ae 98be`. It skipped the table upload after the checkbox
change. This is consistent with `Enabled X/Y` being a WorkShop editor
control. The mouse stores the axis values for each preset.

### Decoding CPI across the slider range

The conversion routine in the installed WorkShop 8 executable is at
virtual address `0x45d238` (image base `0x400000`). The initializer at
`0x45ba48` builds the sensor table at word offsets 89–150, indexed by
100 CPI increments from 100 to 6200. Its entries agree with all five
factory triples read from the A70.

The current WorkShop encoder uses two encodings:

| Preset | Code and scale |
| --- | --- |
| Linked X/Y up to 6200 CPI | Code `floor((CPI + 22) / 44) - 1`, with both scales set to 64. |
| Scaled axes | The code selects a base CPI from the sensor table. Each scale is the requested axis CPI divided by the base, multiplied by 64 and rounded to the nearest integer. When X exceeds 6200, this WorkShop build uses base 6200 and code `0091`. |

`cpi-profile` displays the nominal settings rounded to the nearest 100
CPI, matching the WorkShop controls. For linked custom entries it
validates the result by re-encoding it. Factory and scaled entries use
the sensor table. The last table entry supplies the base for scale values
above 64. `raw cpi-profile` retains the words for diagnosing settings
outside the recognized encodings.

After a WorkShop edit, the Windows probe read and verified the saved table
twice on the physical A70. The new triples were `0005 0040 001b`,
`002c 0040 006d`, and `007c 004c 0091`. They decode to 100 × 1200,
3200 × 4700, and 12000 × 7400 CPI, respectively.

### CPI encodings of other sensors

WorkShop 8 encodes a preset in `sub_45D740`, which selects an encoder by a
sensor number. `sub_44298C` gives each firmware family its sensor number, a
CPI limit, the MCU, and the highest report rate.
[research/workshop/workshop-family-table.csv](research/workshop/workshop-family-table.csv)
lists them for every family, from running the function in an emulator. The
encoders return the X word, the Y word, and the code of a preset:

| Sensor number | Images | Encoding |
| --- | --- | --- |
| 3327 | BC3332-A | The A70 encoding above. Linked axes: `(CPI + 22) / 44 - 1`. |
| 3326 | BC3332-S | The same scheme with `(CPI + 22) / 43 - 1` and a table up to 5000 CPI. |
| 3325 | PMW3325 | One code per axis, `(CPI + 22) / 43 - 1`, and code `0`. |
| 3389, 9800 | PMW3389, A9800 | One code per axis, `(CPI + 25) / 50`, and code `0`. |
| 3360 | PMW3360 | One code per axis, `(CPI + 50) / 100`, and code `0`. |
| 3050 | A3050 | Steps 250, 500, … 2000. Code `0x80` + step number from 1, scales in sixteenths. Capped at 3900. |
| 3305 | PMW3305, PMW3307 | Steps 388, 787, 1192, 1582, 1974, 2359, 2749, 3153. Code `0x80` + step index, scales in sixteenths. |
| 3104 | PMW3104 | Linked axes only: code `(CPI + 16) / 30.4`, scales 64. Above 3200, scales of 3200 with code `106`. |

The tables come from the initializer `sub_45BA48`. Its BC3332-A table
matches `kScaledCpiCodes` entry for entry. The factory records of all 248
accepted images decode to plausible presets. The highest factory preset
reaches the sensor's limit for the PMW3389 (16000), the A9800 (8200), and
the PMW3325 (5000). Factory records of the step sensors store the step
number without bit `0x80`. The PMW3360 factory presets decode to 900, 1100,
1500, 1900, and 11900 with WorkShop's encoder, one step below round values.
That family has not been checked on a mouse.

The CPI limit in `sub_44298C` is below the factory presets of some
families, as it is for the A70: 6200 against the 12000 that WorkShop's
slider offers. OpenBlood accepts edits up to the higher of the limit and the
highest factory preset, and up to 12000 on the A70.

Words 36–52 of each custom CPI record that WorkShop writes hold 7, then the
encoding of 50 to 800 CPI in steps of 50, as the low byte of the X word and
the code in the high byte. On the A70 this gives the fixed table that the
captures showed. The live `07 0d` report carries the high bytes of the X and
Y words at bytes 14 and 15, which the PMW3389 needs above 12750 CPI.

Several values share one encoding on the step sensors. OpenBlood shows the
value in steps of 100 that gives the same words, so an edit reads back as
entered.

### Physical CPI buttons

The physical buttons `1` and `N` are remappable. In the tested button
profile, `1` was assigned `CPI+` and `N` was assigned `CPI-`. These
actions change the active preset index on the mouse. The selected
entry in the current CPI profile supplies the X and Y sensitivity
settings. The difference between adjacent CPI values depends on the
preset table.

On the A70 with firmware `0x13`, WorkShop reported `1000 × 1000 →
1200 × 1200 → 1000 × 1000` after one press of `1` and one press of `N`
in that order. The operator did not use Apply. The WorkShop observer
logged no report-ID-7 `HidD_SetFeature` or `HidD_GetFeature` calls during
a repeat of the sequence. That observer covered feature reports only.

The operator also observed that a preset selected with the mouse buttons
returned to the saved initial 1000 CPI after a power disconnect.

### WorkShop startup and live CPI input reports

At startup, WorkShop reapplies the preset it last remembered. This
overrides the active preset selected using the mouse buttons while
WorkShop was closed. In a separate operator test, WorkShop was closed
with 2000 CPI selected, then the active preset was changed using the
mouse buttons. The next WorkShop launch restored the 2000 CPI preset.
The location where WorkShop remembers that selection is unverified.

Two Windows ARM64 traces started before WorkShop 8 opened on firmware
`0x13`. The first launch showed 3200 CPI. A direct query before the second
launch reported 2000 CPI. Both runs recorded the same ordered sequence
of 80 feature calls and responses. In both captures, WorkShop sent
`07 0d 00 00 00 00 00 00 04 04 40 40 48 11` with zero padding to select
index 4, the 3200 CPI preset in that profile.
The feature trace contains no `0x0d` reply. WorkShop also read the custom
CPI header with `07 2f 00 24`. The returned checksums `92b3 98d6` matched
the previously captured profile with initial index 4. The mouse reported
3200 CPI again after the second launch.

A separate listener opened the A70 vendor HID collection `MI_02&COL05`
(`ff32:04ec`) with read access while WorkShop remained open. It recorded
four 64-byte input reports beginning with `07 01` during a single
`N` press followed by a single `1` press. The separate USB ETW capture
recorded 64-byte interrupt transfers on endpoint `0x83` of interface 2.

| Button event | Byte 4 | Byte 12 | WorkShop CPI after the press |
| --- | --- | --- | --- |
| `N` press | `02` | `0b` | `2000 × 2000` |
| `N` release | `00` | `03` | |
| `1` press | `01` | `0c` | `3200 × 3200` |
| `1` release | `00` | `04` | |

In these four reports, the low three bits of byte 12 match the zero-based
preset index. Bit 3 is set on the press and clear on the release.

### Requesting the active CPI preset

On Windows with `ff32:04ec` and firmware `0x13`, start listening for
input reports on the vendor HID collection. Send a 64-byte feature
report beginning with `07 06` and padded with zeros. The idle mouse
returns a separate 64-byte input report beginning with `07 01`, with
`00` at byte 4. Mask byte 12 with `0x07` to get the zero-based active
preset index. With WorkShop closed, this returned index 3 after one
physical press of `N`. Before that press and after the next WorkShop
launch it returned index 4. These indices match 2000 and 3200 CPI in
the observed custom table. The query returns the selection index. To
display its X and Y CPI values, the CLI decodes the corresponding row of
the saved preset table. Independent live changes to the values of a preset
have yet to be observed.

The same query works on macOS using an IOKit input report callback.
The macOS test returned active index 4 (3200 CPI) while the saved
startup index remained 3 (2000 CPI).

The answer depends on status reporting. In HID traces of the A70 with
firmware `0x13` on macOS and Windows, taken without WorkShop, `07 06`
alone got no `07 01` report within 500 ms. After
`07 09 00 00 00 00 00 00 01` turned status reporting on and 100 ms
passed, the same request was answered within 3 ms. The earlier Windows
observation was probably made while WorkShop had left reporting on. The
engine therefore turns reporting on, accepts a status report that arrives
during the 100 ms wait, otherwise sends `07 06`, and turns reporting off
again with zero-padded `07 09`. In the macOS traces of `cpi-profile`, the
status report now arrives about 345 ms after the first record instead of
about 855 ms.

#### Flags in byte 2 of the status report

Byte 2 of the `07 01` status report is usually `00`. The meaning of its
bits is unknown. A Windows HID trace of the A70 with firmware `0x13`
recorded this status report on the first launch of the Windows app:

```text
07 01 f0 00 00 00 07 00 00 03 e8 11 00 01 …
```

Its other fields matched the mouse: preset index 0, report-rate code
`11`, and button profile 0. It was the only status report of that read.
The CPI read then rejected any report with a nonzero byte 2, so the app
showed no active preset. The active button profile read had already
ignored bits 4–7 of byte 2 since it was added. Both reads now ignore bits
4–7 and reject a report with any of bits 0–3 set, which no usable report
has shown.

Open questions:

- What bits 4–7 mean, and whether they are set together or one at a time.
- Whether the mouse sets them after its first status report, after a
  reconnection, or after another host changed its state.
- Whether bits 0–3 are ever set in a report whose fields are valid.

A trace with `OPEN_BLOOD_HID_TRACE=1` and `bloody trace-show` shows byte
2 of each status report.

### Selecting a preset for the current session

`bloody cpi-select` reads the profile in use and sends one zero-padded
`07 0d` feature report. Bytes 8–13 carry the enabled count minus one, the
zero-based preset index, the two scale bytes, the sensor code, and the
report-rate code from table word 30. The command confirms the new index
using `07 06` and the `07 01` input report.

With four custom presets enabled on the tested A70, macOS sent
`07 0d 00 00 00 00 00 00 03 03 40 40 2c 11` to select preset 4
(2000 × 2000 CPI), and `07 0d 00 00 00 00 00 00 03 00 40 40 16 11`
to restore preset 1 (1000 × 1000 CPI). The saved startup index remained
zero. Three verified flash images taken before switching, while preset 4
was active, and after restoring preset 1 matched byte for byte. The CLI
rejected the disabled fifth preset. Factory selection report construction
is covered by a test with the factory table. Live verification used the
custom table.

### Saving the startup preset

`bloody cpi-startup` reads the custom CPI block twice, validates the enabled
marker and both checksums, and checks that the requested preset is enabled.
It replaces word 5 and recomputes words 2 and 3. The command uploads the
entire block at `0x2400` with `07 20` and `07 2f`. It writes `ffff` as the
first word in the chunks and publishes `a4a4` in the final report. It then
leaves write mode and verifies the entire saved block with two reads. The
verified sequence omits the live selection `07 0d` and the WorkShop follow-up
`07 13`. An already-saved selection skips the upload.

On macOS, saving preset 4 changed words `0x2402`, `0x2403`, and `0x2405`
in the full flash image. Preset 1 remained active until the USB cable was
unplugged. After reconnecting, preset 4 was both active and saved at startup.
The CLI rejected preset 5 while it was disabled.

### Saving a preset's X and Y values

`bloody cpi-set` encodes the three words for the requested custom preset and
recalculates the two checksums. It uses the same upload and verification as
`cpi-startup`. Linked values up to 6200 CPI use the WorkShop linked encoding.
For scaled values, Open Blood uses the larger axis as the base, capped at
6200 CPI, and rounds each scale to the nearest integer. This applies the
same 6200 CPI limit to either axis. All other preset words and the startup
selection are preserved.

The mouse keeps the CPI values it loaded until it receives a selection.
WorkShop sends `07 0d` with each CPI upload. After the upload, `cpi-set`
sends `07 0d` for the active preset, built from the saved table, and confirms
the preset index. On the A70 in Left Click Programming, saving
12000 × 12000 at the active preset 1 sent
`07 0d 00 00 00 00 00 00 04 00 7c 7c 91 01`.

The tested A70 retained linked 1300 × 1300 and independent 3200 × 4700
presets after a USB power cycle. The full flash comparison covered the two
preset edits and the enabled count change below. It found differences only
in the edited fields and their checksums.

### Changing the enabled preset range

`bloody cpi-enable` and `bloody cpi-disable` update word 4 of the custom
profile and its checksums. The word stores the highest enabled zero-based
index. Enabling adds the next row. Disabling removes the last row while
preserving its X and Y values and retaining an enabled startup preset.

On the tested A70, one press of the physical `1` button assigned to CPI+
moved from preset 4 to preset 5 after enabling preset 5 and reconnecting.
After disabling preset 5 and applying preset 4 with `cpi-select`, another
press left preset 4 active. Preset 5 stayed disabled across the subsequent
power cycles.

### Choosing the profile source

`bloody cpi-custom enable` commits the custom block with the `a4a4` marker.
`bloody cpi-custom disable` commits it with the `0000` marker. Both use the
verified custom-profile upload and compare the saved block on readback.
The marker sits outside the checksums. The full flash comparison after
disabling the profile showed a change only at word `0x2400`.

The factory profile had startup preset 1 and the custom profile had
startup preset 2 during testing. After disabling the custom profile and
reconnecting, the A70 selected preset 1. After enabling it and reconnecting
again, the A70 selected preset 2. Reinstating the original startup preset
and selection restored the original flash image byte for byte.

## Reporting Rate on firmware `0x13`

A WorkShop 8 capture covered all five slider positions on the A70.
Each Apply used the same code in byte 13 of the `07 0d` report and in
word 30 of the custom CPI block at `0x2400`.

| WorkShop rate | Device code |
| ---: | --- |
| 125 Hz | `0x08` |
| 250 Hz | `0x04` |
| 500 Hz | `0x02` |
| 1000 Hz | `0x01` |
| 2000 Hz | `0x11` |

The firmware loads the rate from word 30 of the selected CPI block at
startup. Byte 11 of the `07 01` status report returned by `07 06`
holds the active code. The rate applies across the presets in a CPI
profile. `bloody report-rate` shows the saved and active settings.

`bloody report-rate-set` updates word 30 at absolute word address
`0x241e` and recalculates the two custom CPI checksums. It uploads and
verifies the complete CPI block through the same path as `cpi-startup`.
The live `07 0d` request reuses the current preset index and its stored
CPI fields with the new rate code. This sequence skips the `07 13`
follow-up seen in the WorkShop capture.

The A70 reported 500 Hz immediately after the native write, with preset
4 still active. The flash dump differed only at words `0x2402`,
`0x2403`, and `0x241e`. After reconnecting USB the active and saved
settings both read 500 Hz. Restoring 2000 Hz returned the flash image to
its original state. These checks verify the configured rate. The USB
packet interval remains unmeasured.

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

## Key Response on firmware `0x13`

The factory and custom button profile headers start at flash word addresses
`0x199c` and `0x2600`. Firmware uses the custom header when the low byte of
its first word is `0xa4`. Otherwise it uses the factory header. The low byte
of header word 6 holds one Key Response setting for all button tables in
the selected profile. CPI preset selection is independent of this setting.

The WorkShop slider shows 0–16 ms in 1 ms increments. The stored low byte
is the number of milliseconds plus one. The initial flash image had
`0x0001` at custom word `0x2606` with WorkShop showing 0 ms. WorkShop
uploaded `0x0008` at 7 ms and `0x0011` at 16 ms. After the 16 ms test,
two matching reads showed that only this word and the two custom button
profile checksums at `0x2602–0x2603` had changed. The factory header
still held `0x0001` at word `0x19a2`. Restoring 0 ms in WorkShop
returned the entire flash image to its initial state.

WorkShop applies Key Response changes only when the user selects Apply.
This saves and activates the selected delay in one operation. Apply uploads
the button profile, then sends a 64-byte feature report beginning with
`07 0c 00 00 00 00 00 00 06 80`.
WorkShop also sent this report at launch with the initial 0 ms setting.
Byte 10 contains the delay code. The `0x0c` handler writes it to
bank 0 RAM address `0x25`. The firmware also loads that RAM byte from
the selected button profile on startup. `bloody key-response` reads the
saved setting through the flash window protocol.

### Saving Key Response on macOS

`bloody key-response-set MS` requires a valid, enabled custom button
profile. It derives the block length from header word 13, adds ten words
and rounds up to a 16-word boundary. Both stored checksums must match
before the command edits the low byte of word 6 and recalculates them.

The command uploads the complete block through `07 20` and `07 2f`.
The chunks use `ffff` in both marker words. Two finish reports publish
the markers at `0x2600` and `0x2601`. After leaving write mode, the command
verifies the complete block with two matching flash reads. If the delay
was already saved, it skips the flash upload.

The command then sends `07 0c`. Byte 8 carries the button table limit
from the high byte of profile word 4, and byte 10 carries the delay code.
The firmware uses bit 7 of byte 9 to queue a button table change. The
command leaves that bit clear to keep the current table selected.

The macOS test saved 7 ms and read it back in the same USB session. A full
flash comparison found changes at `0x2602`, `0x2603`, and `0x2606` only.
The mouse retained 7 ms after disconnecting and reconnecting USB. Setting
0 ms again restored the original flash image byte for byte.

## Side buttons on firmware `0x13`

Changing the Back side button to F8 uploaded a 1,504-byte block starting
at word address `0x2600`, with the same 16-word chunk format as DPI. The
two checksum words were `8dbe e99c` and matched the DPI checksum formula.
WorkShop sent two end reports, `07 2f 01 26 00 00 00 00 a4 a4` and
`07 2f 01 26 01 00 00 00 a4 a4`, before leaving write mode. The default
profile later read from flash was 1,280 bytes and verified with the same
checksums. In both profiles the last indexed section plus ten words,
rounded up to a multiple of 16 words, gave the verified block length.
The uploaded profile contained the following paired action words:

| Location in the F8 profile | Words | Action |
| --- | --- | --- |
| `0x26db–0x26dc` | `2141 2041` | F8 |
| `0x26dd–0x26de` | `2510 2410` | Mouse Forward |
| `0x273b–0x273c` | `2508 2408` | Mouse Back in the other table |

In the later default button profile, the first table moved by 12 words
and held `2508 2408` for Back and `2510 2410` for Forward. The first
table starts 36 words after the index stored at word 11 of the block.
Its first six words are the left, right and middle mouse action pairs.
The inspector checks this prefix before decoding the next two pairs.

The first table in the verified 640-word A70 backup also contains
`2627 262e`, `2625 262e`, and `262a 262e` at zero-based slots 8, 9,
and 10. These pairs match the [Bloodless button table](https://github.com/jmcjm/Bloodless/blob/d0e5d55/PROTOCOL.md#button-table)
and the A70 WorkShop labels `CPI+`, `CPI-`, and `Mouse specific key` for
the top buttons. `3` was reserved as the mouse trigger for profile switching
in this configuration. The documented Back-to-F8 capture provides a keyboard
binding example on the A70. Bloodless also documents modifier and key
sequences for copy and paste on V7/V7M. Their execution on the A70 remains
unverified.

The [A60cir protocol notes](https://github.com/Vakarux12/bloody-sn8encode-re/blob/master/PROTOCOL.md)
describe comparable reports. [Bloodless](https://github.com/jmcjm/Bloodless)
documents the configuration of a different Bloody family.

## Full Key Programming on firmware `0x13`

The high byte of header word 4 is the highest zero-based profile index.
Header words 7 and 8 point to directories for button pairs and wheel
actions. The entry for each profile points to its table. A factory header
uses a `0x4000` flag on the directory pointers and reads its first profile.
A custom directory can point several profiles to the same table.

| Table | Position | Verified encoding |
| --- | --- | --- |
| Button pairs | Pairs 0–4 | Left, right, middle, Back, Forward |
| Button pairs | Pairs 8–10 | Physical `1`, `N`, `3` |
| Wheel | Word 0 | Scroll Down (`262c`) |
| Wheel | Word 1 | Scroll Up (`262b`) |

In WorkShop, the middle-click assignment of `A` used `2104 2004`. The
wheel test assigned F9 to Up and F10 to Down. The wheel entries became
`c085 c081` in Down/Up order. Each pointed to a key tap sequence. The F9
sequence at word `0x81` was `2142 2810 2042 262f`. Restoring the original
wheel and middle-click assignments reproduced the original logical profile
block in the WorkShop upload.

#### Keyboard and wheel click assignments

The tested English WorkShop `KeyboardPanel` layout defines 103 clickable
key regions. Its numeric IDs match USB HID keyboard usages. The shipped
`Keyboard.xml` catalog contains 114 keyboard usages under
`Simulator=6`, including international keys and Right GUI beyond the
English layout. The CLI accepts these usages by name. The [USB HID Usage
Tables](https://usb.org/sites/default/files/hut1_7.pdf) identify the
standard keyboard usages.

WorkShop wrote Keypad Enter as `2158 2058` and Print Screen as
`2146 2046`. These use `2100 | usage` and `2000 | usage` like
letter and function keys. Left Shift used the modifier pair
`2302 2202`. Modifier usages `e0–e7` use the corresponding single bit
in the low byte of `2300` on press and `2200` on release.
The captured wheel assignment of Left Shift was
`2302 2810 2202 262f`. It uses the same tap delay as ordinary keys.

Wheel assignments have one table word per direction. One WorkShop
upload assigned Middle Button to Up using the sequence
`2504 2404 262f` and Back to Down using `2508 2408 262f`.
The CLI writes and recognizes wheel click sequences in this format.
On macOS, Open Blood assignments emitted HID press and release events
for Left Shift (`07:e1`) and Keypad Enter (`07:58`). Rolling Up
emitted middle-button events (`09:03`). Rolling Down emitted Back
button events (`09:04`).

#### Applying a button table

Byte 7 of the `07 01` live status report holds the active button profile
index in bits 0–2. In `07 0c`, byte 8 holds the highest saved table
index, byte 9 holds the requested index with its high bit set, and byte 10
holds the saved Key Response code. `bloody button-profile-select`
validates the saved button and wheel table pointers, sends this report,
and checks the live index. `bloody button-set` uses the same report with
the current index to reload the active table after saving. On firmware
`0x13`, the mouse reported each of the seven requested profiles. Two
verified 32,768-byte flash backups taken before and after selection
matched byte for byte.

After selecting `N` as the mouse trigger in WorkShop under
**Other Settings → About Software → Configure**, the saved tables
showed Profile Switch on `N` and No Setting on `3`.
Comparing the two uploads showed that WorkShop writes `262a 262e`
into the new trigger's slot and `262e 262e` into the old slot in
each physical button table. The table directories, other assignments,
and wheel tables were identical. Open Blood uses the same update,
recomputes the two profile checksums, and reloads the current table.

In **Keyboard hotkey** mode, applying the WorkShop settings released the
physical trigger and restored the ordinary per-profile bindings for that
button. After WorkShop received a keyboard shortcut for M2, it sent
`07 0c 00 00 00 00 00 00 06 81 01` without a flash upload. The keyboard
event is handled by WorkShop. The mouse receives the ordinary live
profile selection. In **Working application** mode, bringing a Notepad++
window to the foreground sent `07 0c 00 00 00 00 00 00 06 82 01` for M3.
No flash upload accompanied the application switch.

Disabling M7 in WorkShop lowered the saved highest table index from
`06` to `05`. WorkShop rebuilt the directories with six entries and
sent `05` as the table limit in `07 0c`. The compiled record for this
configuration has six selectable slots. On macOS, the CLI rejected
selection of profile 7. After Open Blood moved the trigger to `3`, one
press cycled from M6 to M1. Restoring `N` reproduced the six-profile flash
image byte for byte.

In **Mouse specific key** mode, WorkShop only disables a contiguous
tail of the profile list. Turning off M3 also turned off M4–M7. The
resulting upload contained two profiles. WorkShop restored the M3 test
binding when it uploaded all seven again.

Open Blood retains the original directories and changes the enabled count
in the high byte of header word 4. The original wheel directory starts
after the physical button pointers and their two-word wheel tables.
The distance between the directory starts, divided by three, gives the
number of stored profiles in this layout. The CLI checks the directories
and their pointers before using that count. The active limit is still
the one in word 4. The CLI uses the stored count when checking whether
an edited table is shared, including by a disabled profile.
On the A70, reducing seven enabled profiles to two changed only word 4
and the two checksums. The mouse cycled from profile 2 to 1 and kept the
two-profile limit after restart. Re-enabling all seven restored the M3
test binding and the original flash image.

A separate edit that restored the M2 label from **CycleTest** to
**Gaming2** sent the live apply report without a flash upload.
This label edit is handled on the host.

When other profiles share the edited table,
the CLI appends a private copy and updates only the selected directory
entry. Additional tables and wheel key sequences are appended without
moving existing sections. The CLI copies the footer to the new logical
end and recomputes both checksums.

On firmware `0x13`, an upload that grew the custom record from 640 to
864 words erased the tail from `0x2960` to `0x29ff` even though the
last 16-word transfer ended at `0x295f`. The CLI preserves the existing
bytes after the logical record, rounds the write to complete 256-word
erase blocks, and verifies the resulting bytes across the full write
range. The logical record size and checksums still exclude the
preserved tail.

On macOS, middle click emitted `A` and one upward wheel step emitted `B`
immediately and after USB reconnect. Full flash comparisons confirmed
that the tables for profiles 2–7 matched their original bytes. The CLI
restored both default actions. A separate lab restore reproduced the
initial flash image byte for byte.

### No Setting, Reverse Y-axis, and CPI Cycling

A single WorkShop Apply on the first Full Key Programming profile
captured these button assignments. Both checksums validated.

| Input in the capture | WorkShop action | Press and release words |
| --- | --- | --- |
| Middle click | No Setting | `262e 262e` |
| Upper side button | Reverse Y-axis | `260b 262e` |
| `N` | CPI Cycling | `2626 262e` |

The original CPI+ and CPI- assignments use `2627 262e` and
`2625 262e` respectively. The CLI accepts `--none` and the CPI
actions `up`, `down`, and `cycle`. With five presets enabled, CPI
Cycling on macOS changed active preset 5 to preset 1. After disabling
preset 5 and restarting, the same action changed preset 4 directly
to preset 1. CPI- then left preset 1 active. The live HID status
identified each selected preset during the run.

The CLI decodes Reverse Y-axis. With the captured words set
on the A70, moving the mouse away from the operator produced negative
HID Y counts both before and after pressing the assigned button.
Upward wheel steps also retained positive HID wheel counts across a
separate toggle test. Middle click set to No Setting produced no button
event during the macOS test.

On Windows, WorkShop saved the same Reverse Y-axis pair on the lower
side button. Operating that button produced no visible change in
pointer or wheel direction with WorkShop open or after closing it.
The A70 still reported the binding in flash after returning to macOS.

### Office, media, and other assignment captures

The button table points to sequences with `c000 | word_offset`.
A sequence ends with `262f`. In these captures, `262e` in the
release entry means that release has no separate action.

| WorkShop option | Saved button action |
| --- | --- |
| Office keyboard shortcuts | Press sequence `2301 21xx 262f`. Release sequence `20xx 2201 262f`. The modifier is left Control. See the usage table below. |
| Delete | Keyboard press `214c`, release `204c`. |
| Double Click and Triple Click | Two or three left-button press/release pairs (`2501` and `2401`) in a press sequence, with `2840` between events. |
| Triple Fire | Press sequence `2501 2814 2401 2850 408f 2802 2501 2814 2401 2850 7f8f 2802 2501 2814 2401 2850 262f`, then `262e` on release. Contains three left-click pairs, delays, and two movement words. OpenBlood adds `260c` in front, see [Movement lock in sequences](#movement-lock-in-sequences). |
| Open Web | A press sequence beginning with the GUI modifier and R, followed by keyboard usages for `https://hub.bloody.com` and Enter. It uses keypad slash and decimal for the URL separators. WorkShop did not prompt for a URL. The observed effect in Windows was the Run shortcut. |
| All Minimum | Press sequence `2308 280a 2110 2896 2010 280a 2208 262f`, then `262e` on release. Sends the left GUI modifier and M, the Windows Minimize All shortcut. |
| Screen Capture, Mouse Gestures, Open a file, Paste Text, Minimum, Maximum | Each saved `262e 262e` in its tested button entries. The on-device table alone cannot distinguish them from No Setting. |

Two further profile uploads confirmed the same press and release
sequences for every named Ctrl shortcut in the Office menu. The only
variable in these sequences is the keyboard usage `xx`.

| WorkShop action | Shortcut | Usage `xx` |
| --- | --- | --- |
| Cut | Ctrl+X | `1b` |
| Copy | Ctrl+C | `06` |
| Paste | Ctrl+V | `19` |
| Search | Ctrl+F | `09` |
| Select All | Ctrl+A | `04` |
| Redo | Ctrl+Y | `1c` |
| Undo | Ctrl+Z | `1d` |
| New File | Ctrl+N | `11` |
| Open File | Ctrl+O | `12` |
| Save File | Ctrl+S | `16` |
| Print | Ctrl+P | `13` |

The Open Web press sequence starts with
`2308 2840 2115 2840 2015 2840 2208 2840`. It then taps each URL
key with `21xx 2804 20xx 2804`. It uses left Shift
(`2302 2804`, then `2202 2804`) around the semicolon usage `33`
to type the colon. The slash usage is `54`, the decimal usage is
`63`, and the final Enter usage is `28`. The sequence ends in
`262f`; the release entry is `262e`.

The A70 emitted left Control and keyboard C press/release events for the
CLI Copy binding on macOS. Double Click and Triple Click emitted two and
three left-button down/up pairs respectively. The CLI can also write the
captured Triple Fire and All Minimum sequences. macOS applications
choose how to handle the resulting input.
Triple Fire also emitted three left-button down/up pairs, with pointer
movement between pairs.
Raw keyboard reports on macOS confirmed `4c` for Delete and modifier
bit `08` with key `10` for All Minimum. The All Minimum reports pressed
the modifier, pressed and released M, and then released the modifier.
The test editor window minimized in macOS.

#### WorkShop host profile

The active Windows configuration was stored under
`Accounts/Guest/UserLog/Mouse/<device>/English/kernel4/0/Mouse.xml`
in the WorkShop installation. For this capture, directory `0`
was Full Key Programming Profile 1. The file retained distinct
actions even where the mouse flash contained `262e 262e`.

| WorkShop action | `Mouse.xml` entry |
| --- | --- |
| Mouse Gestures | `Simulator=2`, `Object=1`, `MacroName=Mouse.gestures` |
| Screen Capture | `Simulator=16`, `Object=1` |
| Open a file | `Simulator=20`, `Object=0`, file path in `MacroName` |
| Paste Text | `Simulator=21`, `Object=0` |
| All Minimum | `Simulator=24`, `Object=0`. WorkShop also compiled the GUI+M sequence into flash. |
| Minimum | `Simulator=24`, `Object=1` |
| Maximum | `Simulator=24`, `Object=2` |

The shipped `Data/Mouse/English/Scripts/Gestures Library/Mouse.gestures`
contains 16 XML gesture records. Its six assigned actions match the
tested dialog configuration. Up and Down use Play/Pause and Mute.
Left and Right use Cut and Paste. Right–Left and Left–Right use the
WorkShop browser and media-player entries. The remaining ten gestures
use No Setting.

The Paste Text dialog stored the test text in
`Data/Mouse/Forms/PasteTextForm/TextStrings/Text1.txt` under the WorkShop
installation. The tested Paste Text button entry did not contain that text.

With WorkShop open in Windows, the test file opened, Screen Capture
opened the WorkShop capture UI, and the middle-button gesture ran
through WorkShop. All three stopped responding after WorkShop closed,
with the same assignments still saved on the mouse. They require a host
process to implement the corresponding action.
The Windows Notepad test showed the same dependency for Paste Text,
Minimum, and Maximum. Each worked while WorkShop was open, and each
stopped working after it closed.

#### Multi-Media Hot Keys

Consumer Control bindings use `3400 | usage` for press and
`3000 | usage` for release. The WorkShop default `Keyboard.xml`
stores these usages under `Simulator=7`. WorkShop uploads on the A70
confirmed all 18 Consumer Control pairs. Their usages match the shipped
catalog.

| WorkShop option | Usage | A70 press / release in WorkShop uploads |
| --- | --- | --- |
| Back | `224` | `3624 3224` |
| Next | `225` | `3625 3225` |
| First Stop (browser) | `226` | `3626 3226` |
| Refresh | `227` | `3627 3227` |
| Search | `221` | `3621 3221` |
| My Favorite | `22a` | `362a 322a` |
| Web Browser | `223` | `3623 3223` |
| E-mail | `18a` | `358a 318a` |
| Media Player | `183` | `3583 3183` |
| Previous Track | `0b6` | `34b6 30b6` |
| Next Track | `0b5` | `34b5 30b5` |
| Second Stop (playback) | `0b7` | `34b7 30b7` |
| Play/Pause | `0cd` | `34cd 30cd` |
| Mute | `0e2` | `34e2 30e2` |
| Volume + | `0e9` | `34e9 30e9` |
| Volume - | `0ea` | `34ea 30ea` |
| Calculator | `192` | `3592 3192` |
| My Computer | `194` | `3594 3194` |

Sleep and Shut down used `Simulator=8` with Generic Desktop System
Control usages in the active mouse profile. WorkShop uploaded Sleep
as `3982 3882` (System Sleep) and Shut down as `3981 3881` (System
Power Down). The mouse buttons were left untouched until the bindings
could be replaced. The [USB HID Usage Tables](https://usb.org/sites/default/files/hut1_7.pdf)
define both usages.

The Mute binding toggled mute on macOS. Both Stop bindings match the
captured press and release words on readback. The OS or application
decides whether a usage triggers its corresponding action.

On macOS the A70 also emitted Consumer Control press and release
events for Browser Forward (`0c:0225`) and Calculator (`0c:0192`)
with the CLI bindings. Calculator did not open in that test.

#### Sniper Rifle

WorkShop ships six XML templates as `DefaultLog/<kernel>/Sniper/SniperN.amc`
under its mouse data directory. Each template in `kernel4` matched the
same-numbered template in `kernel3` byte for byte. The `KeyDown` and
`KeyUp` scripts describe the press and release sequences observed in
the profile uploads. In Profile 2, selecting a number from the WorkShop
right-click menu assigned the stock preset directly. This menu has no
template editor.

| Option | Press | Release |
| --- | --- | --- |
| Sniper Rifle 1 | `2628` | `2629` |
| Sniper Rifle 2 | `2502 2628 262f` | `2402 2629 262f` |
| Sniper Rifle 3 | `2502 2810 2402 2628 262f` | `2402 2629 262f` |
| Sniper Rifle 4 | `2502 2878 2402 2878 2502 2864 2402 2628 262f` | `2402 2629 262f` |
| Sniper Rifle 5 | `2502 28e6 2501 2810 2401 2832 2402 280a 262f` | `262e` |
| Sniper Rifle 6 | `2501 2810 2401 2832 2120 2810 2020 2832 2114 2810 2014 2832 262f` | `262e` |

Firmware `0x13` handles `2628` by enabling the CPI override and `2629`
by clearing it. The override uses the low nibble of the byte loaded
from CPI profile word `0x24` as an index into the 16 words at
offsets `0x25–0x34`. Each word supplies one shared X/Y scale byte
and one sensor register byte. The captured custom profile had index
7 and word `0840` at offset `0x2c`. Release restores the CPI values
for the active normal preset.

`bloody button-set <input> --sniper <1-6>` writes the captured stock
sequence on the right or either side button. `--cpi hold` remains an
alias for preset 1. On macOS, the top side button
set bit 7 of byte 6 in the `07 01` live status report while held and
cleared it on release. The selected normal preset index remained 0
throughout the test.

With CLI assignments on macOS, preset 2 emitted right-button down and
up events and enabled the CPI override for the same interval. Preset 6
emitted a left-click pair followed by press and release events for
keyboard usages `20` and `14` (3 and Q on a US keyboard).
Presets 3 and 4 emitted one and two right-button click pairs respectively
before activating the override. Both cleared it on physical release.
Preset 5 emitted right-button down, a left-button click pair, and
right-button up, with the CPI override clear throughout.

## Left Click Programming on the A70

The tested Click Programming firmware identifies as `ff32:04ef`.
The physical `1`, `N`, and `3` buttons select what the next physical
left click does. With WorkShop closed and the A70 attached to macOS,
one left click in mode `1` emitted one Button 1 down/up pair. In
mode `N` it emitted two Button 1 pairs. After assigning the bundled
**M-Right key** COMBO to `3`, one left click in that mode emitted
one Button 2 down/up pair. These events came from the A70's HID device.
WorkShop prepared and installed the programmed action on the mouse.
After restoring the triple-hit preset and restarting on macOS, mode
`3` turned the wheel LED yellow and one physical left click emitted
three Button 1 down/up pairs. Pressing `1` returned to regular clicks.

For both the M-Right key upload and the return to the triple-hit
preset, Apply wrote a custom record starting at flash word `0x2600`.
The `07 2f 79` reports carried 16 words each. WorkShop deferred
both `a4a4` markers until the data was sent, closed write mode, and
sent `07 0c` with payload prefix `06 80 01`. The uploaded records
matched the existing sum and weighted-sum checksum calculation.

Word 5 identifies the custom Click Programming record. Its value is
`0000` with **Switch Left / Right Button** off. Turning the switch on
changed word `0x2605` to `0080` and updated only the two checksums.
Word 11 points to a directory whose
first three words correspond to `1`, `N`, and `3`. The directory
was at relative word `0x00b7` in the M-Right key upload and `0x00c9`
in the triple-hit upload. Offsets in the directory are relative to the
start of the record. For entries of the form `c000 | offset`, the low
14 bits point to a sequence terminated by `262f`.

| Selector | Uploaded entry | Sequence or visible action |
| --- | --- | --- |
| `1` | `262e` | WorkShop labels this uneditable. The mouse sends the normal left click. |
| `N` | `c08a` | `2501 2608 2814 2401 2608 2850 2609 4000 2501 2608 2814 2401 262f` |
| `3`, M-Right key | `c097` | `2502 2840 262f` |
| `3`, triple hit | `c097` | `2501 2608 2814 2401 2608 2850 2609 4000 2501 2608 2814 2401 2608 2850 2609 4000 2501 2608 2814 2401 262f` |
| `3`, four combos | `c097` | The quadruple sequence uses the same click and gap words as the double and triple sequences, with three gaps. |

The `3` reference used the same relative address in these uploads,
while the words at that address changed. The directory offset and
later section offsets also changed. These tests covered the bundled
COMBO examples above. The general script
instruction set, other script actions, and LED encoding remain open.

The factory Click Programming record starts at word `0x1988`. Word 5
is `0010` and word 11 is `4010`, a directory reference with flag
`4000` and relative offset `0010`. Its first three entries are
`262e c085 c081`. The factory sequences use `2501 2819 2401` per
click, `2855` between clicks, and `262f` at the end. The supported
factory assignments are double hit for `N` and triple hit for `3`.

`bloody click-programming` reads both regions twice on `ff32:04ef`
firmware `0x13`. It checks the custom record size and checksums, then
shows the saved assignments and the profile in use. It reads the
saved swap flag from the custom header.

`bloody click-programming-set` writes the presets without WorkShop's
movement words, as described in [Movement lock in sequences](#movement-lock-in-sequences).
It reuses the requested sequence when it already exists. Otherwise it appends the sequence and copies the footer
to the new end of the record. It updates the footer reference, the
selected directory entry, and both checksums. The same sequence can be
selected from either `N` or `3`. Before writing, every button record edit
rebuilds the record in WorkShop's layout, as described in
[Rebuilding the button record](#rebuilding-the-button-record).

`bloody click-programming-swap` changes bit `0x0080` of header word 5
and recomputes the checksums. Both commands preserve the other words
in the affected erase blocks, verify the flash readback, then apply
the profile with `07 0c`. The preset upload and the swap are supported
on `ff32:04ef` firmware `0x13`. Without an enabled custom profile, the first
change starts from WorkShop's default click record.

On the A70, the CLI assigned M-Right key to `N` and four combos to
`3`. With the swap off, the physical left button sent one right-click
pair in `N` and four left-click pairs in `3` immediately after applying
the assignments. The right-button press and release reports were 66 ms
apart in the CLI test and 138 ms apart in the earlier WorkShop-programmed
test. The capture recorded HID report times only.

After enabling the swap and restarting, mode `1`
sent Button 2 from the physical left button and Button 1 from the
physical right button. Mode `3` then ran the four-click sequence
from the physical right button.

### Other settings in Left Click Programming

On 2026-11-27, a WorkShop 8 trace in Left Click Programming covered a
RESET, three ordinary assignments, the swap, Key Response, a lighting
effect, brightness, CPI, the report rate, manual calibration, and a final
RESET. Each setting used the same reports and the same record words as in
Full Key Programming:

| Step | Reports | Flash words |
| --- | --- | --- |
| N → four combos | Button upload, `07 0c 00 00 00 00 00 00 06 80 01` | The whole record. WorkShop rebuilt it with the longer `N` sequence and moved the later sections. |
| Back → Tab | Button upload, `07 0c` | `0x26e6 0x26e7`: `2508 2408` → `212b 202b`, and the checksums. |
| Middle → Forward | Button upload, `07 0c` | `0x26e4 0x26e5`: `2504 2404` → `2510 2410`, and the checksums. |
| Switch Left / Right Button | Button upload, `07 0c` | Word 5: `0000` → `0080`. |
| Key Response 7 ms | `07 0d`, button upload, `07 0c` with `08` in byte 10 | Word 6: `0001` → `0008`. |
| Breathing | Button upload, `07 0c` | The seven effect words, `01xx` → `03xx`. |
| Brightness 1 | `07 11 00 00 80 00 00 00 01`, `07 0a`, `07 03 03 0b` | None. |
| Preset 2 at 1600 | `07 0d`, CPI upload, `07 13` | `0x240b`: `001a` → `0023`. |
| 250 Hz | `07 0d` with `04` in byte 13, CPI upload, `07 13` | `0x241e`: `0002` → `0004`. |
| Calibration level 4 | `07 13 00 00 80 00 00 00 cc`, `07 0a` | None. The next CPI upload saved `004c` at `0x241f`. |

Key Response sent one upload when Apply was selected, although the
WorkShop slider moved in single steps.

The RESET sent the six reports listed under
[Settings reset](#settings-reset-in-normal-mode-on-firmware-0x13), with
the same marker words. After the restart and the reattach, WorkShop
uploaded both records without an Apply. The CPI record kept 1600, 250 Hz,
and level 4, and brightness stayed at 1. The button record kept the swap
and Key Response 7 ms. The assignments and the lighting effect returned
to WorkShop's defaults.

WorkShop's default click record after the RESET is
[`a70-click-buttons.bin`](resources/profiles/a70-click-buttons.bin). Its
0x29d words are padded with zeros to 0x2a0. Like the Full Key default, it
holds seven profiles in the high byte of word 4, pointers without the
`0x4000` flag, `ffff` in word 12, and the start of the ten end words in
word 13. Word 5 is `0000`. The click directory at word 11 holds
`262e c08a c097` with the double and triple hits of the factory record,
encoded with the `2608 2814` click and `2850 2609 4000` gap words of the
WorkShop presets.

The `07 05` reply lists the record addresses that the firmware uses. In
both modes, bytes 9–24 hold eight little-endian words:

| Bytes | Full Key Programming | Left Click Programming | Meaning |
| --- | --- | --- | --- |
| 9–10 | `3000` | `3000` | Unknown |
| 11–12 | `03e8` | `03e8` | Unknown, 1000 |
| 13–14 | `2400` | `2400` | Custom CPI record |
| 15–16 | `2600` | `2600` | Custom button record |
| 17–18 | `3e00` | `3e00` | Settings block with brightness at `0x3e04` |
| 19–20 | `1966` | `1952` | Factory CPI record |
| 21–22 | `3ff0` | `3ff0` | Unknown |
| 23–24 | `199c` | `1988` | Factory button record |

These match the catalog addresses of each image.

OpenBlood uses the Full Key Programming commands for these settings in Left
Click Programming. `button-set` edits the table that all seven profile
entries share, in place, and applies it with `07 0c` and `80` in byte 9.
It keeps `1`, `N`, and `3`, whose `2610`, `2611`, and `2612` words select
the click mode. Starting from each captured upload, the CLI edits for Back,
Middle, the swap, Key Response, and Breathing reproduce the next upload word
for word. Without an enabled custom record, the first edit starts from
WorkShop's default click record.

On the A70 in Left Click Programming, Back on Tab, Middle on Forward,
Key Response 3 ms, and Breathing changed 14 words: the checksums,
word 6, the seven effect words, and the two assignment pairs. Restoring
the four settings returned the flash image to its initial state byte for
byte. `button-set n` was rejected without a write. After `bloody reset`, the
mouse loaded its factory records. `click-programming-swap on`,
`key-response-set 7`, and `cpi-custom enable` then rebuilt the flash image
that WorkShop had left, byte for byte. The physical button events were not
checked.

On 2026-11-29 on macOS, with WorkShop closed, Back on Tab was recorded in
both modes on firmware `0x13`. Both firmware variants have the same three
HID report descriptors, apart from the configuration usage. In both modes
the A70 sent Tab (`07:2b`) on the boot keyboard interface. It held Tab
while Back was held, and released it with the button: for 3.26 s in Full Key
Programming and 2.99 s in Left Click Programming. Short presses lasted
129–160 ms in Full Key Programming and 132–169 ms in Left Click Programming.
Neither mode sent the key as a fixed-length tap.

In Left Click Programming, one double or triple hit stopped every keyboard
assignment until the mouse restarted. Afterwards, each press of Back sent
one empty boot keyboard report and Forward on U sent none. Mouse buttons,
motion, and later click sequences still worked. Selecting `1`, applying the
table again with `07 0c`, or saving the assignment again did not help. The
flash still held `212b 202b`. `bloody restart` or unplugging the USB cable
restored Tab. On the same day, with M-Right key (`2502 2840 262f`) on `3`, a
right click from `3` left Tab working, and the double hit from `N` that
followed broke it again. The WorkShop presets add `2608` after each
press and before each gap, and `2609 4000` after each gap, so a triple hit
has five `2608` words and two `2609` words. M-Right key has neither word.

#### Movement lock in sequences

The cause is the movement word `4000` in each WorkShop gap, not `2608` or
`2609`. The disassembly below is from the decrypted
`A60cir_P3332A_4EC_2_13` image. Variant 0, for Full Key Programming, has the
same handlers at the same addresses.

The interpreter at `0df1` dispatches on the high nibble of the word and,
for `2x` words, on the low nibble of the high byte. `26xx` words go through
a 48-entry table at `0e2e` indexed by the low byte.

| Word | Handler | Effect |
| --- | --- | --- |
| `21xx` key press | `0fec` | Skipped when RAM bit `0x44.6` is set. Otherwise sets the usage bit. |
| `20xx` key release | `0fc8` | Clears the usage bit. Does not check `0x44.6`. |
| `24xx`, `25xx` mouse buttons | `1025`, `102d` | Do not check `0x44.6`. |
| `4xxx`–`7xxx` movement | `0eb2` | Skipped when `0x44.6` is set. If the low byte of flash word `0x3ff3` has bit 0 set and `0x44.7` is clear, it sets `0x44.6` and still moves this once. |
| `2608` | `0f42` | When the selected click mode's bit is set in `0x3a`, waits for half of the mode's byte at `0x35 + mode`. Otherwise does nothing. |
| `2609` | `0f5c` | Sets a context flag that makes the next movement word take its X offset from `0x31 + mode`. |
| `260c` | `0f22` | Sets `0x44.7`, which exempts later movement words from the lock. |
| `262d`, `262f` | `1175`, `117d` | Clear `0x44.7`. |

`0x44.6` is in bank 0. The interpreter runs with `RBANK` 2, and its clear
routines (`0c8e`, `0ca2`, `0cb6`) clear bank 2 only. Nothing else clears the bit,
so it stays set until the mouse restarts. Then every key press from the
button table or a sequence is skipped, while releases still send reports.
On the test A70, flash word `0x3ff3` read `ffff`, and the update images leave
`0x3ff0`–`0x3fff` zero. Whether WorkShop or an activation writes this block
remains open.

The WorkShop presets contain `2609 4000` and no `260c`, so the first gap of
a double or triple hit sets the lock. Triple Fire contains `408f` and
`7f8f` and no `260c`. On 2026-11-29, with Triple Fire on the middle button
in Left Click Programming, Back sent Tab before one Triple Fire and only
empty reports after it. The factory click sequences (`2501 2819 2401`,
`2855`) contain no movement words.

On the same day, two experimental sequences kept Tab working after each
click. One was the double hit without `2609 4000`, and the other was
WorkShop's triple hit with `260c` in front. The double hit without those
words took 126 ms from the first press to the last release, the same as
WorkShop's double hit.

OpenBlood writes the bundled double hit, triple hit, and four combos with
the gap `2401 2608 2850`, without `2609 4000`. It keeps WorkShop's
adjustable `2608` delay and does not use `260c`. Saving any preset to `N`
or `3` also rewrites a WorkShop preset on the other selector.
`bloody click-programming` reads both encodings and marks the WorkShop
presets that lock keyboard assignments. The swap change leaves the
sequences as they are, so its edits still reproduce the WorkShop uploads.
WorkShop's fourth reference, which no click mode selector uses, keeps its
four combos. After the fix, Back on the A70 sent Tab after a double
hit, a triple hit, and 33 rapid clicks with a held press in mode `3`.

Triple Fire moves the pointer by X +1 and Y +15 after the first shot and by
X −1 and Y +15 after the second, so it pulls the pointer down between shots.
With WorkShop's sequence, the first Triple Fire after a restart applied only
the first pull, and later ones applied none. OpenBlood writes Triple Fire
with `260c` before WorkShop's sequence and reads both forms. On 2026-11-29
on the A70, each of two Triple Fires sent both pulls, and Back sent Tab
before, between, and after them.

### Rebuilding the button record

WorkShop writes the custom button record in one order in both programming
modes. After the header and two zero words come the sequences, then the
36-word section at word 11 with 16 references and the lighting effect, the
button tables, the button table directory, the two-word wheel tables, the
wheel directory, the auxiliary table and its directory, five three-word
entries, and ten end words that point to those entries. References to
sequences carry `c000` and occur only in the 16 references and in the
button and wheel tables. The auxiliary table holds no absolute addresses:
when WorkShop moved it by 0x23 words, its contents stayed the same.

WorkShop stores the sequences that the button tables reference first, then
those of the 16 references, and stores identical sequences once. After
`N` → four combos it dropped the double hit, which nothing referenced, and
`N` and the fourth reference shared the four combos.

Before each write, OpenBlood rebuilds the record in this order from what
the references reach. Sequences that nothing references are dropped, along
with words that earlier appends left between the entries and the end words.
The words after the record stay erased, as after a WorkShop upload. A record
in another layout is written as edited. Rebuilding every captured WorkShop
upload and both default records returns them unchanged, and rebuilding the
default click record with four combos on `N` matches WorkShop's sequences
and references word for word.

On the A70 in Left Click Programming, the record carried a right-click
sequence and an old footer from an earlier edit. Saving `N` again rebuilt
it, and the flash image matched the one WorkShop had left byte for byte.
Setting `N` to right click shortened the record from 0x29d to 0x293 words,
and returning to the double hit restored WorkShop's image again.

### COMBO and Oscar compatibility

The older Super Combo editor creates sequences of input events and
delays with one-shot, held-repeat, and toggle-repeat modes. Oscar adds
variables, conditions, loops, and jumps. The manuals describe editor
behavior. The general binary instruction format for the A70 remains
undocumented in the sources reviewed here.
[Bloody manuals for Super Combo and Oscar II](https://www.bloody.com/tw/bloody6-manual.asp)

The WorkShop `.amc` templates examined under
`DefaultLog/<kernel>/Sniper/` are UTF-16 XML. They contain separate
`KeyDown` and `KeyUp` scripts. The A70 receives compiled words in its
button record and emits HID events without WorkShop. The source file,
the compiled words, and the emitted HID events represent three
different formats. Compatibility between Oscar II and Oscar III
compiled output on the A70 remains unverified.

Bloodless documents V7/V7M sequence references and elementary actions,
including keyboard shortcuts and double click. The AMC Sens Converter
edits movement commands in existing files. The Bloody7 research
provides a file decoder that can help inspect packaged resources. The
review did not identify a public compiler for arbitrary Oscar scripts
targeting the A70.
[Bloodless sequence notes](https://github.com/jmcjm/Bloodless/blob/main/PROTOCOL.md#sequences-macros-c-on-two-mice)
[AMC Sens Converter](https://github.com/BoranCanOzel/Bloody-AMC-Sens-Converter)
[Bloody7 file decoder](https://github.com/Vakarux12/bloody-sn8encode-re#tools)

## Settings reset in normal mode on firmware `0x13`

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

## Creating the custom records on firmware `0x13`

After a mode switch or a recovery, the custom CPI record at `0x2400` and
the custom button record at `0x2600` have no `a4a4` marker. After a
Reset, both markers are `0000`. The firmware then uses the factory
records, and an edit needs a custom record to change.

On 2026-11-27, WorkShop 8 in Full Key Programming was started with no
mouse, and the A70 in Key Programming with factory records was then
attached to the VM. Without any action in WorkShop, it read the button
header with `07 2f 00 26`, uploaded `0x2600` with its remembered
assignments, and set both button markers. It then applied the brightness
and the button table with `07 0a` and `07 0c 00 00 00 00 00 00 06 80 01`,
selected the CPI preset with `07 0d`, uploaded `0x2400`, set its marker,
and applied the calibration with `07 13`. After the button-page RESET,
which cleared both markers and restarted the mouse, the same upload
followed when the mouse was attached again. WorkShop writes its remembered
settings over the mouse's records each time it finds the mouse.

The CPI record that WorkShop created holds the factory presets in the
custom encoding. It keeps slots 6–8 at zero and writes zero to words
32–35. Words 36–52 hold `0007 0040 0140 0240 0440 0540 0640 0740 0840
0940 0a40 0c40 0d40 0e40 0f40 1040 1140`, as in every custom record
WorkShop has written. The factory record has other values there. The
rate and calibration words came from WorkShop's remembered settings,
`0011` and `004d`. The rest of the 128 words were zero.

After the RESET, WorkShop's default button record had 0x279 words. The
upload padded it with zeros to 0x280 words. It shows the same assignments
as the factory record at `0x199c`, with Neon Glare and Key Response 0 ms,
and it differs in structure:

| Word | Factory record | WorkShop default record |
| --- | --- | --- |
| 5 | `0010` | `0040` |
| 7, 8, 10, 11 | Pointers with the `0x4000` flag | The same pointers without the flag |
| 9 | `0000` | A directory whose seven entries point to a 0x144-word table at `0x115` |
| 12 | `0000` | `ffff` |
| 13 | `0000` | `026f`, the start of the ten end words |
| End | — | Five `0000 0000 a4a4` triples at `0x260` and the end words pointing to them |

All seven profile entries point to the same button table, and the high
byte of word 4 enables all seven profiles. The meaning of word 5, the
table under word 9, and the triples is unknown.

OpenBlood creates the records on the first edit, as WorkShop does when it
finds the mouse on its factory records. It reads nothing else into them:

- CPI: the factory record converted to WorkShop's layout with the factory
  rate and calibration. Given the remembered rate and calibration, the
  conversion reproduces WorkShop's record word for word, including the
  checksums.
- Buttons in Full Key Programming: WorkShop's default record from the
  capture, [`a70-key-buttons.bin`](resources/profiles/a70-key-buttons.bin).
  It matched the flash after the upload byte for byte.

A disabled custom record is not what the mouse shows, so edits start from
the factory record as well. Without a custom record, the saved lighting
effect is read from the factory record. Its pointers carry the `0x4000`
flag. Both A70 factory records hold Neon Glare. `bloody cpi-custom enable` still restores a
disabled CPI record.

On the A70 after `bloody reset`, `cpi-set 2 1400`, `button-set back --key
tab`, `report-rate-set 2000`, and `lighting-effect-set constant` each
succeeded. The readback showed the custom CPI profile with the factory
presets and preset 2 at 1400, 2000 Hz active and saved, Back on Tab with the
other buttons unchanged, seven enabled profiles, and Constant Light.

## Bootloader recovery in Windows

On 2026-11-24, opening Left Click Programming in WorkShop was
followed by the loss of mouse input and USB ID `09da:d022`.
The first WorkShop window froze. After it closed, Windows
enumerated the loader through UTM as a USB device and a HID device
with status `OK`. The operator then started WorkShop 8 again.

The Windows USB ETW trace mapped the loader to USB hub port 7.
From about 11 to 16 seconds after WorkShop started, UCX recorded
985 matching submissions and successful completions on its control
pipe, followed by the loader disconnect. The guest trace exposed
transfer metadata. It did not include HID report payloads and
cannot establish which firmware bytes were written.

The operator reported that the mouse worked again. On macOS,
`bloody status` read `09da:5575`, family `0x04ec`, configuration
usage `ff32:04ef`, and firmware byte `0x13`. The firmware byte
was also `0x13` before this failure. Custom settings were not checked
after this recovery. See the [recovery procedure](docs/a70-recovery.md).

### Recovery with HID payloads

A second startup capture on 2026-11-24 recorded 984 successful 64-byte
feature report calls to `09da:d022`. WorkShop opened
`A60cir_P3332A_4EC_0_13.sn8encode5`. This run returned the mouse to
`09da:5575`, firmware `0x13`, and configuration usage `ff32:04ec`
(Key Programming).

| Order | Report prefix or reply data | Observed purpose |
| --- | --- | --- |
| 1 | `07 06` → payload begins `0f 4a` | Query the bootloader hardware value. |
| 2–3 | `07 04` → payload begins `f3 8c 6a 50` | Read the mouse ID at flash word `0x3ff4` twice. |
| 4–979 | `07 01 78 AA AA FF 00 00` and 32 data bytes | Write 16 words per report, from word `0x0100` through `0x3dff`. The address is big-endian. The flags byte `FF` is `e0` at 128-word sector boundaries and `60` elsewhere. |
| 980 | `07 01 00 01 00 60 00 00 a4 a4` | Commit the image by writing its validity marker. |
| 981 | `07 00` | Restart the device. |

All commands use report ID 7. Report data starts at byte 8.
WorkShop sent no feature readback between the flash block writes and
commit. The three initial request/reply exchanges account for six of
the 984 calls.

The factory container uses an appended four-byte XOR seed and
AES-128-ECB, as documented by
[bloody-sn8encode-re](https://github.com/Vakarux12/bloody-sn8encode-re/blob/b81b42e1242225adfd5fe2540a2b728499b88760/decode_config.py).
In the decoded image, flash word `w` starts at file offset
`0x100 + 2*w`. WorkShop stages word `0x0100` as `ffff` and puts the
low and high bytes of USB PID `5575` in the low bytes of words
`0x0528` and `0x0529`. The commit restores `a4a4` at word `0x0100`.

#### Where the USB PID comes from

The factory images contain no real PID. In 248 of the 252 images in
`resources/bin`, the device descriptor holds a placeholder. Its low byte
is the family plus the variant, and its high byte is `f6`, `fa`, or `fe`.
The A70 images, for example, return `feec`–`feef` in the SN8 emulator. The
emulator returned `5575` only after words `0x0528`–`0x0529` were copied
from the mouse's flash dump.

WorkShop 8 `V2026.1111` writes the PID into the image before uploading
it (`sub_453EE8`):

1. It finds the descriptor by scanning from word `0x0100` for
   `12 01 10 01`, one byte per word.
2. `sub_6096D0` reads four words at `0x3ff4` (`0x2ef4` on 12K-word chips,
   `0x27f4` on 10K-word chips) with `07 02`. If they are erased, it creates
   a new value with `sub_60A5A8` and writes it. The first word comes from
   `QueryPerformanceCounter`, the second from `rand()`, and the third and
   fourth are based on `0x20190001`.
3. `sub_44157C` computes the PID from the first word `id`:

   ```text
   PID = (0x1000 + ((id >> 14) << 13)) | ((id - 0x777e) & 0x0fff)
   ```

   On the test A70, `id = 0x8cf3` gives `0x5575`. A table that matches the
   `VidPid` entries of `[StrictControl]` in the encrypted `ini/UsbID.txt`
   can replace the computed VID/PID pair. The table keeps only entries whose
   replacement PID has a high nibble of `1`, `3`, `4`, `5`, or `7`.
4. It stores VID `09da` and the PID in the descriptor's VID and PID bytes.

The block at `0x3ff4` lies outside the uploaded range `0x0100`–`0x3dff`,
so it survives recovery. The bootloader returns its first two words in the
`07 04` reply: `f3 8c 6a 50` on the test mouse. This mouse ID is a random
value that WorkShop created for this mouse, not a constant for the model.
Two mice of the same model can therefore have different IDs and PIDs.

`bloody recover` and `bloody switch-mode` work like WorkShop. The CLI
checks the hardware value and reads the mouse ID twice. Both reads must
match, and the CLI refuses an erased ID. It then computes the PID with the
same formula and replacement table. The generated reports are still checked
against the WorkShop capture, which used `5575`. Only the two descriptor
bytes are then replaced with the connected mouse's PID. After the restart,
the CLI accepts any normal-mode profile of the same firmware family. This
covers a mouse whose PID resolves to the family entry instead of the A70
entry.

A separate capture of Click Programming recovery recorded 984 successful
calls. WorkShop opened `A60cir_P3332A_4EC_3_13.sn8encode5` and the
mouse returned as `09da:5575` with firmware `0x13` and usage
`ff32:04ef`. The three probes and their replies, block headers,
padding, commit and restart matched the Key Programming capture.
The decoded variant 3 image needed the same three edits. The resulting
bulk upload differed from Key Programming in 82 of the 976 blocks.

| Mode | WorkShop image variant | SHA-256 of 976 block reports, commit, and restart |
| --- | --- | --- |
| Key Programming | `0` | `6c5466a3d666c3d4a9e9e82979569c9f38ff2ac278d05996698886a9fcd7e3ef` |
| Click Programming | `3` | `5690b12e0e9b1564b9f98fc5a7add6cac654d1c802e2bb48e937f92532fc2524` |

The CLI checks both the firmware file's digest and the generated report
digest for the selected mode before opening the bootloader. After
restart it verifies the normal-mode HID usage for that mode.

### Native macOS recovery

On the test Mac, the bootloader's interrupt endpoint `0x81` returned
USB transaction errors. macOS reset the device about every 4.3 seconds,
which interrupted the HID feature upload. The CLI waits for a new
bootloader registry entry at the same USB location, checks its hardware
value and mouse ID again, and repeats the interrupted sector from its
erase report. It sends the validity marker after all flash blocks have
been accepted.

In the Key Programming run, a USB reset interrupted report 820. The CLI
reopened the loader, repeated the sector starting at report 817, and
completed the upload. The A70 returned as `09da:5575`, firmware
`0x13`, configuration usage `ff32:04ec` on the original port.

In the Click Programming run, a USB reset interrupted report 857, the
first report of its sector. The CLI reopened the loader and started
again at report 857. The A70 returned as `09da:5575`, firmware
`0x13`, configuration usage `ff32:04ef` on the original port.

### Entering the bootloader from normal mode

A WorkShop startup capture started with the A70 in Key Programming
(`09da:5575`, `ff32:04ec`) and WorkShop set to Click Programming.
After reading the normal-mode identity, WorkShop opened variant 3 and
sent these 64-byte HID feature reports to the working mouse. Each report
has zero padding after the bytes shown.

| Order | Report prefix | Observed purpose |
| --- | --- | --- |
| 1 | `07 28 01 00 00 00 00 00 00 00 44 f2` | Request the bootloader. |
| 2 | `07 00` | Restart the device 834 ms after the first request. |

Both calls succeeded. The guest USB trace recorded disconnect of the normal
device. macOS enumerated `09da:d022` on the same port less than one
second after the restart command. Windows had no present A70 USB device
at that point, and the WorkShop trace contained no loader reports until
`09da:d022` was manually attached in UTM.

The same WorkShop process then sent the loader probes and all 976 flash
blocks, committed the image, and restarted the A70. The upload, commit,
and restart were identical to the standalone Click Programming recovery.
macOS detected `09da:5575` with usage `ff32:04ef`. In this run the
delay came from the USB handoff, while the A70 responded to the mode
change and WorkShop completed the upload after reattachment.

The same report pair worked natively on macOS from both Key Programming
(`ff32:04ec`) and Click Programming (`ff32:04ef`) on firmware `0x13`.
`bloody enter-bootloader` waits 850 ms before the restart and confirms the
arrival of `09da:d022` at the original location. The native test went
from Click Programming to the loader, recovered to Key Programming,
entered the loader again, and recovered back to Click Programming.

`bloody restart` sends only `07 00` and confirms that the mouse has a
new USB registry entry at the same location. Both normal modes returned
with the same configuration usage. A restart issued in the loader
returned to `09da:d022`.
