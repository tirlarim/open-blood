# Creating the custom records on firmware `0x13`

[Protocol contents](../../PROTOCOL.md)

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
