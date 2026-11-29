# Full Key Programming on firmware `0x13`

[Protocol contents](README.md)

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

## Keyboard and wheel click assignments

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

### Keys with modifiers

WorkShop's **Keyboard…** dialog combines one key with any of the left
Ctrl, Shift, Alt, and Windows (GUI) modifiers. The button table then
points to two sequences. The press sequence presses each modifier with
its own `23xx` word in bit order (Ctrl `01`, Shift `02`, Alt `04`, GUI
`08`), then the key. The release sequence releases the key, then the
modifiers in reverse order. WorkShop wrote these assignments:

| Assignment | Press sequence | Release sequence |
| --- | --- | --- |
| Back → Ctrl+Shift+U | `2301 2302 2118 262f` | `2018 2202 2201 262f` |
| Forward → Win+Ctrl+Alt+Shift+Keypad 5 | `2301 2302 2304 2308 215d 262f` | `205d 2208 2204 2202 2201 262f` |

A wheel direction stores one sequence with the tap delay between the
press and the release. WorkShop wrote Scroll Down → Alt+A as
`2304 2104 2810 2004 2204 262f`. The Office shortcuts use the same
format with Ctrl alone, so a key with Ctrl alone that matches an Office
shortcut reads back as that shortcut.

On macOS, a side button with Ctrl+Shift emitted keyboard reports with
modifier bytes `01`, `03`, and then `03` with the key. On release, the
A70 sent reports with no keys and no modifiers. Each notch of the wheel
emitted Alt, Alt with the key, Alt, and an empty report.

Wheel assignments have one table word per direction. One WorkShop
upload assigned Middle Button to Up using the sequence
`2504 2404 262f` and Back to Down using `2508 2408 262f`.
The CLI writes and recognizes wheel click sequences in this format.
On macOS, Open Blood assignments emitted HID press and release events
for Left Shift (`07:e1`) and Keypad Enter (`07:58`). Rolling Up
emitted middle-button events (`09:03`). Rolling Down emitted Back
button events (`09:04`).

## Applying a button table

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

## No Setting, Reverse Y-axis, and CPI Cycling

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

## Office, media, and other assignment captures

The button table points to sequences with `c000 | word_offset`.
A sequence ends with `262f`. In these captures, `262e` in the
release entry means that release has no separate action.

| WorkShop option | Saved button action |
| --- | --- |
| Office keyboard shortcuts | Press sequence `2301 21xx 262f`. Release sequence `20xx 2201 262f`. The modifier is left Control. See the usage table below. |
| Delete | Keyboard press `214c`, release `204c`. |
| Double Click and Triple Click | Two or three left-button press/release pairs (`2501` and `2401`) in a press sequence, with `2840` between events. |
| Triple Fire | Press sequence `2501 2814 2401 2850 408f 2802 2501 2814 2401 2850 7f8f 2802 2501 2814 2401 2850 262f`, then `262e` on release. Contains three left-click pairs, delays, and two movement words. OpenBlood adds `260c` in front, see [Movement lock in sequences](left-click-programming.md#movement-lock-in-sequences). |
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

### WorkShop host profile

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

### Multi-Media Hot Keys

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

### Sniper Rifle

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
