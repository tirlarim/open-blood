# Left Click Programming on the A70

[Protocol contents](README.md)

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
and recomputes the checksums. Both commands write the rebuilt record,
leave the words after it in the last erase block erased, verify the flash
readback, then apply the profile with `07 0c`. The preset upload and the
swap are supported on `ff32:04ef` firmware `0x13`. Without an enabled custom
profile, the first change starts from WorkShop's default click record.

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

## Other settings in Left Click Programming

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
[Settings reset](settings-reset.md), with
the same marker words. After the restart and the reattach, WorkShop
uploaded both records without an Apply. The CPI record kept 1600, 250 Hz,
and level 4, and brightness stayed at 1. The button record kept the swap
and Key Response 7 ms. The assignments and the lighting effect returned
to WorkShop's defaults.

WorkShop's default click record after the RESET is
[`a70-click-buttons.bin`](../../resources/profiles/a70-click-buttons.bin). Its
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
the click mode. Starting from each captured upload, the edits for Back,
Middle, the swap, Key Response, and Breathing reproduce the next upload word
for word. When OpenBlood saves the result, it also replaces the sequences
that stop key presses, so the record in the mouse differs from the upload in
these sequences and in the addresses after them. Without an enabled custom
record, the first edit starts from WorkShop's default click record.

The checks in the next paragraph were made before OpenBlood replaced these
sequences.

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

### Movement lock in sequences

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
adjustable `2608` delay and does not use `260c`. With these presets, Back on
the A70 sent Tab after a double hit, a triple hit, and 33 rapid clicks with a
held press in mode `3`.

Triple Fire moves the pointer by X +1 and Y +15 after the first shot and by
X −1 and Y +15 after the second, so it pulls the pointer down between shots.
With WorkShop's sequence, the first Triple Fire after a restart applied only
the first pull, and later ones applied none. OpenBlood writes Triple Fire
with `260c` before WorkShop's sequence and reads both forms. On 2026-11-29
on the A70, each of two Triple Fires sent both pulls, and Back sent Tab
before, between, and after them.

### Records that hold these sequences

WorkShop's default click records and all its uploads hold the locking
sequences: the double hit on `N`, the triple hit on `3`, the four combos on
click mode `4`, and Triple Fire on word 12 of the button table. That word
belongs to a button that OpenBlood does not list and that the A70 does not
have. The firmware of 37 of the 62 families reads such a button. In the
factory click records, all four are plain clicks without movement words. A
save that only edits WorkShop's default record therefore brings the lock into
a mouse that did not have it.

OpenBlood replaces these sequences in one step that every save of the button
record goes through: button assignments, Key Response, the lighting effect
and colors, the click presets, the swap, and the default record that a reset
writes. The step covers all references and button tables in both programming
modes, so it also replaces Triple Fire that WorkShop put on another button.
Other macros with movement words stay as they are, because their purpose is
unknown. So does a record in a layout that OpenBlood does not rebuild.
`bloody click-programming` marks WorkShop's presets on `N` and `3` that are
still in the mouse.

A mouse that WorkShop or an earlier OpenBlood configured still holds these
sequences. The macOS, Linux, and Windows apps therefore look for them each
time they open a mouse, in both programming modes. If a save would replace any,
they save the record as it is and restart the mouse. All other records stay
untouched. WorkShop writes its own record again whenever it finds the mouse, so
the repair lasts only while WorkShop is closed.

The mouse uses its factory record until the last report of a save. OpenBlood
therefore makes up to three attempts. It writes again only if the write failed
or the record in the memory differs, not if a report of the check was lost. If
the mouse is unplugged during the write, about 1.5 s on the A70, its buttons and
lighting stay on factory settings until they are set again. On the A70, saves
that lost one report at 10 different points all ended with the right record.

A lock that is already set lasts until the mouse restarts, also after a save.
The apps restart the mouse after their repair. After a save with the CLI, use
`bloody restart` or reconnect the mouse once.

On families `02b0`, `02b4`, `02b8`, and `04a4`, these sequences are in the
external flash chip, which OpenBlood does not read. WorkShop's checksums also
cover the words in the chip. If the part that the record does not explain is
the one of WorkShop's default, `eb76 9e9c` or on the P91Pro `a925 b91a`, the
chip holds the four sequences at `0000`, `007a`, `0087`, and `009c`.
OpenBlood then stores its own ones inside the record. This works for the
first save after WorkShop, since OpenBlood writes checksums of the record
alone. With other contents in the chip, such as a combo of the user or changed
LED effects, the references stay, and `click-programming` shows an
unrecognized assignment. Choosing a preset for `N` and `3` replaces these two,
and a button with Triple Fire has to be assigned again.

On 2026-12-29, the firmware of all 62 families ran in an SN8 emulator with
the lock enabled at word `3ff3`. OpenBlood saved a lighting effect and Tab on
Back, starting from factory settings or, with external flash, from WorkShop's
record. Back still sent Tab after the double hit, the triple hit, the four
combos, and Triple Fire, wherever the firmware has them. With the version
before this change, Back sent nothing after the first double hit on each of
the 21 families that were tried.

On the A70, the first save of a lighting effect by that version left eight
locking words in the record. Saving Key Response with the new version removed
them and kept the presets, the effect, and the colors. The record also had none
after a reset and a first save, with Tab on Back, after the swap, and with
four combos on `N`. The buttons were not pressed in this check.

The repair by the apps was checked on the same day. In the emulator, a double
hit had already set the lock on a mouse with WorkShop's sequences. After the
repair and the restart, Back sent Tab again on all 62 families, the buttons and
the effect were the same, and a second repair wrote nothing. The A70 got the
record that WorkShop had uploaded in the capture, with Tab on Back and four
combos on `N`. The macOS app replaced its seven locking words, restarted the
mouse, and showed the same assignments. Opening it again, or on a record without
these sequences, changed no word of the memory. Quitting the app during the
repair ended it only after the record was complete.

## Rebuilding the button record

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
the references reach. It replaces the [sequences that stop key
presses](#records-that-hold-these-sequences). Sequences that nothing
references are dropped, along with words that earlier appends left between
the entries and the end words. The words after the record stay erased, as
after a WorkShop upload. A record
in another layout is written as edited. Rebuilding every captured WorkShop
upload and both default records returns them unchanged apart from these
sequences, and rebuilding the
default click record with four combos on `N` matches WorkShop's sequences
and references word for word.

On the A70 in Left Click Programming, the record carried a right-click
sequence and an old footer from an earlier edit. Saving `N` again rebuilt
it, and the flash image matched the one WorkShop had left byte for byte.
Setting `N` to right click shortened the record from 0x29d to 0x293 words,
and returning to the double hit restored WorkShop's image again. This was
before OpenBlood replaced WorkShop's presets.

## COMBO and Oscar compatibility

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
