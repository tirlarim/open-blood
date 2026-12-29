# Command-line reference

`bloody` inspects and configures the mouse from a terminal. The packages
install it, and `bloody --help` lists every command. Each command checks
the model and firmware it supports and refuses others.

## Install

The Linux packages include `bloody`. On macOS and Windows, download it
from the
[latest release](https://github.com/tirlarim/open-blood/releases/latest):

- macOS: extract `bloody` from `bloody-macOS-cli.zip` and clear the
  download flag with `xattr -d com.apple.quarantine bloody`. The terminal
  app that runs it needs Input Monitoring.
- Windows: extract `bloody.exe` from `bloody-Windows-cli-x86-64.zip` or
  `bloody-Windows-cli-arm64.zip`.

## Check device status

```sh
bloody status
```

Running the CLI without arguments also shows the status.

| Result | Meaning |
| --- | --- |
| `ready` | macOS can open the configuration interface and read the identity of a supported mouse. The CLI prints the USB product name, VID/PID, firmware family, firmware version, and configuration usage. |
| `detected` | A mouse with a known configuration interface is present, but the CLI cannot open it or read its identity. On Linux, this usually means that the udev rule is missing. |
| `bootloader` | The mouse is in its bootloader, with the USB ID `09da:d020`, `09da:d021`, or `09da:d022`. The CLI reports it from USB enumeration. `bloody recover` restores only the A60 and A70 in `09da:d022`; Bloody WorkShop can restore the others. |
| No device visible | No USB device has a known configuration interface. A mouse that is passed through to a virtual machine is not visible either. |

The status command recognizes a mouse by its configuration interface, since
the USB product ID [differs from mouse to mouse](protocol/device-and-hid.md#usb-product-id),
and uses two HID read requests to confirm a normal device. It sends no feature requests to the
bootloader and changes no settings. Exit code 0 means the scan completed.
Exit code 1 indicates a scan failure and exit code 2 indicates invalid usage.

## Logs

The CLI and the app's XPC service write one log file per run to the
user's log folder and keep the newest 20 files of each program.

| Platform | Folder |
| --- | --- |
| macOS | `~/Library/Logs/OpenBlood` (also shown in Console.app under Log Reports) |
| Linux | `$XDG_STATE_HOME/open-blood/logs`, by default `~/.local/state/open-blood/logs` |
| Windows | `%LOCALAPPDATA%\OpenBlood\Logs` |

Files are named `bloody-DATE_TIME-PID.log` and
`OpenBloodCore-DATE_TIME-PID.log`. Messages are also printed to the terminal.

## HID traces

Each program keeps its latest 16384 HID reports in memory: the feature
reports it sends and reads, the input reports from the mouse's vendor
interface, input reads that time out, HID errors, and notes such as the
operation that starts. Clicks and movement use another interface and are
not recorded. When the mouse does not answer as expected, for example when
no live status report arrives and the app cannot show the active CPI
preset, the program saves the records to the log folder as
`PROGRAM-DATE_TIMEZ-PID-N.hidtrace` and names the file in its log. A
process saves at most five such traces, and the folder keeps the newest 20
of each program.

Set `OPEN_BLOOD_HID_TRACE=1` to save the trace of a CLI command, or of the
Linux D-Bus service when it exits:

```sh
OPEN_BLOOD_HID_TRACE=1 bloody cpi-profile
bloody trace-show ~/Library/Logs/OpenBlood/bloody-*.hidtrace
```

`trace-show` prints one line per record with the time since the first
record, the bytes without trailing zero padding, and the request name.

## Back up device flash

```sh
bloody backup ~/bloody-a70-flash.bin
```

Flash backup supports one connected mouse in normal mode, in either
programming mode. The CLI compares two complete reads and confirms that temporary read access is closed before publishing
the raw image. It has 32,768 bytes on the A60 and A70, and 24,576 or 20,480
bytes on mice with a smaller chip. Specify a new file in an existing directory.
Invalid destinations rejected during argument parsing return exit code 2.

## Read raw button slots

```sh
bloody button-slots
```

The command reads the configuration report from one supported mouse in
normal mode. It shows the firmware family and raw values for slots
`0x08` through `0x17`. Physical button assignments and action codes
require further verification.

## Read the active and saved CPI presets

```sh
bloody cpi-profile
bloody raw cpi-profile
```

On the A70 with firmware `0x13` in either programming mode, `cpi-profile` queries
the active preset index from the mouse and looks up its CPI in the saved
profile when known. The preset row shows `active` for the current selection
and `saved startup` for the power-on selection. A row can carry both
labels. The live reading can be unavailable if the
device does not return a status report. Custom preset rows also show
whether each preset is enabled in the saved table. The factory and custom
rows show nominal X and Y CPI in 100 CPI steps. Presets can have a
different value for each axis.
Use `raw cpi-profile` to inspect the stored words.
See [the query protocol](protocol/cpi.md#requesting-the-active-cpi-preset).

## Select a CPI preset for the current session

```sh
bloody cpi-select 4
```

Pass an enabled preset number from `bloody cpi-profile`. The command
reads the preset from the profile in use, applies it, and checks the active
index. The saved startup selection still applies after a power cycle.

## Save a startup CPI preset

```sh
bloody cpi-startup 4
```

Pass an enabled preset number from an enabled custom profile.
The command saves the selection in flash and verifies it by reading it back.
The mouse uses the saved preset after the next power cycle. Use `cpi-select`
to change the active preset in the current session.

## Save CPI values for a preset

```sh
bloody cpi-set 2 1300
bloody cpi-set 3 3200 4700
```

Use one value for both axes or pass X and Y separately. Values go in
increments of 100 from 100 to the sensor's limit: 12000 on the A70, and
up to 16000 on the PMW3389 mice. The PMW3104 takes one value for both axes
up to 3200. The command changes one row in the
enabled custom profile. Reconnect the mouse or use `cpi-select` to apply
the new setting to the active preset.

To change which custom presets can be selected, use `bloody cpi-enable 5`
or `bloody cpi-disable 5`. Enable the next preset in order or disable the
last enabled preset. To disable the saved startup preset, choose a different
startup preset first. Reconnect the mouse to load the saved range.

## Switch between custom and factory CPI profiles

```sh
bloody cpi-custom disable
bloody cpi-custom enable
```

`disable` selects the factory profile for the next power cycle. `enable`
selects the saved custom profile. Both commands preserve the saved custom
presets and startup number. Reconnect the mouse to load the selected profile.

## Read and set the Key Response delay

```sh
bloody key-response
bloody key-response-set 7
```

On the A70 with firmware `0x13`, `key-response` shows the delay saved in
flash and identifies its button profile. `key-response-set` accepts an
integer from 0 to 16 ms. It requires a valid, enabled custom button profile.
The command verifies the saved setting before applying the new delay.

## Read and set the reporting rate

```sh
bloody report-rate
bloody report-rate-set 500
```

On the A70 with firmware `0x13`, `report-rate` shows the active device
setting and the saved startup rate. `report-rate-set` accepts 125, 250,
500, 1000, or 2000 Hz and requires a valid, enabled custom CPI profile.
It verifies the saved profile and confirms the active rate without
changing the selected CPI preset. With the mouse passed through to a
virtual machine, use 125 or 250 Hz: at 2000 Hz the guest can lose slow
movement.

## Read and set sensor calibration

```sh
bloody calibration
bloody calibration-set 8
bloody calibration-default
```

On the A70 with firmware `0x13`, `calibration` shows the active and saved
levels and their modes. `calibration-set` accepts integer levels from 1 to
16, selects manual Calibration mode, and saves the level in the enabled
custom CPI profile. It verifies both the saved profile and the live level.
`calibration-default` selects the sensor's default calibration, WorkShop's
Preset mode, the same way. It keeps the manual level bits, as WorkShop does,
and `calibration` reports them as the kept manual level. WorkShop shows 16
in Preset mode instead; that number is not a level the sensor uses.

## Measure a sensor calibration level

```sh
bloody calibration-auto
bloody calibration-auto --save
```

Put the A70 on the tracking surface and press Enter to start. Move the
mouse in a Z pattern with the buttons released. Press Enter again to read
the measured level. Ctrl+C cancels the measurement. The default command
reports the level. Use `--save` to apply it and store it in the enabled
custom CPI profile. Keep the sensor over the surface throughout the
measurement. The device can report level 16 when lifted.

## Set lighting

```sh
bloody lighting
bloody brightness-set 2
bloody lighting-effect-set neon-glare
bloody lighting-color-set ff8000
bloody lighting-color-reset
```

`brightness-set` applies and saves a level from 0 to 3. Level 0 turns off
the body and wheel lighting. `lighting-effect-set` accepts `lights-off`,
`neon-glare`, `constant`, and `breathing`. It saves the effect in an enabled
custom button profile and applies it immediately. `bloody lighting` reports
the saved effect. Lights Off leaves the wheel lit at nonzero brightness.

`lighting-color-set` shows a constant color given as `RRGGBB` until the
mouse reconnects or `lighting-color-reset` restores the saved effect. It
writes nothing to flash. OpenBlood refuses the command on mice with separate
LEDs, since their firmware would write to its flash. On the A70 only the
rear-center LED shows the exact color. The other body LEDs mix the same red,
green, and blue channels differently; see [the LED map](protocol/lighting.md#lighting-engine-in-firmware-0x13).

## Choose the scroll wheel colors

The wheel LED has a red and a green die. In Click Programming, stock
firmware lights red, green, or both (yellow) to show the click mode `1`,
`N`, or `3`. Key Programming keeps it red. The `wheel-color` firmware patch
mixes the two at any level, from red through orange and yellow to green. It
includes `smooth-palette`.

```sh
bloody switch-mode click --patch wheel-color --apply
bloody wheel-color-set 1 ff4000
bloody wheel-color-set 2 20ff00
bloody wheel-color-set 3 ff9000
bloody wheel-color
```

`wheel-color-set SLOT RRGG00` saves one slot and the mouse shows it at
once. The LED has no blue, so the last two digits must be `00`. Slots 1,
2, and 3 are the click modes `1`, `N`, and `3` in Click Programming. Key
Programming shows slot 1 in every button profile. The brightness level
scales the colors: level 1 shows an eighth, level 2 half, and level 0 turns
the wheel off. `wheel-color-reset` returns to red, green, and yellow, and
`wheel-color` shows the saved colors.

The colors are saved in unused words of the custom CPI record. Saving them
creates the record when it is missing, disabled, so the mouse keeps its
factory CPI presets. CPI commands keep the colors. A CPI change in WorkShop
rewrites the record and returns the wheel to the stock colors. See
[the wheel LED](protocol/lighting.md#scroll-wheel-led).

## Use your own Neon Glare colors

Stock firmware cycles Neon Glare through a fixed palette. The
`profile-palette` firmware patch makes it cycle through the seven colors
saved in the button profile instead:

```sh
bloody switch-mode click --patch profile-palette --apply
bloody lighting-palette-set ff0000 ff8000 ffff00 00ff00 00ffff 0000ff ff00ff
```

With `--patch smooth-palette`, Breathing fades smoothly from each
saved color to the next at constant brightness, and Neon Glare also uses
the saved colors:

```sh
bloody switch-mode click --patch smooth-palette --apply
bloody lighting-effect-set breathing
bloody lighting-wave-set sine
bloody lighting-speed-set 5
```

`lighting-wave-set` selects Breathing with `fade`, the colour fade, or
with a brightness wave: `sine`, `log`, `steps`, or `sawtooth`. A wave shows
one saved color per breath and changes color while the LEDs are dark.
`lighting-speed-set` accepts 1 (slowest) to 7 (fastest), and 0 restores
the stock speed. Both commands require the `smooth-palette` patch and refuse
otherwise.

`lighting-channel-set` gives red, green, and blue their own curves instead
of a palette. Each option changes one field and keeps the others:

```sh
bloody lighting-channel-set red --curve sine --speed 128 --phase 0 --high 255
bloody lighting-channel-set green --curve sine --speed 128 --phase 85 --high 255
bloody lighting-channel-set blue --curve sine --speed 128 --phase 170 --high 255
```

Curves are `triangle`, `sine`, `log`, `steps`, `sawtooth`, and `constant`.
`--speed` (0–255) sets how far the channel moves per Breathing step: 128 is
one cycle per breath at the stock speed, and `lighting-speed-set` scales
all three channels. `--phase` (0–255) shifts the channel along its curve,
and `--low` and `--high` set its range. The first channel command turns the
other channels off. The channel settings replace the saved colors, so
`lighting-palette-set` is needed again for Neon Glare or the colour fade.
The effects run in the mouse's main loop; see
[processor time](protocol/lighting.md#processor-time).

In the macOS, Linux, and Windows apps, a mouse with `smooth-palette` lists
the animation presets and **Custom Animation** in the Effect menu instead of
Breathing. Without the patch, **Install…** in the Lighting panel installs
it, and the mode switch dialog keeps it with **Lighting animations**.
**Edit…** in the Lighting panel opens graphs of red, green, and blue over
time: drag the points to change the palette colours, or the
handles to change each channel's range, cycle, and shift. **Apply
changes** saves the animation.

`--patch` modifies the verified WorkShop image before writing it and
refuses an image whose words differ from the expected originals. Like any
mode switch, it overwrites saved settings with factory defaults. `recover`
accepts the same option. The colors stay in flash and survive restarts.
Installing stock firmware again, with `switch-mode` or WorkShop, removes the
patch. `bloody lighting` lists the saved colors.

## Read and change button assignments

```sh
bloody buttons
bloody buttons --profile 2
bloody button-profiles
bloody button-profile-count-set 2
bloody button-profile-select 2
bloody button-profile-trigger
bloody button-profile-trigger-set 3
bloody button-set middle --key a
bloody button-set forward --key keypad-enter
bloody button-set middle --mouse middle
bloody button-set scroll-up --mouse middle
bloody button-set scroll-up --scroll up
bloody button-set n --cpi cycle
bloody button-set forward --cpi hold
bloody button-set forward --sniper 2
bloody button-set back --office double-click
bloody button-set forward --media mute
```

`buttons` reads the active button profile by default and shows the raw
words for unknown assignments. `button-profile-select` activates a saved
profile from 1 to 7 in Full Key Programming and checks the live profile
number. It leaves flash unchanged. Factory settings provide only profile 1.

`button-profiles` lists the enabled, disabled, and missing profiles and
marks the active one. `button-profile-count-set COUNT` enables the first
`COUNT` stored profiles in an enabled custom profile. With all seven
profiles stored, a count of 2 disables profiles 3–7 while keeping their
assignments in flash.
If the current profile is disabled by the new count, the command selects
profile 1. Profiles omitted from a WorkShop upload are missing from the
mouse and can be loaded again from WorkShop.

`button-profile-trigger` reads the shared mouse button that cycles
profiles. `button-profile-trigger-set` needs an enabled custom Full Key
Programming profile. It accepts `middle`, `back`, `forward`, `1`, `n`,
and `3`. It replaces the new button's assignments across the saved
profiles and clears the previous trigger's assignments to No Setting.
The active profile stays selected.

`button-set` saves and applies one binding
in the active custom profile. It supports individual
keyboard keys (including keypad keys and modifiers), keys with
modifiers, button and wheel
click assignments, vertical scrolling, CPI up/down/cycling,
No Setting, and built-in Office and Multi-Media bindings.
Add `--modifier ctrl`, `shift`, `alt`, or `gui` to `--key` once for
each modifier to hold with the key; for example,
`button-set back --key u --modifier ctrl --modifier shift` assigns
Ctrl+Shift+U. On macOS, `alt` is Option and `gui` is Command.
Use `--sniper 1` through `--sniper 6` on the right or either side button
for the captured WorkShop Sniper Rifle presets. Preset 1 is also
available as `--cpi hold`. The mouse uses its temporary CPI override
while you hold that button. `cpi-profile` reports the override and the
selected normal preset while the override is active.
Office shortcuts send the Control key and the named letter, as in
WorkShop. For example, `--office copy` sends Ctrl+C. The receiving macOS
app controls how it handles that shortcut. The command protects the
reserved profile switch and the first profile's left click. Use
`button-set --help` for supported inputs and actions.
`--office all-minimum` reproduces WorkShop's GUI+M sequence. On macOS
this is Command+M. `--office triple-fire` writes WorkShop's timed
left-click and pointer movement sequence with `260c` in front. Without that
word, the mouse applies only the first pull and then ignores keyboard
assignments until it restarts.
Multi-Media bindings emit standard HID usages. The host controls their
effects, including sleep and power-down requests.

Open Blood configures the actions stored and executed by the mouse.
WorkShop handles Screen Capture, Mouse Gestures, Open a file, Paste
Text, Minimum, and Maximum in its Windows process. Custom macOS
actions on mouse input are tracked separately in [FEATURES.md](../FEATURES.md).

## Left Click Programming

```sh
bloody click-programming
bloody click-programming-set N double-hit
bloody click-programming-set 3 four-combos
bloody click-programming-swap on
bloody click-programming-swap off
```

On the A70 in Left Click Programming mode (`ff32:04ef`, firmware
`0x13`), the command shows the factory and saved custom assignments
for `N` and `3`, the profile in use, and the custom left/right button
swap setting.

`click-programming-set` accepts `double-hit`, `triple-hit`,
`four-combos`, and `right-click` for either `N` or `3`.
WorkShop saves its click presets with a movement word. After one of them
runs, the mouse ignores keyboard assignments until it restarts.
OpenBlood writes the presets without that word. Every command that saves
the button record, such as `button-set`, `key-response-set`, and
`lighting-effect-set`, also replaces WorkShop's presets and its Triple Fire.
The apps replace them on their own when they open the mouse.
`click-programming` marks the WorkShop presets that are still in the mouse. If
keyboard assignments have already stopped, run `bloody restart` or reconnect
the mouse once after the save. The S90Pro, S93Pro, S95Pro, and P91Pro keep these
sequences in a separate chip. If `click-programming` shows an unrecognized
assignment there, choose a preset for `N` and for `3`.
Both write commands save the requested change to flash and apply it in the
same USB session.

Other settings use the same commands as in Full Key Programming. In this
mode they write the Left Click Programming records and follow the WorkShop
sequences captured in this mode. `buttons` and `button-set` cover profile 1, which WorkShop uses in
this mode. In this mode, `1`, `N`, and `3` select the click mode and
`button-set` keeps them. The profile commands `button-profile*` are
available only in Full Key Programming.

With factory settings, the first write creates the custom click record
from WorkShop's default, as in Full Key Programming, without the presets that
stop keyboard assignments.

## Restart, bootloader, and settings reset

```sh
bloody restart
bloody enter-bootloader
bloody reset
```

`restart` reboots the device and reports its USB state. On the A60 and A70,
`enter-bootloader` reboots into `09da:d022` from either programming mode. Use `bloody recover` to return to normal operation.

From normal mode, `bloody switch-mode MODE --apply` switches between
`key` and `click` and loads the target mode's factory settings. They stay
editable: the first change creates the custom profiles, as WorkShop does. It uses
the verified firmware built into the CLI. Pass a `.sn8encode5` file after
`MODE` to use a local image instead.
See [Switch programming modes](a70-recovery.md#switch-programming-modes-from-normal-mode).

In normal mode, `reset` disables the custom
CPI and button profiles, keeps the current brightness, and restarts the
mouse with factory profiles. Mice with separate LEDs get WorkShop's
default button record instead, so that their LEDs do not stay dark. The
S90Pro, S93Pro, S95Pro, and P91Pro keep these effects in a separate chip, so
`reset` refuses them once a button record was saved. Reset them in Bloody
WorkShop. The command confirms that the normal USB and HID interfaces return.
Use `bloody backup PATH` to keep a copy of the flash before resetting.

For an A70 that appears as `09da:d022`, follow the
[bootloader recovery procedure](a70-recovery.md).
