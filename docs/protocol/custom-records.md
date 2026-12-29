# Creating the custom records on firmware `0x13`

[Protocol contents](README.md)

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
| End | — | Five empty LED effects, `0000 0000 a4a4`, at `0x260` and the end words pointing to them |

All seven profile entries point to the same button table, and the high
byte of word 4 enables all seven profiles. [The button record of the other
families](#the-button-record-of-the-other-families) explains the other words.

OpenBlood creates the records on the first edit, as WorkShop does when it
finds the mouse on its factory records. It reads nothing else into them:

- CPI: the factory record converted to WorkShop's layout with the factory
  rate and calibration. Given the remembered rate and calibration, the
  conversion reproduces WorkShop's record word for word, including the
  checksums.
- Buttons in Full Key Programming: WorkShop's default record from the
  capture, [`a70-key-buttons.bin`](../../resources/profiles/a70-key-buttons.bin).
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

When OpenBlood saves a record, it writes the two markers after everything
else, the first one last, since the firmware checks only the low byte of that
one. A save that stops earlier leaves the mouse on its factory record.

With a factory record, the profile button still changes the profile number,
although all profiles use the same table. The first save therefore returns the
mouse to profile 1: a default record with three profiles has no table for a
higher number.

## The button record of the other families

WorkShop does not read the factory button record. It builds its default
record from text files that it installs, and from a few properties of the
family. Executing its builder for each family and following it by hand gave
the same records, and both captured A70 records come out byte for byte. The
58 families without external flash share 16 different records in
[`resources/profiles`](../../resources/profiles).

| Word | Meaning |
| --- | --- |
| 2, 3 | Checksums for the host. The firmware does not read them. |
| 4 | High byte: the number of enabled profiles minus one |
| 5 | `0080` swaps the left and right buttons. `0040` marks Full Key Programming. `0018` is the weapon key set of families `023c`, `02b0`, `02b4`, and `02b8`. `0004` is an option for the separate LEDs. |
| 6 | Key Response |
| 7, 8, 9 | Directories of the button, wheel, and keyboard tables, with one entry for each profile. The keyboard table is for keyboards. No mouse firmware reads it. |
| 10 | Lighting: two words for each profile |
| 11 | 16 references, of which the first four are the click modes `1`, `N`, `3`, and `4`, and six words of settings |
| 12 | Not read |
| 13 | The end words: the addresses of five effects for the separate LEDs |

The families differ in these points:

- **Profiles.** 39 of the 58 families have seven profiles. 19 have three, with
  three entries in each directory and in the lighting section.
- **Separate LEDs.** 14 of the 58 families have a light bar or single LEDs, and
  their records hold five effects of up to `0x6d1` words. An effect is a list:
  `0001 0000` or `0101 0000`, frames of `0003`, a time in milliseconds, and
  the colors, then `0004 0000` and WorkShop's mark `a4a4`. `0000` and a number
  select a built-in effect, so `0000 0000 a4a4` is an empty entry.
- **Factory record.** All families use the header above with pointers that
  have the `0x4000` flag, which the firmware ignores. Word 5 is `0010` on the
  16K-word chips and `0000` on the others. The factory record of the V7M Plus
  refers to click sequences outside itself, so OpenBlood shows them as unknown.

The default record is not a copy of the factory record, so the first edit of
any button setting can change more than was asked for. WorkShop does the same.
With the newest firmware:

- In Left Click Programming, the factory record of 52 families has CPI+, CPI-,
  and the profile switch on `1`, `N`, and `3`. The default record has the three
  click modes there. In Full Key Programming nine families change the other way.
- Families `0034` and `003c` go from seven profiles to three. Families `005c`,
  `00b4`, `00e0`, and `0298` go from three to seven. The firmware keeps the old
  limit until `07 0c` gives it the new one. On `0034` and `003c` the profile
  button otherwise reaches a fourth profile that has no table, and the buttons
  stop working. OpenBlood sends `07 0c` after each save of the button record.

### Where the record has to end

The second half of the firmware's command table lies right before the
settings block: at `0x3d00`, `0x2d00`, or `0x2500` on the chips with 16K, 12K,
and 10K words. This is the same in all wired images of the five WorkShop
releases. A button record that reached this address would erase firmware, so
OpenBlood refuses one that does not fit.

### Factory effects of the separate LEDs

These mice keep the factory effects near the saved records. On several of them
the long default record overwrites the factory effects, and the LEDs then stay
dark without a custom record. WorkShop writes its default record again after a
RESET. OpenBlood does the same on mice with separate LEDs. Other mice return
to their factory record.

### External flash

Families `02b0`, `02b4`, `02b8`, and `04a4` (S90Pro, S93Pro, S95Pro, and
P91Pro) keep key sequences and LED effects in an external SPI flash chip.
WorkShop writes it with `07 21`. In their record, a word `b000 | n` refers to
entry `n` of a table, whose address and length are in words 14 and 15. The end
words are addresses in the chip with `8000` in the second word. WorkShop's
checksums also cover the words in the chip.

The firmware accepts sequences inside the record next to the external ones.
OpenBlood therefore edits a record that WorkShop created and does not write the
chip. It leaves the references to the chip as they are, except for the
[sequences that stop key
presses](left-click-programming.md#records-that-hold-these-sequences). It
creates no record on these mice: without matching contents in the chip, the
light bar stays dark or the firmware can hang. For the same reason it refuses
a reset there.

### Live lighting color

The firmware of the 18 families with separate LEDs keeps a log of the LED state
in the page before the custom CPI record. `07 04` with `02` in byte 9, which lets
the computer set the color, makes it erase and rewrite that page. OpenBlood does
not send this command to them. On the SP80 and P91Pro a brightness change also adds
an entry to the log.

### Checks

The factory firmware of all 62 families ran in an SN8 emulator, in both modes,
with the records that OpenBlood saved. After a restart it used the new record:
pressing the pin of the Back button sent the assigned key. The firmware wrote
only to the saved records, the settings block, and the LED log. On the four
families with external flash, the check started from the record that WorkShop
creates. The emulator shows no light, so nobody has seen the LED effects. Only
the A70 was checked on a mouse.
