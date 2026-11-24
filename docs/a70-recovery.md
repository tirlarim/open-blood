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

The Windows recovery below has restored this A70 from `09da:d022`.
The CLI's settings reset requires normal mode. A restart command sent
to the bootloader left the device at `09da:d022`.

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

On 2026-11-24, the A70 stopped working immediately after the operator
opened **Left Click Programming** in WorkShop 8. macOS enumerated it
as `09da:d022`. The command that caused the transition was not captured.
The first WorkShop window froze. After closing it, attaching the loader
to Windows, and confirming its USB ID, a fresh WorkShop launch restored
the mouse. macOS read firmware `0x13` and configuration usage
`ff32:04ef` in normal mode. See the [USB capture notes](../PROTOCOL.md#bootloader-recovery-in-windows).
