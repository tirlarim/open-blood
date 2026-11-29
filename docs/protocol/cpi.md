# DPI on firmware `0x13`

[Protocol contents](../../PROTOCOL.md)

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

## Saved X and Y sensitivity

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

## Decoding CPI across the slider range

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

## CPI encodings of other sensors

WorkShop 8 encodes a preset in `sub_45D740`, which selects an encoder by a
sensor number. `sub_44298C` gives each firmware family its sensor number, a
CPI limit, the MCU, and the highest report rate.
[research/workshop/workshop-family-table.csv](../../research/workshop/workshop-family-table.csv)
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

## Physical CPI buttons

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

## WorkShop startup and live CPI input reports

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

## Requesting the active CPI preset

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

### Flags in byte 2 of the status report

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

## Selecting a preset for the current session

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

## Saving the startup preset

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

## Saving a preset's X and Y values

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

## Changing the enabled preset range

`bloody cpi-enable` and `bloody cpi-disable` update word 4 of the custom
profile and its checksums. The word stores the highest enabled zero-based
index. Enabling adds the next row. Disabling removes the last row while
preserving its X and Y values and retaining an enabled startup preset.

On the tested A70, one press of the physical `1` button assigned to CPI+
moved from preset 4 to preset 5 after enabling preset 5 and reconnecting.
After disabling preset 5 and applying preset 4 with `cpi-select`, another
press left preset 4 active. Preset 5 stayed disabled across the subsequent
power cycles.

## Choosing the profile source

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
