# Features

This is the primary feature tracker for Open Blood. Checked items are complete
in the C++ project. Keep completed items in the tracker. Notes on the C
prototype and WorkShop captures record progress toward unchecked items.

## Device access

- [x] **Report USB presence and bootloader state.** `bloody-a70 status` reports
  a visible device, an unavailable HID interface, the bootloader, or no
  matching device.
- [x] **Read the A70 identity.** The status command reads the firmware family,
  firmware version, and HID configuration usage. Verified on the physical A70.
- [x] **Back up flash from the CLI.** `bloody-a70 backup PATH` compares two
  reads and saves a raw 32,768-byte image. Verified on the physical A70 with
  `ff32:04ec` and firmware `0x13`.
- [x] **Read raw button slot data.** `bloody-a70 button-slots` shows 16 raw
  slot values. The output matched the C prototype on the physical A70.

## CPI and sensitivity

- [ ] **CPI profile support**
  - [ ] **Read**
    - [x] Read the saved factory and custom preset tables from flash.
      `bloody-a70 raw cpi-profile` shows the stored words for each preset.
    - [x] Read the saved startup preset for each recognized table and whether
      the custom profile is enabled. `bloody-a70 cpi-profile` shows these settings.
    - [x] Read the active preset index directly from the device on macOS.
      `bloody-a70 cpi-profile` shows it alongside the saved startup preset.
      Verified on the A70 with `ff32:04ec` and firmware `0x13`.
    - [x] Display the CPI values of the five verified linked-axis custom
      presets. The active preset's CPI is looked up in the saved table.
    - [ ] Decode the factory CPI values and the remaining custom CPI codes.
    - [x] Read the enabled state of individual custom CPI presets. The saved
      enabled count identifies the first selectable entries. Verified by
      disabling preset 5 while keeping its saved CPI value.
    - [x] Decode known separate-axis CPI values in the saved custom presets.
      Verified with 1000 × 2000, 2000 × 1000, and 1500 × 2000 CPI.
    - [ ] Decode the remaining separate-axis combinations.
    - [ ] Determine whether WorkShop persists its `Enabled X/Y` checkbox.
      Toggling it with identical axes produced the same device settings.
    - [ ] Read the current X and Y CPI values when the device's live settings
      differ from the saved table.
  - [ ] **Write**
    - [ ] Select an existing preset for the current session. Start with the
      1000 and 3200 CPI transitions captured in WorkShop. Verify the live
      index on macOS and confirm that flash stays unchanged.
    - [ ] Save the startup preset and verify the selection after a power cycle.
    - [ ] Edit and save the linked X/Y CPI value of one preset while preserving
      the other preset entries. Verify the value after reconnecting.
    - [ ] Enable or disable individual presets and verify which entries
      the assigned CPI buttons select.
    - [ ] Set the linked or separate X/Y mode and save independent X and Y
      CPI values. Verify both axes after reconnecting.
    - [ ] Enable or disable the custom CPI profile and verify the saved profile
      source after reconnecting.
- [ ] **Read and set reporting rate and key response.**
- [ ] **Determine where pointer speed, scroll wheel steps, and double-click
  speed are applied.** Verify whether each setting belongs to the device or
  the operating system before exposing it on macOS.
- [ ] **Calibrate the sensor.** Verify the behavior of the calibration control
  and its persistence.

## Lighting

- [ ] **Read and set brightness.** Live changes and saving to flash were
  verified in the C prototype.
- [ ] **Change the lighting effect.** Identify the modes shown in WorkShop
  and verify their interaction with brightness and persistence.

## Buttons, profiles, and macros

- [ ] **Remap individual buttons and wheel actions.** Identify the side
  buttons, wheel inputs, and three top buttons. Verify a mouse action and a
  key binding on macOS, then restore the original binding.
- [ ] **Assign key combinations and simple macros.** Start with copy and
  paste on the side buttons, then verify macro storage and execution.
- [ ] **Switch on-board profiles and programming templates.** Cover Full Key
  Programming and Left Click Programming.

## Reset and recovery

- [ ] **Reset settings in normal mode.** Verify the effect on active profiles
  and device restart against the WorkShop capture.
- [ ] **Recover from the bootloader on macOS.** WorkShop 8 on Windows is the
  verified recovery path from `09da:d022`. A native restart left the device
  in that mode. If recovery is needed again, record the successful exchange.
  Verify the matching factory firmware and confirm that the recovered device
  returns as `09da:5575` with working movement and buttons.

For each device setting, record the initial value, change one control, and
return it to the initial value. Document live behavior and persistence in
[PROTOCOL.md](PROTOCOL.md). See [WORKSHOP_UI.md](WORKSHOP_UI.md) for the original
controls.
