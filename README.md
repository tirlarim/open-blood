# Open Blood

A native macOS engine and command-line client for the A4Tech Bloody A70.
See the [WorkShop 8 feature inventory](WORKSHOP_UI.md) and the
[HID protocol notes](PROTOCOL.md) for the research from the C prototype.

## Build

The project uses the shared CLion CMake presets, Apple Clang, Ninja, and
vcpkg. Set `VCPKG_ROOT` to your vcpkg installation and initialize the
pinned helpers submodule after cloning.

```sh
git submodule update --init --recursive
cmake --preset debug-native-apple
cmake --build --preset debug-native-apple
ctest --test-dir cmake-build-debug-native-apple --output-on-failure
```

GoogleTest comes from vcpkg. CTest discovers the GoogleTest cases when
`BUILD_TESTING` is enabled. The status smoke test also works with no mouse attached.

## Check device status

```sh
./cmake-build-debug-native-apple/bloody-a70 status
```

Running the CLI without arguments also shows the status.

| Result | Meaning |
| --- | --- |
| `ready` | macOS can open the configuration interface and read a valid A70 identity. The CLI prints the USB product name, VID/PID, firmware family, firmware version, and configuration usage. |
| `detected` | The device is present in the Mac's USB registry. The configuration interface or identity is unavailable. This was observed while the A70 was passed through to Windows. |
| `bootloader` | The Mac sees the `09da:d022` USB ID. The CLI reports it from USB enumeration. |
| No device visible | The Mac's USB registry has no matching device. |

The status command checks the known USB identities and uses two HID read
requests to confirm a normal device. It sends no feature requests to the
bootloader and changes no settings. Exit code 0 means the scan completed.
Exit code 1 indicates a scan failure and exit code 2 indicates invalid usage.

## Architecture

The C++ engine target, `bloody_a70_engine`, owns USB discovery, HID access,
and response validation. It calls IOKit and Core Foundation through their
C interfaces and uses RAII for resource cleanup. The public status API
returns C++ values. The CLI target uses CLI11 for command parsing and
`fmt` for status output. Both targets use the shared headers template PCH
and fixed-width types. Device errors carry their captured stack and the
entry point reports them through the shared logger.

The CLI links the engine in-process for now. A one-shot status request
needs only the current process. The engine API is independent of command
parsing and output. A future XPC service will own the engine for the UI
and other graphical clients. The CLI can use the same service
when shared device ownership or long-lived monitoring becomes necessary.

## TODO

- [x] **Set up the C++ engine and CLI.** Verify USB discovery and HID
  identification on an A70 connected to macOS.
- [x] **Verify basic device operations in the C prototype.** Read button
  slot data, get and set brightness, and verify a flash backup.
- [ ] **Port the verified profile read path to C++.** Reuse the protocol
  checks from the prototype before adding CPI controls.
- [ ] **Read the saved CPI profile on macOS.** Show the preset values, their
  enabled state where known, and the initial preset stored in flash. The
  offline inspector already decodes the observed profile records.
- [ ] **Select an existing CPI preset for the current session.** Use the
  observed 1000 and 3200 CPI transitions as the first cases. Verify that the
  mouse applies the selection on macOS and that flash stays byte-identical.
- [ ] **Change the lighting effect.** Identify the modes WorkShop shows.
  Verify the visible effect, brightness interaction, and persistence.
- [ ] **Read and change simple sensitivity settings.** Start with reporting
  rate and key response. Determine where pointer speed, scroll wheel steps,
  and double-click speed are applied before deciding how to expose them on
  macOS.
- [ ] **Edit and save CPI presets.** Start by editing one value and restoring
  it. Then cover enabling and disabling presets, separate X/Y values, and
  sensor calibration. Confirm saved values after reconnecting.
- [ ] **Remap one button at a time.** Identify the two side buttons, wheel
  inputs, and the three top buttons. Verify one mouse action and one key
  assignment, then restore that button's original action. Check the events
  directly on macOS.
- [ ] **Add key combinations, profile switching, and macros.** Start with
  copy and paste on the side buttons. Then cover the two programming
  templates, on-board profile selection, and simple macro storage. Use the
  [UI inventory](WORKSHOP_UI.md) to track the controls covered.
- [ ] **Implement native Reset and recovery.** Verify ordinary settings reset
  and bootloader recovery as separate operations. WorkShop 8 on Windows is
  the verified recovery path from `09da:d022`. A native restart left the
  device in that mode. If recovery is needed again, record the successful
  exchange. Verify the matching factory firmware and confirm the recovered
  device appears as `09da:5575` with working movement and buttons.

For each setting, record the initial value, change one control, and return
it to the initial value. Document live behavior and whether it persists after
reconnecting in [PROTOCOL.md](PROTOCOL.md).
