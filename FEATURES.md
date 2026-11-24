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
- [x] **Key Response tab**
  - [x] **Key Response (ms)**
    - [x] **Read**
      - [x] Locate the saved setting. Each factory or custom button profile
        has one value shared by all its button tables and CPI presets.
      - [x] Show the saved delay in milliseconds with `bloody key-response`.
        Verified 0 and 16 ms on the A70 and the 7 ms WorkShop upload.
        The WorkShop slider advances in 1 ms increments.
      - [x] Identify when the setting takes effect. WorkShop Apply saves and
        activates the selected delay. The firmware loads it at startup.
    - [x] **Write**
      - [x] Save 0–16 ms with `bloody key-response-set MS` in a valid,
        enabled custom button profile. A full flash comparison confirmed
        that only the delay and its two checksums changed.
      - [x] Verify the saved block and send the live update in the same
        USB session. The A70 retained 7 ms after reconnecting. Restoring
        0 ms returned the full flash image to its initial state.
  - [x] **Double-click speed.** Documented as a Windows setting. WorkShop
    maps Slow to 900 ms and Fast to 200 ms in 70 ms steps.
    See [Double-click speed](WORKSHOP_UI.md#double-click-speed).
- [x] **Reporting Rate tab**
  - [x] **Read.** `bloody report-rate` shows the active rate reported by the
    mouse and the saved startup rate. WorkShop offers 125, 250, 500, 1000,
    and 2000 Hz.
  - [x] **Write.** `bloody report-rate-set HZ` saves and applies one of the
    five rates while keeping the active CPI preset selected. A full flash
    comparison at 500 Hz confirmed that only the rate and two checksums
    changed. The A70 retained 500 Hz after reconnecting USB. Restoring
    2000 Hz returned the full flash image to its initial state.
- [x] **Pointer speed.** Documented as a Windows setting. Changes made in
  `main.cpl` are reflected in WorkShop.
- [x] **Scroll wheel steps.** Documented as a Windows setting. Changes made
  in `main.cpl` are reflected in WorkShop.
- [x] **Sensor Calibration tab**
  - [x] **Manual setting**
    - [x] **Read.** `bloody calibration` shows the active and saved levels
      and distinguishes Preset from manual Calibration mode. The WorkShop
      slider uses integer levels from 1 to 16.
    - [x] **Write.** `bloody calibration-set LEVEL` saves and applies a
      manual level in a valid, enabled custom CPI profile. Verified level 8
      immediately and after reconnecting USB. Only the calibration byte and
      two checksums changed in the full flash comparison.
  - [x] **Preset mode behavior.** WorkShop displays level 16 and disables
    the slider in Preset. Switching back to Calibration restores the
    previous manual level. Confirmed with a UI check and matching HID
    reports.
  - [x] **Automatic calibration**
    - [x] Capture and decode the WorkShop sequence. The mouse measures
      while the left button is held. WorkShop applies the result on release
      as an ordinary Calibration level. The tested result, level 3, was
      active until USB power was disconnected.
    - [x] Measure with `bloody calibration-auto`. Verified a Z sweep with
      the buttons released and the idle state after completion, Ctrl+C,
      and closed input on the A70.
      Reject missing and out-of-range sample codes. The firmware can
      report level 16 with the mouse off the surface.
    - [x] Apply and save the measured level with `--save`. Verified on the
      A70 and compared the full flash image after restoring the original level.

## Lighting

- [x] **Read and set brightness.** `bloody lighting` reads the active level.
  `bloody brightness-set LEVEL` applies and saves levels 0–3. Brightness
  controls both the body and the wheel lighting.
- [x] **Read, save, and apply the lighting effect.** `bloody lighting` shows the
  effect saved in the custom button profile. `bloody lighting-effect-set`
  saves any of the four WorkShop effects and reloads it over HID. Verified
  immediate changes between Lights Off and Neon Glare System. Lights Off
  leaves the wheel lighting on at nonzero brightness. Verified that writing
  preserves button assignments and macros.

## Buttons, profiles, and macros

- [ ] **Full Key Programming — built-in assignments**
  - [ ] **Identify the inputs and tables.** Map left, right, and middle
    click, wheel up and down, both side buttons, and the physical `1`, `N`,
    and `3` buttons to records in the factory and custom tables. Identify
    the active table and which inputs WorkShop allows editing in each profile.
    The side and top button action pairs are already documented.
  - [x] **Record the captured menus by input.** See the [WorkShop menu
    matrix](WORKSHOP_UI.md#full-key-programming-assignment-menus) for the
    captured left, middle, and right clicks, scroll directions, side buttons,
    and `1` and `N`. The menu for `3` remains unconfirmed.
  - [ ] **Read assignments.** Show the physical input, its action, and
    the source profile. Preserve the raw data for unrecognized assignments.
    Decode the captured Back-to-F8 binding and the default **Mouse specific
    key** assignment on `3`.
  - [ ] **Write and restore a single assignment on macOS.** Start with
    the lower side button, `Back` → `F8` → `Back`. Confirm the saved record,
    immediate behavior, and persistence after reconnecting USB. Compare flash
    before and after to verify that only the intended assignment and any
    required profile metadata changed.
  - [ ] **Decode and verify the remaining built-in options.** Capture one
    changed binding at a time. For each action, record the stored data and
    emitted HID event or the WorkShop/Windows dependency. Verify macOS
    behavior for the supported actions, including built-in shortcuts whose
    Windows labels specify `Ctrl`. Check whether the submenu choices vary
    by input and profile before enforcing assignment constraints in the CLI.
    - [ ] **No Setting and Keyboard…** Determine what No Setting does to
      the input. Map the keys available in the Keyboard dialog, starting
      with the captured F8 example.
    - [ ] **Mouse.** Decode and verify the click, side, wheel, and Reverse
      Y-axis actions in the [action list](WORKSHOP_UI.md#built-in-action-choices).
    - [ ] **CPI.** CPI-, CPI+, CPI Cycling. Verify how the actions traverse
      enabled presets.
    - [ ] **Office Hot Keys.** Distinguish keyboard shortcuts, click actions,
      and commands that depend on WorkShop or Windows.
    - [ ] **Multi-Media Hot Keys.** Distinguish browser and playback actions,
      including the two Stop entries. Identify the Sleep and Shut down
      events without executing the corresponding OS actions.
    - [ ] **Screen Function.** Determine how Screen Capture is dispatched.
    - [ ] **Mouse Gestures.** Identify where gesture assignments are stored
      and where the gesture is recognized.
    - [ ] **Sniper Rifle.** Determine what the six selectable assignments
      refer to and how their references are stored.
- [ ] **Left Click Programming.** Cover the `1`, `N`, and `3` click modes,
  inherited assignments, left/right button swap, and wheel LED indicators.
- [ ] **Switch on-board profiles and programming templates.** Cover profile
  selection and switching between Full Key Programming and Left Click Programming.
- [ ] **Assign combinations and macros.** Cover the Select Combo File and
  Select Macro File menus, including storage and execution. Deferred until
  after the built-in assignments and Left Click Programming.

## Reset and recovery

- [x] **Reset settings in normal mode.** `bloody reset` switches to factory
  CPI and button profiles, preserves brightness, and verifies that the mouse
  returns in normal mode. Verified on the A70 with two matching flash reads.
- [ ] **Recover from the bootloader on macOS.** WorkShop 8 on Windows is the
  verified recovery path from `09da:d022`. A restart sent to the bootloader
  left the device in that mode. If recovery is needed again, record the
  successful exchange. Verify the matching factory firmware and confirm that
  the recovered device returns as `09da:5575` with working movement and buttons.

For each device setting, record the initial value, change one control, and
return it to the initial value. Document live behavior and persistence in
[PROTOCOL.md](PROTOCOL.md). See [WORKSHOP_UI.md](WORKSHOP_UI.md) for the original
controls.
