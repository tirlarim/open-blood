# Device identities and HID reads

[Protocol contents](README.md)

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

## USB product ID

The product ID does not name the model. When WorkShop writes firmware, it
derives the ID from a random number that it created for the mouse, as
described in [Where the USB PID comes from](bootloader-recovery.md#where-the-usb-pid-comes-from).
The formula gives the ID of three mice whose number is known:

| Mouse | First word of the mouse ID | Product ID |
| --- | --- | --- |
| Test A70 | `0x8cf3` | `5575` |
| [A60](https://github.com/Vakarux12/bloody-sn8encode-re/blob/b81b42e1242225adfd5fe2540a2b728499b88760/probe_read.json) | `0xea65` | `72e7` |
| [A90](https://github.com/asukaminato0721/bloody_a90/blob/main/docs/research/FIRMWARE-0C.md) | `0x9bce` | `5450` |

A mouse that WorkShop has not updated can keep the placeholder of its
factory image. That A90 enumerated as `fafd` before its first update.

OpenBlood therefore recognizes a mouse by vendor `09da`, a configuration
collection on a vendor-defined page, and the firmware family that the
mouse reports. All 252 factory images describe the same three interfaces:
a boot keyboard (`03:01:01`), a boot mouse (`03:01:02`), and the
configuration interface (`03:00:00`), number 2. The
[udev rule](../../resources/packaging/linux/70-open-blood.rules) opens only
interface 2 of a device with exactly these interfaces. The nodes that report
keys and clicks stay closed, as do the vendor's wireless receivers: that of
the 9300F keyboard and mouse set (`09da:054f`) has only the first two.

The A60 and A70 report the same family and bootloader hardware value and
use the same firmware, so OpenBlood shows both as A60/A70.

## Firmware versions

WorkShop replaces older firmware without asking. A mouse that was never
connected to a new WorkShop keeps the version it was sold with. The images
in Bloody7 `V2019.1230A`, `V2021.1007`, and `V2024.0604` and in Bloody
eSports `V2022.0712` show what changes between versions of a family:

- The command table answers the same commands, except that the A60 and A70
  ignore `07 1d` and `07 27` before `0x13`.
- The factory CPI and button records follow the code, so their addresses
  move. On the A70 in Key Programming they are at `0x182a` and `0x1860` in
  firmware `0x0f` and at `0x1966` and `0x199c` in `0x13`.
- The saved records and the settings block stay in place. Only the older
  images of families `006c` and `00e8` keep the saved records `0x100`
  words lower.
- `07 05` reports all these addresses in every image.

For a version that is not in the catalog, OpenBlood takes the addresses
from `07 05` and checks that they fit the memory map before it reads or
writes. On 2026-12-27 this was checked on the test A70 with firmware `0x0f`
and product ID `76bd`: every setting could be read, and Key Response, CPI,
the report rate, the lighting effect, brightness, calibration, and a button
assignment were saved and read back after a restart.

## Report length

Every mouse uses report ID `0x07`, but the length depends on its chip. The
HID report descriptor of interface 2 declares it:

| Chip | Flash | Families | Configuration page | Loader | Feature report | Input report |
| --- | --- | --- | --- | --- | --- | --- |
| SN8F22E88B | 16K words | 36, with the A60, A70, and A90 | `ff32` | `09da:d022`, page `ff22` | 64 bytes | 64 bytes |
| SN8F2288 | 12K words | 23 | `ff31` | `09da:d021`, page `ff21` | 72 bytes | 16 bytes |
| SN8F2253B | 10K words | 3 | `ff30` | `09da:d020`, page `ff20` | 72 bytes | not read |

The lengths include the report ID. They come from the factory firmware: the
first two rows from descriptors that it returned in an SN8 emulator, the
last from the descriptor bytes in the images. The pages and the loader's
product IDs are the same in all 1050 images of five WorkShop releases.

**Never send a request of the normal mode to a loader.** The loaders of the
10K-word and 12K-word chips share their report ID, length, and usages with the
normal mode. They take `07 1f`, which asks a mouse for its identity, for a
write command and store `0000` at word `0x0000`, the start of the memory.
This was seen in the emulator with the loader code that the images contain.
OpenBlood therefore talks to a mouse only on the page of its family's chip.
It lists a loader `d020` or `d021`, but opens no connection to it.

The 12K-word firmware ignores a feature report of 64 bytes. The commands and
the offsets of all fields are the same as in the 64-byte report. OpenBlood
reads the length from the descriptor and pads its requests.

The reply to a memory window (`07 02 00 <address-hi> <address-lo> 60`) also
differs. The 16K-word firmware repeats the requested address. The 12K-word
firmware returns it advanced by the `0x20` words that it copied.

In the emulator, the device code of OpenBlood read and saved the CPI presets,
report rate, calibration, and brightness of all 23 families, and the firmware
used the saved values after a restart. No such mouse was available for a test.

## Verified reads on macOS

Use feature report ID `0x07` on USB interface 2. The tested macOS report length
is 64 bytes, including the ID. To read a field, send a zero-filled report
starting with the report ID and opcode, then request the reply with the same
report ID. Check the returned length and both header bytes before parsing.
Report offsets in these notes start at zero and include the report ID.

| Opcode | Confirmed response fields on firmware `0x0f` and `0x13` |
| --- | --- |
| `0x1f` | Bytes 10–11 hold the configuration usage in little-endian order. Byte 12 is the firmware version. |
| `0x11` | Byte 8 held the brightness level, which was 3 on the test unit. |
| `0x02` | Bytes 20–21 held the firmware family code in little-endian order. Bytes 24–55 held sixteen slot/value pairs. Physical button mappings and action codes require further verification. |

These are single read transactions. The observed slot pairs do not contain a
restorable profile.
