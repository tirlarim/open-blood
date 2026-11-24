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

## Recover on macOS

The native command reproduces a successful WorkShop recovery into Key
Programming mode (firmware `0x13`, configuration usage `ff32:04ec`).
The macOS CLI restored an A70 from `09da:d022` and verified this
identity after restart. If macOS resets the USB connection during upload,
the CLI can reopen the loader on the same port and repeat the interrupted
flash sector.

Keep a copy of `A60cir_P3332A_4EC_0_13.sn8encode5` from the installed
WorkShop 8 `FW\USB` folder. The CLI uses this file directly on macOS.
The expected SHA-256 is
`0bf2967f6b9a268ce87dd3b1a9dad48f4c90fc953c6756932ff2ac2119656464`.

1. Validate the file and build the report sequence offline.

   ```sh
   bloody recover /path/to/A60cir_P3332A_4EC_0_13.sn8encode5
   ```

2. Release the loader from UTM if necessary. Run `bloody status` to
   confirm that macOS sees `09da:d022`.
3. Apply the recovery and keep the mouse connected until it restarts.
   This writes factory firmware and profiles over the affected flash
   range. Custom settings in that range will be lost.

   ```sh
   bloody recover /path/to/A60cir_P3332A_4EC_0_13.sn8encode5 --apply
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

## Known failure when selecting a programming mode

On 2026-11-24, switching between **Full Key Programming** and **Left
Click Programming** in WorkShop 8 repeatedly left the A70 at
`09da:d022`. The WorkShop window froze. Launching a fresh instance
with the loader already attached restored it. One recovery returned
configuration usage `ff32:04ef`. The recovery recorded with HID
payloads returned `ff32:04ec` (Key Programming). The command that
caused the failure remains unknown. See the
[USB capture notes](../PROTOCOL.md#bootloader-recovery-in-windows).
