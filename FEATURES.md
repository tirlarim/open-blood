# Features

This is the primary feature tracker for Open Blood. Checked items are complete
in the C++ project. Keep completed items in the tracker. Notes on the C
prototype and WorkShop captures record progress toward unchecked items.

## Device access

- [x] **Report USB presence and bootloader state.** `bloody status` reports
  a visible device, an unavailable HID interface, the bootloader, or no
  matching device.
- [x] **Read the A70 identity.** The status command reads the firmware family,
  firmware version, and HID configuration usage. Verified on the physical A70.
- [x] **Back up flash from the CLI.** `bloody backup PATH` compares two
  reads and saves a raw 32,768-byte image. Verified on the physical A70 with
  `ff32:04ec` and firmware `0x13`.
- [x] **Read raw button slot data.** `bloody button-slots` shows 16 raw
  slot values. The output matched the C prototype on the physical A70.

## CPI and sensitivity

- [x] **CPI profile support**
  - [x] **Read**
    - [x] Read the saved factory and custom preset tables from flash.
      `bloody raw cpi-profile` shows the stored words for each preset.
    - [x] Read the saved startup preset for each recognized table and whether
      the custom profile is enabled. `bloody cpi-profile` shows these settings.
    - [x] Read the active preset index directly from the device on macOS.
      `bloody cpi-profile` marks the matching row in the saved table.
      Verified on the A70 with `ff32:04ec` and firmware `0x13`.
    - [x] Display the CPI values of the five verified linked-axis custom
      presets. The active preset's CPI is looked up in the saved table.
    - [x] Decode the factory CPI values and the linked custom codes used by
      WorkShop 8 on the A70.
    - [x] Read the enabled state of individual custom CPI presets. The saved
      enabled count identifies the first selectable entries. Verified on macOS
      with preset 5 disabled and its saved CPI value still present.
    - [x] Decode known separate-axis CPI values in the saved custom presets.
      Verified with 1000 × 2000, 2000 × 1000, and 1500 × 2000 CPI.
    - [x] Decode scaled X/Y values from the shared sensor code, including
      presets above the 6200 CPI base resolution limit.
  - [x] **Write**
    - [x] Select an existing preset for the current session with
      `bloody cpi-select PRESET`. Verified 1000 → 2000 → 1000 CPI on
      macOS and checked that flash stayed unchanged.
    - [x] Save the startup preset with `bloody cpi-startup PRESET`. Verified
      that the A70 selected preset 4 after disconnecting and reconnecting USB.
    - [x] Edit and save the linked X/Y CPI value of one preset with
      `bloody cpi-set PRESET CPI`. Verified 1300 × 1300 CPI after reconnecting.
    - [x] Enable or disable presets at the end of the enabled range with
      `bloody cpi-enable PRESET` and `bloody cpi-disable PRESET`. The assigned
      CPI+ button selected preset 5 only while it was enabled.
    - [x] Save independent X and Y CPI values with `bloody cpi-set PRESET X Y`.
      Verified 3200 × 4700 CPI after reconnecting.
    - [x] Enable or disable the custom CPI profile with `bloody cpi-custom`.
      Verified startup from the factory and custom profiles after reconnecting.
- [ ] **Key Response**
  - [ ] **Read**
    - [ ] Identify where WorkShop stores Key Response and whether the
      setting is shared across profiles or stored per profile.
    - [ ] Decode and display Key Response in milliseconds. Compare the
      readback at the WorkShop slider endpoints of 0 and 16 ms and at an
      intermediate value. Verify the supported increment.
    - [ ] Determine when the setting takes effect and whether the active
      value can differ from the saved value. Read both if the device exposes
      them separately.
  - [ ] **Write**
    - [ ] Accept supported millisecond values and update Key Response while
      preserving other settings.
    - [ ] Verify the written value by reading it back. Check when the new
      value takes effect and whether it persists after disconnecting and
      reconnecting USB.
- [ ] **Read and set reporting rate.**
- [ ] **Determine where pointer speed, scroll wheel steps, and double-click
  speed are applied.** Verify whether each setting belongs to the device or
  the operating system before exposing it on macOS.
- [ ] **Calibrate the sensor.** Verify the behavior of the calibration control
  and its persistence.

## Lighting

- [ ] **Read and set brightness.** Live changes and saving to flash were
  verified in the C prototype.
- [ ] **Change the lighting effect.** The 14-word Neon Glare section matches
  the A70 backup. Verify effect changes, brightness, and persistence.

## Buttons, profiles, and macros

- [ ] **Remap individual buttons and wheel actions.** The side and top
  button pairs are documented. WorkShop captured Back mapped to F8.
  Identify wheel inputs and verify writing a binding on macOS.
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
