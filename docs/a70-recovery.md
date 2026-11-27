# Recover a Bloody A70 from bootloader mode

## Identify the USB state

From the repository root, run:

```sh
./cmake-build-debug-native-apple/bloody status
```

| USB state | Meaning |
| --- | --- |
| `09da:d022`, bootloader | The A70 is in its firmware loader. Its normal pointer interface is absent. |
| `09da:5575`, detected | The normal USB ID is present. Check USB passthrough if the macOS configuration interface is unavailable. |
| `09da:5575`, ready | macOS can read the normal configuration interface. Check movement, clicks, and lighting. |

Use `bloody reset` for a settings reset in normal mode. To restore an A70
that enumerates as `09da:d022`, use the firmware recovery procedure.

## Restart or enter the bootloader on macOS

```sh
bloody restart
bloody enter-bootloader
```

`restart` reboots the mouse and prints its USB state after it reconnects.
It works in both normal mode and the loader. In the loader restart test,
the A70 returned as `09da:d022`.

`enter-bootloader` requests loader mode and reboots the mouse. It requires
A70 firmware `0x13` in Key Programming or Click Programming and verifies
that `09da:d022` appears on the original USB port. Use `recover` to write
the desired firmware and return to normal mode.

## Switch programming modes from normal mode

The CLI contains the verified WorkShop image for each mode.

```sh
bloody switch-mode click --apply
bloody switch-mode key --apply
```

To use a local copy instead, pass the WorkShop image for the target mode
after `MODE`, for example
`bloody switch-mode click resources/bin/A60cir_P3332A_4EC_3_13.sn8encode5 --apply`.
The file must match a checksum in the firmware catalog. With `--apply`, the
command enters the bootloader, installs the target firmware with its
factory settings, and verifies the mode after restart. It skips the
restart and flash upload if the A70 already runs that firmware.
Without `--apply`, it validates the image offline.

If the A70 is already in the loader, use `bloody recover` with the
corresponding `--mode`.

## Recover on macOS

The [firmware catalog](../resources/firmware.json) lists the two
verified A70 recovery images from the WorkShop 8 `FW\USB` folder.
Paths are relative to the catalog. Both images report firmware `0x13`.
CMake compiles them into the CLI and the XPC service. `bloody recover`
uses the built-in image for `--mode` unless you pass a file.

| Option | Programming mode | Firmware file | Configuration usage |
| --- | --- | --- | --- |
| `--mode key` (default) | Key Programming | `A60cir_P3332A_4EC_0_13.sn8encode5` | `ff32:04ec` |
| `--mode click` | Click Programming | `A60cir_P3332A_4EC_3_13.sn8encode5` | `ff32:04ef` |

The macOS CLI restored both modes on an A70. In each test, macOS reset
the USB connection during upload. The CLI reopened the loader on the same
port and restarted the interrupted flash sector before completing recovery.

1. Validate the image and build the report sequence offline.

   ```sh
   bloody recover --mode key
   bloody recover --mode click
   ```

2. Release the loader from UTM if necessary. Run `bloody status` to
   confirm that macOS sees `09da:d022`.
3. Apply the recovery and keep the mouse connected until it restarts.
   This writes factory firmware and profiles over the affected flash
   range. Custom settings in that range will be lost.

   ```sh
   bloody recover --mode click --apply
   ```

4. Check movement, left click, right click, and lighting. The CLI
   verifies the USB identity on the same port after restart.

## Recover with Bloody WorkShop 8 in Windows

1. Close WorkShop 8. If it is frozen, end its process in Task Manager.
2. In UTM's USB menu, attach `09da:d022` to the running Windows VM.
   Approve the accessory on the Mac if prompted. The bootloader may
   appear by USB ID alone.
3. In Windows PowerShell, confirm that the bootloader is present. The
   device should have status `OK`:

   ```powershell
   Get-PnpDevice -PresentOnly |
     Where-Object InstanceId -Like 'USB\VID_09DA&PID_D022\*' |
     Select-Object Status, InstanceId
   ```

4. Start the installed Bloody WorkShop 8 from the Windows desktop.
   Leave the USB connection in place while it works. The successful
   recorded outcome was a disconnect of the loader followed by the
   appearance of `09da:5575`. In the 2026-11-24 run, the loader
   disconnected about 16 seconds after WorkShop started.
5. Close WorkShop after normal mode returns. If UTM still owns the
   normal-mode device, release it from the USB menu.
6. Run `bloody status` again on the Mac. Verify movement, left click,
   right click, and lighting. Check custom settings and button assignments
   separately. WorkShop recovery has reset assignments before.

If Windows cannot see `09da:d022`, check the UTM USB selection before
starting WorkShop. If WorkShop freezes again and the ID stays at
`09da:d022`, record that outcome. A frozen window alone does not show
whether the firmware changed.

## Match the mode before connecting a working A70 to WorkShop

In the A70 tests, WorkShop 8 retained its selected programming mode.
When WorkShop started with a working A70 in the other mode, it instructed
the mouse to restart as `09da:d022`. The pointer stopped and UTM did not
automatically attach the newly enumerated loader to Windows in the
captured run. WorkShop continued the mode change as soon as the loader
was attached manually. After the upload, macOS detected the mouse
in the selected mode as `09da:5575`.

Before connecting a working A70 to Windows, use `bloody status` on the
Mac to read its configuration usage. Set WorkShop to the matching mode
while the mouse is disconnected from Windows. Use **Full Key
Programming** for `ff32:04ec` or **Left Click Programming** for
`ff32:04ef`.

If the A70 is already in the loader, `bloody recover --mode key` or
`--mode click` selects which firmware to install. A fresh WorkShop launch
with the loader already attached also restored it to the mode WorkShop
had selected. See the [mode switch capture](../PROTOCOL.md#entering-the-bootloader-from-normal-mode)
for the reports sent from normal mode and the USB handoff.

## Attach the A70 to the VM again after a restart

Every restart drops the mouse from USB, and it enumerates again as a new
device. UTM passes a device to the VM only for the connection it attached,
so after the restart the A70 returns to macOS. In Windows, WorkShop then
shows that no mouse is connected. This applies to the button-page RESET,
`bloody reset` and `bloody restart`, and the restart at the end of a mode
switch.

On 2026-11-27, the RESET in Full Key Programming sent `07 00`, and the A70
came back on the Mac as `09da:5575` in normal mode. After attaching it again
from the Mac, WorkShop found it and uploaded its remembered settings without
any action in WorkShop. See
[Creating the custom records](../PROTOCOL.md#creating-the-custom-records-on-firmware-0x13).

```sh
bloody status
utmctl usb connect <vm> 09DA:5575
```

If `bloody status` shows `09da:d022`, the mouse restarted into the loader.
Recover it as described in [Recover on macOS](#recover-on-macos) instead.

For a session with several restarts, `research/windows/keep-attached.sh`
attaches the mouse again each time it appears on the Mac in normal mode.
