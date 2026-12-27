# Bootloader recovery

[Protocol contents](README.md)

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
after this recovery. See the [recovery procedure](../a70-recovery.md).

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
first checks the HID usage of the loader's collection: the USB ID
`09da:d022` and the hardware value `0f4a` are the same for every family with
16K words of flash, and only the usage, `ff22:04ed` on the test A70, names
the family and image variant. It then checks the hardware value, which the
loader reads from flash word `0x0104`, and reads the mouse ID twice. An
upload that stopped right after its first erase leaves the hardware value
erased, so `ff ff` is accepted too. Both reads must match. It computes the PID with the
same formula and replacement table. A mouse that WorkShop never found has
an erased ID, `ff ff ff ff`. It gets the placeholder PID of the image, as it
had from the factory, and WorkShop creates the ID when it first finds the
mouse. The generated reports are still checked
against the WorkShop capture, which used `5575`. Only the two descriptor
bytes are then replaced with the connected mouse's PID. After the restart,
the CLI accepts any product ID of the same firmware family.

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

## Native macOS recovery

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

## Entering the bootloader from normal mode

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
