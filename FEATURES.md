# Features

This is the primary feature tracker for Open Blood. Keep completed items in
the tracker. Notes on the C prototype and WorkShop captures record progress
toward unchecked items.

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

## Other wired Bloody mice

- [ ] **Support the wired mice that WorkShop 8 supports.** Only the A70 is
  available for hardware checks.
  - [x] Identify mice as WorkShop does: VID `09da`, a configuration
    collection on a vendor page, and one of the 62 wired firmware families
    that WorkShop's family check accepts, emulated over all 16-bit values.
    The catalog gives each family its layouts for the four image variants.
    The USB product ID is not used, since WorkShop derives it from a random
    number of each mouse. The A60 and A70 share one entry, with the CPI
    limit, default button records, and recovery images captured on the A70.
  - [x] Support firmware versions other than the newest. The record
    addresses come from the mouse's `07 05` report and are checked against
    the memory map. All 724 older images of the wired families in four
    earlier WorkShop releases fit. Verified on the A70 with firmware `0x0f`
    and product ID `76bd`: all settings read, and seven kinds of settings
    saved and read back after a restart. The macOS, Windows, and Linux apps
    opened this mouse, and `switch-mode` installed firmware `0x13` from it.
  - [x] Take the record addresses and the settings block from the firmware
    images, and check them against the mouse's `07 05` report before the
    first write. In all 252 images the report matches the record selectors.
  - [x] Test every family with a virtual mouse built from its factory image.
    All 248 accepted images read their CPI, Key Response, lighting, and
    button records and save the brightness. The CPI values are known for the
    BC3332-A sensor of the A70 and show as unknown for other sensors.
  - [x] Take the CPI encoding of each sensor and the CPI and report rate
    limits of each family from WorkShop. Every factory preset of the 248
    images decodes, and a first edit creates the custom record in the
    sensor's encoding. Verified unchanged on the A70.
  - [x] Use the report length that each mouse declares. The 26 families on
    the SN8F2288 and SN8F2253B use 72-byte feature reports and ignored the
    64-byte ones, so they were not recognized. Their factory firmware, run in
    an SN8 emulator, now reads all settings and saves CPI, report rate,
    calibration, and brightness across a restart.
    The A70 still reads all settings on macOS. Not checked on a mouse with
    72-byte reports, nor on Windows and Linux.
  - [x] Open mice in Left Click Programming whose factory record does not
    use the A70's format. All 124 images in this mode now read. The V7M Plus
    refers to click sequences outside its record, which show as unknown.
  - [x] Save buttons, Key Response, and the lighting effect from factory
    settings on 58 of the 62 families. The first edit writes WorkShop's
    default button record, built from WorkShop's own data files. Records with
    three profiles and with effects for up to 15 separate LEDs are supported,
    and a record never reaches the firmware behind it.
    See [the notes](docs/protocol/custom-records.md#the-button-record-of-the-other-families).
  - [x] After a reset, give mice with separate LEDs WorkShop's default record,
    since the saved record can have overwritten their factory LED effects. A
    reset leaves the memory of a mouse that never had a custom record alone.
  - [x] Edit the button record of the S90Pro, S93Pro, S95Pro, and P91Pro
    (`02b0`, `02b4`, `02b8`, `04a4`) after WorkShop created it. WorkShop keeps
    their key sequences and LED effects in an external flash chip.
  - [ ] Create that record without WorkShop. This means writing the external
    flash chip, and nobody could test it on such a mouse.
  - [x] Never take a loader for a mouse. Requests go only to the HID page of the
    family's chip. A loader that OpenBlood cannot recover shows as one, with a
    hint to Bloody WorkShop.
  - [x] Run the factory firmware of all 62 families in an SN8 emulator, save
    every setting in both modes, restart, and press the changed button. Only
    the A70 was also checked as a mouse.
  - [ ] Decode the factory CPI presets of 12 families in the firmware of
    WorkShop `V2019.1230A`. Until then CPI, report rate, and calibration
    cannot be saved on them from factory settings.
  - [ ] Take calibration levels and lighting support per family from WorkShop.
  - [ ] Name retail models and their buttons from the manufacturer's
    product pages.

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
    - [x] Accept a live status report with bits 4–7 of byte 2 set, as the
      active button profile read does. A Windows trace caught a valid report
      with `f0` there.
    - [ ] Find out what the flags in byte 2 of the live status report mean.
      See the open questions in the
      [CPI status report notes](docs/protocol/cpi.md#flags-in-byte-2-of-the-status-report).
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
      The edited table applies to the active preset at once, as in WorkShop.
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
    See Double-click speed.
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
  - [x] **Select the default (Preset) mode.** `bloody calibration-default`
    and the protocol's `calibration.setDefault` clear the manual flag and
    keep the level bits, as WorkShop does. Reads report the kept level with
    the mode instead of WorkShop's 16. Verified on the A70 on Linux: active
    and saved readback in Preset mode, and only the calibration byte and two
    checksums changed. Restoring level 3 reproduced the original
    flash image.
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
    - [x] Measure from a GUI. The protocol splits the measurement into
      `calibration.measureStart`, `measureFinish`, and `measureCancel`. The
      macOS and Linux apps start on a held left button and finish on its
      release, like WorkShop, and put the level into the draft.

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
- [x] **Set a custom lighting colour.** `bloody lighting-color-set RRGGBB`
  sends `07 04` with byte 9 = `02` and a Constant Light `07 18` with the
  color. `bloody lighting-color-reset` restores the saved effect. A macOS
  test mapped the A70's four body LEDs to the R, G, and B lines; only the
  rear-centre LED shows the exact colour.
  - [ ] Keep the colour across reconnects.
  - [ ] Animate colours from the host.
- [x] **Cycle Neon Glare through custom colours.** The `profile-palette`
  firmware patch (`--patch` for `switch-mode` and `recover`) makes Neon
  Glare read its 7 colours from the button profile.
  `bloody lighting-palette-set` saves them. Verified on the A70 in Click
  Programming: a red and blue palette persisted across a restart.
  - [x] **Fade smoothly through the custom colours.** The `smooth-palette`
    patch turns Breathing into a linear fade from each profile colour to
    the next at constant brightness. Verified on the A70 with a rainbow
    palette.
  - [x] **Adjust the fade speed.** `bloody lighting-speed-set 0-7` stores
    the speed in bits 5–7 of the profile's effect bytes. Verified on the A70
    by switching between speeds.
  - [x] **Shape the brightness with waves.** `bloody lighting-wave-set`
    selects a sine, log, steps, or sawtooth wave for Breathing, stored in
    bits 2–4 of the effect bytes. Verified on the A70.
  - [x] **Give each colour channel its own curve.** `bloody lighting-channel-set`
    selects channel mode (wave 5) and stores speed, curve, phase, and range
    for red, green, and blue in the first five profile colours. Each
    channel has a 16-bit phase, so its speed has 255 steps. Verified in the
    SN8 emulator and on the A70.
  - [ ] Finer speed steps with a separate phase accumulator for the fade and
    waves.
  - [x] **Edit the animation in the macOS app.** The Lighting panel shows
    the red, green, and blue curves of every effect. With the
    `smooth-palette` patch, the Effect menu lists the animation presets and
    Custom Animation instead of Breathing. The editor draws red, green, and blue
    over time: palette mode edits the seven colours as points, and channel
    mode edits each curve with range, cycle, and shift handles. The presets
    sit in the Effect menu next to the stock effects and Custom Animation.
    Apply saves the animation in one button record write
    (`lighting.setAnimation`). The app installs the patch from the Lighting
    panel and keeps it when it switches programming modes.
  - [x] **Edit the animation in the Linux and Windows apps.** The Qt and
    WinUI apps have the same Lighting panel curves, Effect menu, editor, and
    patch install as the macOS app. The Qt app draws the graphs with
    `QPainter`, and the WinUI app with XAML shapes, so it needs no Win2D.
  - [ ] Measure the Breathing period in seconds so the preview runs at the
    mouse's speed.
- [x] **Choose the scroll wheel colors.** The wheel LED is a red die on P5.4
  and a green one on P5.5 without a PWM timer. The `wheel-color` patch
  includes `smooth-palette` and mixes them by sigma-delta in the unused T1
  interrupt, about 68,600 times per second. `bloody wheel-color-set SLOT
  RRGG00` saves the colours of slots 1–3, the click modes `1`, `N`, and
  `3` in Click Programming, in unused words of the custom CPI record. Key
  Programming shows slot 1, and the brightness level scales the colours.
  Verified in the SN8 emulator for all four images and on the A70 in both
  modes: `1`, `N`, and `3` showed their three colours in Click Programming.
  - [x] Choose the colors in the macOS, Linux, and Windows apps. The
    Lighting card's **Wheel** row opens a picker with a red × green square,
    sliders, and presets; `lighting.setWheelColors` saves the three slots in
    one write. The apps install `wheel-color` in place of `smooth-palette`.
    The macOS app read the colors from the A70 and saved slot 1, which
    `bloody wheel-color` then read back. The
    Linux package ran in the Ubuntu 26.04 ARM64 VM and the Windows release
    package in the Windows 11 ARM64 VM. The square puts green on its
    longer, horizontal side, since the eye tells green shades apart best.
  - [x] Keep the macOS picker light on the CPU during a drag. The square
    and each slider row keep their own drag value, so a frame redraws only
    them; the fields and the draft follow on release. A profile of a drag
    fell from about 80% to about 11% busy on the main thread.
  - [x] Keep the Windows picker responsive during a drag. Every pointer
    event updated all its controls; the first update after a cold start
    is slow, and the events that queued behind it each laid out the whole
    picker again, so the window stopped responding until they drained. A
    pointer event now records the color, and the controls follow once per
    rendered frame (`CompositionTarget.Rendering`). Verified in the VM
    from a cold start with fast drags.
  - [x] Check the Linux picker during a drag. It updates every control on
    each pointer move and stayed smooth from a cold start in the Ubuntu
    26.04 VM with the 1.1.0-254 package, so it keeps live updates.
  - [ ] Verify the colors after a USB suspend.

## Buttons, profiles, and macros

- [x] **Full Key Programming — built-in assignments**
  - [x] **Identify the inputs and tables.** Mapped the ten inputs to
    the button and wheel directories and found the active profile index
    in HID status.
  - [x] **Verify input editability across profiles.** WorkShop exposes the
    left-click menu in Profiles 2–7. Profile 1 reserves the left click.
    The configured mouse trigger, `3` in the tested setup, remains
    reserved for profile switching.
  - [x] **Record the captured menus by input.** See the WorkShop menu
    matrix for the
    captured left, middle, and right clicks, scroll directions, side buttons,
    and the top buttons. An unreserved `3` has the same menu as `1` and `N`.
  - [x] **Read assignments.** `bloody buttons` reads the active table.
    Use `--profile` to inspect a specific table. It shows raw words for
    unrecognized actions and labels the **Mouse specific key** as a
    profile-switch binding.
  - [x] **Write and restore basic assignments on macOS.** Verified middle
    click → `A` and wheel up → `B` immediately and after USB reconnect.
    Flash comparisons confirmed that the other six profiles kept their
    assignments. The CLI restored the original middle click and scrolling.
  - [x] **Decode and verify the remaining built-in options.** Capture named
    bindings in known slots. For each action, record the stored data and
    emitted HID event or the WorkShop/Windows dependency. Verify macOS
    behavior for the supported actions, including built-in shortcuts whose
    Windows labels specify `Ctrl`. Document host-only actions in the
    protocol. Check submenu availability by input and profile.
    - [x] **No Setting and Keyboard…** No Setting suppressed middle click
      on macOS. Mapped 103 key regions in the English dialog and exposed
      all 114 keyboard usages in the WorkShop catalog. Verified keypad,
      Print Screen, and modifier encodings against a WorkShop upload.
      Observed Shift and Keypad Enter HID events on macOS.
    - [x] **Mouse.** The CLI recognizes the captured Reverse Y-axis code.
      Pointer and wheel direction stayed unchanged in macOS and Windows,
      including with WorkShop open. The CLI writes click pairs on
      physical buttons and click sequences on either wheel direction.
      Observed Middle and Back button events from wheel assignments
      on macOS.
    - [x] **CPI.** Verified CPI+ and CPI- step through presets and stop at
      the upper and lower bounds. CPI Cycling wraps to preset 1 from the
      last enabled preset, with preset 5 both enabled and disabled.
    - [x] **Office Hot Keys.** The CLI encodes all named Ctrl shortcuts,
      Delete, Double Click, Triple Click, Triple Fire, and All Minimum.
      Verified the shared shortcut sequence against WorkShop uploads.
      Observed Copy, Delete, Double Click, Triple Click, Triple Fire, and
      All Minimum HID events on macOS.
      Captured the remaining Office bindings. Confirmed that Open a
      file, Paste Text, Minimum, and Maximum depend on WorkShop in
      Windows. Open Web uses the Windows Run shortcut and types the
      bundled URL.
    - [x] **Multi-Media Hot Keys.** Verified all 20 CLI encodings against
      WorkShop uploads, including both Stops. On macOS, Mute worked
      and the mouse emitted Browser Forward and Calculator HID events.
      Calculator did not open. Sleep and Shut down were verified through
      the upload without pressing the assigned buttons.
    - [x] **Screen Function.** Screen Capture saved the No Setting pair
      on the mouse and a distinct action in the Windows profile. It
      opened WorkShop's capture UI and stopped working when WorkShop closed.
    - [x] **Mouse Gestures.** The button table saved the No Setting pair.
      The Windows profile references an XML gesture library. The test
      gesture worked with WorkShop open and stopped working when it closed.
    - [x] **Sniper Rifle.** Captured all six choices and identified the
      bundled WorkShop templates. The CLI writes the captured presets
      on right and side buttons. On macOS, verified the CPI override
      for preset 1, click and override sequences for presets 2–4, the
      click sequence for preset 5, and the click and key sequence for
      preset 6. WorkShop's assignment menu selects a stock preset
      directly.
- [x] **Custom keyboard shortcuts in Full Key Programming.** WorkShop
  **Keyboard…** can assign one key with any combination of Windows, Ctrl,
  Alt, and Shift. The CLI and the macOS, Linux, and Windows apps assign
  them.
  - [x] **Read.** Decoded WorkShop's Ctrl+Shift+U, Win+Ctrl+Alt+Shift+Keypad 5,
    and wheel Alt+A from the saved button table.
  - [x] **Write.** The CLI wrote the same format for side buttons and the
    wheel. After a reconnect on macOS, the mouse emitted the modifiers,
    then the key, and released them all. The macOS app saved Ctrl+Shift+U
    and showed it again after a restart.
- [x] **Basic Click Programming.** Support the bundled WorkShop presets
  for `N` and `3`: **A-Left key double hit**, **A-Left key triple hit**,
  **A-Left key four combos**, and **M-Right key**. The physical `1`
  button selects the fixed default click mode.
  - [x] Verify where the A70 executes a click mode and a reassigned
    COMBO. The mouse emits the resulting button events without WorkShop.
    Triple hit and its yellow wheel indicator work after a restart.
  - [x] **Read**
    - [x] Locate the `N` and `3` sequence references in a saved profile.
    - [x] Capture and decode the **A-Left key four combos** preset.
    - [x] Read factory and custom assignments with `bloody click-programming`.
      Verified factory double and triple hit, custom triple hit and four
      combos, and the saved left/right swap flag on the A70.
  - [x] **Write**
    - [x] Identify the profile upload and apply sequence used by WorkShop.
    - [x] Save and apply any bundled preset to `N` or `3` with
      `bloody click-programming-set` in an enabled custom profile.
    - [x] Set the left/right button swap with
      `bloody click-programming-swap on|off`.
    - [x] Verify flash readback and HID events on the A70. Right-click and
      four-combos worked immediately. Both assignments remained saved after
      restart, and four-combos worked from the physical right button with
      the swap enabled.
    - [x] Write the double hit, triple hit, and four combos without
      WorkShop's `2609 4000` movement word. After one of WorkShop's
      presets runs, the firmware skips key presses until it restarts.
      `bloody click-programming` marks WorkShop's presets. Verified on the
      A70: Back on Tab kept working after double and triple hits and rapid
      clicks.
    - [x] Replace WorkShop's presets and its Triple Fire in every save of the
      button record and in the record that a reset writes, whichever setting
      changes. WorkShop's default click records hold them on all models.
      Verified in the emulator on all 62 families, and on the A70 by reading
      the saved records.
    - [ ] Replace these sequences on the S90Pro, S93Pro, S95Pro, and P91Pro
      when their external flash holds other contents than WorkShop's defaults.
    - [x] Replace these sequences when an app opens a mouse that WorkShop or
      an earlier OpenBlood configured, and restart the mouse. Other records
      stay untouched. Verified in the emulator on all 62 families with the
      lock already set, and on the A70 with the macOS app and a captured
      WorkShop record. The keys were not pressed on the A70.
    - [x] Repeat a failed save of the button record, so one lost report does
      not leave the mouse on its factory buttons. Verified on the A70 by
      losing single reports on purpose.
    - [x] Write Triple Fire with `260c` before WorkShop's sequence, so both
      pointer pulls run and keyboard assignments keep working. Verified on
      the A70 with two Triple Fires and Back on Tab.
- [ ] **Other Left Click Programming settings.** Verify inherited
  assignments and wheel LED controls.
  - [x] Read the record addresses for each programming mode from the
    device catalog. The factory click images keep the CPI table at `0x1952`
    and the button record at `0x1988`, and both modes share the custom
    records at `0x2400` and `0x2600`.
  - [x] Allow CPI, report rate, calibration, brightness, backup, Key
    Response reads, and lighting reads in this mode. Tested with a virtual
    A70 built from the factory records of both images.
  - [ ] Verify CPI, report rate, calibration, and brightness writes on the
    A70 in this mode.
  - [x] Capture WorkShop creating the custom click record, an ordinary
    button assignment, Key Response, and a lighting effect in this mode.
    Every setting used the Full Key reports and record words. The default
    click record is in `resources/profiles/a70-click-buttons.bin`.
  - [x] Edit Right, Middle, Forward, Back, and scroll assignments, Key
    Response, and the lighting effect in this mode, and reset it. Each edit
    reproduces the captured WorkShop upload word for word, apart from the
    sequences that stop key presses. The first edit creates the click record
    from WorkShop's default.
  - [x] Verify the assignment, Key Response, lighting, and reset writes on
    the A70 in this mode. Reverting the edits and rebuilding the records
    after `reset` restored the flash image byte for byte.
  - [x] Show and edit every setting in this mode in the macOS, Linux, and
    Windows apps, with the click controls for 1, N, and 3 in the button card.
    Checked on the A70 in the macOS and Windows apps. An Apply in the Windows
    app saved the swap and Key Response.
  - [x] Check the Linux app on the A70 in this mode. It showed every setting
    at three window widths, and the D-Bus service applied and restored a
    batch of Key Response, Back, N, and swap changes.
- [x] **Switch between programming templates.**
  - [x] Capture WorkShop's commands to enter the bootloader from Key
    Programming and identify why the switch stalled in UTM.
  - [x] Verify the transition from both programming modes on macOS.
    `bloody enter-bootloader` followed by `bloody recover --mode key|click`
    switches the A70 to the selected firmware.
  - [x] Expose the complete transition as `bloody switch-mode MODE --apply`.
    The command validates the image first and uses the same USB port through
    bootloader entry, flash upload, and normal-mode verification.
- [x] **Switch on-board button profiles in Full Key Programming.**
  - [x] **Read**
    - [x] Read the active profile and inspect a saved table with
      `bloody buttons --profile`.
    - [x] Read the shared physical profile-cycle button from flash with
      `bloody button-profile-trigger`. Verified both `N` and `3` on the A70.
    - [x] Show enabled, disabled, and missing profiles with
      `bloody button-profiles`.
  - [x] **Write**
    - [x] Select a saved profile with `bloody button-profile-select PROFILE`.
      Verified profiles 1–7 on the A70 and confirmed that the flash image
      stayed unchanged.
    - [x] Save and apply a shared physical profile-cycle button with
      `bloody button-profile-trigger-set BUTTON`. Verified that the A70
      cycled from M6 to M1 using the new trigger with M7 disabled.
    - [x] Set how many stored profiles are enabled with
      `bloody button-profile-count-set COUNT`. WorkShop only disables a
      contiguous tail in mouse-button mode. The CLI keeps those profiles
      in flash. On the A70, verified cycling, persistence after restart,
      and re-enabling all seven profiles with their original assignments.

  WorkShop configures profile switching under **Other Settings → About
  Software → Configure**. Verified that keyboard and active-application
  triggers are handled by WorkShop. For each, it sent the same live
  selection report as `bloody button-profile-select`. Host automation
  belongs outside the on-device settings. WorkShop profile labels are
  also host-side. Restoring the M2 label sent no flash upload.
- [ ] **Assign arbitrary COMBOs and macros.** Cover custom Left Click
  Programming COMBOs and the Select Combo File and Select Macro File menus,
  including storage and execution. Deferred. The public projects reviewed
  cover file handling and simple button sequences. General Oscar import
  still needs a compiler or bytecode specification verified on the A70.
  See [COMBO and Oscar compatibility](docs/protocol/left-click-programming.md#combo-and-oscar-compatibility).
- [ ] **Configure custom macOS button actions.** Track host-side actions
  separately from the assignments stored and executed by the mouse.

## Reset and recovery

- [x] **Restart or enter the bootloader from the CLI.** `bloody restart`
  restarts the A70 and reports its USB state. `bloody enter-bootloader`
  requests `09da:d022`. Verified normal restart and bootloader entry
  from both programming modes, plus restart from the bootloader.
- [x] **Reset settings in normal mode.** `bloody reset` switches to factory
  CPI and button profiles, preserves brightness, and verifies that the mouse
  returns in normal mode. Verified on the A70 with two matching flash reads,
  and in both programming modes right after a firmware installation, where a
  reset leaves the flash as it is.
- [x] **Keep the mouse editable with factory settings.** After a mode
  switch, a recovery, or a reset, the first edit creates the custom CPI
  record from the factory one and, in Full Key Programming, saves
  WorkShop's default button record. The apps no longer lock the settings,
  and they show the factory record's lighting effect.
  Verified on the A70 after `bloody reset` with CPI, button, rate, and
  lighting edits. See [Creating the custom records](docs/protocol/custom-records.md).
  - [x] Capture WorkShop's default button record in Left Click Programming,
    so button edits there work with factory settings too.
- [x] **Recover from the bootloader on macOS.**
  - [x] Capture WorkShop's HID reports and identify the factory image for
    each programming mode.
  - [x] Generate the matching reports for both modes in
    `bloody recover --mode key|click`.
  - [x] Verify native Key Programming recovery from `09da:d022`, including
    resuming after a USB reset.
  - [x] Verify native Click Programming recovery from `09da:d022`, including
    resuming after a USB reset and returning as `ff32:04ef`.
  - [x] Build the verified factory images into the CLI. `recover` and
    `switch-mode` use them unless a local image is passed.
  - [x] Write each mouse's own USB PID. The CLI derives it from the mouse
    ID that the bootloader reports, as WorkShop does, instead of writing
    the test mouse's `5575` to every A70. Verified a Click Programming
    recovery of the test A70, which returned as `09da:5575` computed from
    its ID. Another A70 has not been recovered yet.
  - [x] Recover a mouse without a mouse ID, which WorkShop never found, with
    the placeholder PID of its factory image.
  - [x] Offer the A60 and A70 firmware only to a loader that names their
    family in its HID usage.
  - See the [recovery procedure](docs/a70-recovery.md) for the factory images and Windows fallback.
- [x] **Recover and switch modes from the Linux CLI.** Linux resets the
  loader's USB connection about every 1.5 seconds, so an upload goes on
  while each attempt completes a sector. Verified on Ubuntu 26.04 ARM64
  in UTM with the A70: recovery from `09da:d022` into Click Programming,
  `switch-mode` into both modes, and a switch with the `smooth-palette`
  patch, each with two to four USB resets.
- [x] **Recover and switch modes from the Windows CLI.** Verified on
  Windows 11 ARM64 in UTM with the A70: `switch-mode click`,
  `enter-bootloader`, and recovery from `09da:d022` into Key Programming.

## Distribution

- [x] **Ship the CLI as one executable.** `bloody` contains the device and
  firmware catalogs and the verified recovery images, links only system
  libraries, and needs no XPC service or resource files. Verified that a
  copy in an empty directory previews both recovery images.
- [x] **Write logs to the user's log folder.** The CLI and the XPC service
  log to `~/Library/Logs/OpenBlood` instead of the working directory and
  keep the newest 20 files of each program. Linux and Windows use the XDG
  state folder and `%LOCALAPPDATA%`.
- [x] **Record HID traffic for diagnosis.** Each program keeps its latest
  HID reports in memory and saves them to the log folder when no live
  status report arrives or when `OPEN_BLOOD_HID_TRACE=1` asks for it.
  `bloody trace-show` prints a saved trace. Verified on macOS with the A70.
  The automatic save after a missing status report has not happened on the
  device yet.
- [x] **Build and run the CLI on Linux.** Verified on Ubuntu 26.04 ARM64
  with the A70: status and settings reads, a brightness write, and a flash
  backup identical to the macOS one. The
  [udev rule](resources/packaging/linux/70-open-blood.rules) grants the
  session user access to the hidraw device. Recovery and mode switching
  are not yet verified on Linux.
- [x] **Build and run the CLI on Windows.** Verified on Windows 11 ARM64
  with MSVC and the A70: status and settings reads, a brightness write, and
  a flash backup identical to the macOS one. `bloody.exe` links the static
  CRT. Recovery and mode switching are not yet verified on Windows.
- [x] **Package the macOS app as a disk image.** `open_blood_dmg` builds a
  drag-to-install image with a branded background and an Applications
  link. The app is signed with the Apple Development identity of the
  build, so Input Monitoring stays allowed after an update; ad hoc only
  without one.
- [x] **Package the Linux app as .deb and .rpm.** `scripts/package-linux.sh`
  builds one `open-blood` package with the CLI, the app, the D-Bus
  service, and the udev rule. Verified the ARM64 .deb on Ubuntu 26.04 with
  the A70: the install granted access to the connected mouse without a
  replug, the session bus started the installed service, the app read the
  mouse, and removal deleted the files.
- [x] **Show source lines in Linux stack traces.** The packages build the
  engine as RelWithDebInfo. `bloody` keeps its compressed DWARF, also when
  copied on its own, and the stripped D-Bus service links to its DWARF in
  `/usr/lib/debug`. In clean Ubuntu 26.04 and Fedora 44 ARM64 containers,
  the errors of both printed traces with source files and lines.
- [x] **Build the Linux packages for ARM64 and x86-64 in Docker.**
  `scripts/package-linux-docker.sh` builds the .deb on Ubuntu 24.04 and
  the .rpm on Fedora 44 for both architectures, with one engine build per
  architecture. Each package installs in a clean container of its
  distribution, where the session bus starts the service and the app
  renders. Fedora 45 installs the Fedora 44 package. The ARM64 .deb from
  Docker read the A70 on Ubuntu 26.04; the .rpm and the x86-64 packages
  are not yet tested with a mouse.
- [x] **Give the session user access to every wired Bloody mouse on Linux.**
  The udev rule matches the vendor and the interfaces of a wired mouse
  instead of a product ID, and opens only the configuration interface. Verified on Ubuntu 26.04 with the A70 as `09da:76bd`: version
  1.2.1 could not open it, and the update opened it without a replug, also
  with the old rule in `/etc/udev/rules.d`. Access stayed after a replug.
  The udev of Ubuntu 24.04 applied the rule to the same mouse and not to
  the virtual machine's own input devices.
- [x] **Support Ubuntu 24.04 and Linux Mint 22.** The Linux app builds with
  Qt 6.4, and the .deb is built on Ubuntu 24.04 and serves later releases
  too. Its dependencies accept the library names with and without the t64
  suffix of Ubuntu 24.04. The x86-64 package installed in clean Ubuntu
  24.04, Ubuntu 26.04, and Linux Mint 22 containers, where the session bus
  started the service and clicks in the app opened its menus and sent a
  Button delay of 0 ms to a stand-in service. The app draws the sample
  screens alike with Qt 6.4 and 6.10. With the A70 in the ARM64 VM, the
  ARM64 package read every setting on an Ubuntu 24.04 userland, and
  Button delay went from 4 ms, set with `bloody`, to 0 ms through the app;
  the flash then matched the backup taken before. The same package updated
  1.1.0 on Ubuntu 26.04 and read the mouse as a normal user.
- [x] **Check for updates in the macOS app.** Sparkle 2 reads the appcast
  in the Update feeds release and verifies its Ed25519 signature; **Check for
  Updates…** is in the app menu. Verified with a local feed: a 1.0.0 build
  downloaded a 1.0.1 disk image, installed it when it quit, and the new
  version started.
- [x] **Keep the Windows app updated.** The release adds an App Installer
  file; Windows checks it at launch and in the background. Verified on
  Windows 11 ARM64: the file installed the v1.0.0 bundle from GitHub, and
  with a newer file on a local server Windows reported the update and
  installed 1.0.1 over 1.0.0.
- [x] **Update the Linux packages from signed repositories.** Each package
  adds an apt or dnf repository hosted in the GitHub releases, with its
  signing key; the .rpm files are signed too. Verified in clean Ubuntu
  26.04 and Fedora 44 ARM64 containers with a local feed: the 1.0.0
  package added its repository, and `apt upgrade` and `dnf upgrade`
  installed 1.0.1 from it. dnf asks once to import the key.
- [ ] **Sign and notarize public macOS releases.** The packaging script
  accepts a Developer ID identity and a `notarytool` profile. Not yet
  verified with a Developer ID certificate.

## macOS app

- [x] **Build the SwiftUI app with an embedded XPC service.** The app
  opens the mouse through the same engine as the CLI. The versioned
  [XPC service](src/platform/macos/xpc/README.md) documents how another
  macOS client can connect, and the shared
  [service protocol](docs/service-protocol.md) lists the methods.
- [x] **Handle the service protocol in the engine.** The JSON requests
  are validated and dispatched in the shared engine, so the XPC service
  and future Linux and Windows services only carry them. Protocol tests
  run without a mouse.
- [x] **Read and display settings through XPC.** Verified on the A70 in
  Full Key Programming mode. The app prompts for Input Monitoring and
  provides a manual refresh command.
- [x] **Keep the settings window interactive while applying changes.**
  The app keeps new edits in the draft and prevents a second Apply
  during the current write.
- [x] **Serialize device writes across the GUI and CLI.** The service
  holds the shared macOS HID lock throughout Apply, including dependent
  preset selection and button assignment requests.
- [ ] **Verify writes from the macOS app on the A70.** Verified changing and
  restoring brightness with Apply, including active and saved readback.
  Other settings, programming mode changes, and catalog firmware recovery
  through the GUI still need verification.

## Linux app

- [x] **Carry the service protocol on D-Bus.** `open-blood-service` runs
  on the session bus as `com.tirlarim.OpenBlood`, starts on demand, and
  exits when idle. Verified on Ubuntu 26.04 with the A70: scan and settings
  reads, and a brightness write through `device.apply`.
- [x] **Build the Qt Quick app.** The
  [Linux app](src/interface/gui/linux/README.md) follows the macOS design
  and talks to the D-Bus service. Verified on Ubuntu 26.04 with the A70:
  settings read, button preset switch, and a brightness change applied and
  restored through the app's controller with readback.
- [x] **Install the udev rule from the app.** The access screen installs the
  rule through `pkexec` and replays the device events.
- [ ] **Verify every setting and firmware flow from the Linux app.** Key
  recording, other settings writes, mode switching, and recovery still
  need checking by hand.

## Windows app

- [x] **Carry the service protocol through COM.** `open-blood-service.exe`
  is an out-of-process COM server that Windows starts on demand and that
  exits 60 seconds after its last client. Its type library marshals the
  one-method interface. Verified on Windows 11 ARM64 with MSVC: a `--call`
  through COM reached the engine.
- [x] **Build the WinUI 3 app.** The [Windows app](src/interface/gui/windows/README.md)
  follows the chosen Hybrid design: the one-page layout from Fluent cards
  with the Bloody red, sheets that confirm on the right, and fader-style
  slider thumbs. Verified on Windows 11 ARM64 with the A70: settings read,
  and a brightness change applied and restored through the app with readback.
- [x] **Name the button profiles.** The apps call WorkShop's M1–M7
  **Profile 1–7** and the profile cycle **Next profile**.
- [ ] **Verify every setting and firmware flow from the Windows app.** Key
  recording, calibration, mode switching, and recovery need checking by
  hand. The app has no unit tests yet.
- [x] **Package the Windows app as MSIX.** `scripts/package-windows.ps1`
  builds one signed `.msixbundle` for x64 and ARM64 with the COM service
  and the Windows App SDK and .NET runtimes, and a zip of `bloody.exe` for
  each architecture. The manifest declares the COM service. Verified on
  Windows 11 ARM64 with the A70 and a self-signed certificate: the bundle
  installed its ARM64 package, the installed app started the service from
  the package and read the mouse, and removal unregistered the service.
  The x64 CLI read the mouse under emulation; the x64 package is not yet
  tested on an x64 PC. GitHub releases stay signed with the self-signed
  certificate, which users trust once by hand; a trusted certificate and
  the Microsoft Store are not planned.
