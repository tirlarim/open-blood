# Open Blood

A native engine and command-line client for A4Tech Bloody mice on macOS,
Linux, and Windows, with a macOS app. The
A70 is the currently supported model.
See [FEATURES.md](FEATURES.md) for completed and planned work.
The [WorkShop 8 feature inventory](WORKSHOP_UI.md) and
[HID protocol notes](PROTOCOL.md) record the research from the C prototype.

## License

The OpenBlood code is licensed under [PolyForm Noncommercial 1.0.0](LICENSE.md).
See [NOTICE](NOTICE) for the required attribution. Manufacturer firmware images
in `resources/bin/` and third-party dependencies are subject to their own terms.

## Build

The project is written as C++26 named modules with `import std`. It uses
the shared CLion CMake presets for modules, Homebrew LLVM, Ninja, CMake 4.4
or later, and vcpkg. Apple Clang lacks the dependency scanner that CMake
needs for modules, so its presets are hidden. Set `VCPKG_ROOT` to your
vcpkg installation and initialize the pinned helpers submodule after
cloning.

```sh
brew install cmake ninja llvm
git submodule update --init --recursive
cmake --preset debug-native-llvm
./scripts/build.sh cmake-build-debug-native-llvm
ctest --test-dir cmake-build-debug-native-llvm --output-on-failure
```

In CLion, load the project with the bundled CMake 4.4. CLion 2026.3 fails
to read the CMake 4.5 project model with `CMake File API: Index: 0`; see
[CLion and CMake 4.5](docs/compiler-notes/clion.md).

The `ob` module holds the engine and the `ob.cli` module holds the
command-line interface. Each `.ixx` partition sits next to its `.cpp`
implementation under `src/`, and CMake picks up new files there without
listing them. The engine handles the JSON
[service protocol](docs/service-protocol.md) for GUI clients, and the XPC
service's Objective-C++ code reaches it through the plain C++ header
[`Requests.hpp`](src/platform/macos/xpc/Requests.hpp).
The executables link the libc++ of the selected Homebrew LLVM keg
statically and export no symbols, so Apple's libc++ in the same process
stays separate. Homebrew builds that libc++ for the current macOS, so the
app requires macOS 27. Linker warnings are hidden; configure with
`-DVERBOSE_LINKAGE_WARNINGS=ON` to show them.

The build script keeps Ninja output in a log. On failure it shows the
last 30 lines and the path to the full log. Pass a CMake target as the
second argument to build only that target.

`bloody` is a single self-contained executable. CMake compiles
`resources/devices.json`, `resources/firmware.json`,
`resources/buttons.json`, and the recovery images that the firmware
catalog references into the engine, so the CLI
can be copied anywhere without other files. The XPC service in the app
uses the same embedded resources. Rebuild after editing the catalogs.
See [Adding a model](ARCHITECTURE.md#adding-a-model) for the catalog
format.

GoogleTest comes from vcpkg. CTest discovers the GoogleTest cases when
`BUILD_TESTING` is enabled. The status smoke test also works with no mouse attached.

### macOS disk image

```sh
brew install create-dmg librsvg
cmake --preset relwithdebinfo-arm64-llvm
./scripts/build.sh cmake-build-relwithdebinfo-arm64-llvm open_blood_dmg
```

This builds `OpenBlood-VERSION-BUILD-macos-arm64.dmg` in the build
directory. See [Disk image](src/interface/gui/macos/README.md#disk-image)
for signing and notarization.

### Linux

The Linux presets use LLVM from apt.llvm.org, libc++, and mold. On
Ubuntu 26.04, add the `llvm-toolchain-resolute-23` repository, install
CMake 4.4 or later from Kitware, and run:

```sh
sudo apt install clang-23 clang-tools-23 lld-23 llvm-23 libc++-23-dev libc++abi-23-dev \
  mold ninja-build git curl zip unzip tar pkg-config libudev-dev
export VCPKG_FORCE_SYSTEM_BINARIES=1   # required by vcpkg on ARM64
cmake --preset debug-native-linux-llvm
./scripts/build.sh cmake-build-debug-native-linux-llvm
sudo install -m 0644 resources/packaging/linux/70-open-blood.rules /etc/udev/rules.d/
sudo udevadm control --reload
```

Replug the mouse after installing the rule.

### Linux packages

```sh
./scripts/package-linux-docker.sh
```

This builds four packages in Docker, for ARM64 and x86-64:
`open-blood_VERSION-BUILD_ARCH.deb` on Ubuntu 26.04 and
`open-blood-VERSION-BUILD.fc44.ARCH.rpm` on Fedora 44. Each package installs
`bloody`, the [Linux app](src/interface/gui/linux/README.md), the D-Bus
service, and the udev rule, and applies the rule to a connected mouse.
vcpkg fetches the private tirlarim ports through the host's SSH agent. On
Apple silicon, select the Apple Virtualization framework in Docker Desktop
and turn on Rosetta for the x86-64 builds, and give it about 30 GB of disk.

The engine uses generic CPU code and links only glibc 2.38, libudev, and
libsystemd, so each architecture builds it once on Ubuntu and both packages
use it. The app is built against the Qt of each distribution, 6.8 or later,
so a package installs on that release and later ones.

The engine is built as RelWithDebInfo, so the stack traces of its errors
show source files and lines. `bloody` keeps its DWARF, compressed, and
works on its own when it is copied out of the package. The D-Bus service
is stripped, and its DWARF goes to
`/usr/lib/debug/usr/libexec/open-blood/open-blood-service.debug`, which
libbacktrace and gdb find through the debug link. The app is a stripped
Release build.

`scripts/package-linux.sh` builds the package for the machine it runs on;
the Docker script runs it in the containers.

### Windows

The Windows presets use MSVC from Visual Studio 2022 17.6 or later with
Ninja, CMake 4.4 or later, and vcpkg. Run CMake from a Developer
PowerShell, which provides `cl.exe` and the Windows SDK. CLion and Visual
Studio set up that environment when they open the CMake project.

```powershell
winget install Kitware.CMake Ninja-build.Ninja Git.Git
cmake --preset debug-native-msvc
cmake --build cmake-build-debug-native-msvc
ctest --test-dir cmake-build-debug-native-msvc --output-on-failure
```

Native presets build for the developer environment's target architecture,
ARM64 or x64. `bloody.exe` links the static CRT and needs no Visual C++
redistributable. Windows lets HID clients open the mouse's vendor
collection without extra permissions.

### Windows packages

```powershell
.\scripts\package-windows.ps1 -Certificate OpenBlood.pfx -CertificatePassword <password>
```

This builds the engine for x64 and ARM64 with generic CPU code, the
other architecture with the cross compiler of Visual Studio, and writes
the GitHub release files to `cmake-build-package-windows`:

| File | Contents |
| --- | --- |
| `OpenBlood_VERSION.msixbundle` | The [Windows app](src/interface/gui/windows/README.md) and the COM service for both architectures, with the Windows App SDK and .NET runtimes |
| `OpenBlood.cer` | The public certificate that signed the bundle |
| `bloody_VERSION_ARCH.zip` | `bloody.exe` for one architecture |

The package declares the [COM service](src/platform/windows/com/README.md),
so installing it registers the service and removing it unregisters the
service. VERSION is the app's version followed by the commit count, so
each release installs over the previous one.

GitHub releases are signed with a self-signed certificate; the project
does not buy a trusted one or publish through the Microsoft Store. Sign
every release with the same certificate, so users trust it only once, and
keep the `.pfx` and its password out of the repository. The certificate's
Publisher must match `CN=tirlarim` in the
[manifest](src/interface/gui/windows/Package.appxmanifest). The release
certificate was created with:

```powershell
winapp cert generate --publisher "CN=tirlarim" --output OpenBlood.pfx --password <password> --valid-days 1825
```

Windows installs a package with a self-signed signature only after the
user trusts its certificate once, from an administrator PowerShell:

```powershell
Import-Certificate -FilePath OpenBlood.cer -CertStoreLocation Cert:\LocalMachine\TrustedPeople
Add-AppxPackage OpenBlood_VERSION.msixbundle
```

After that, opening the bundle installs or updates the app. Windows picks
the package for its architecture.

## Check device status

```sh
./cmake-build-debug-native-llvm/bloody status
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

### HID traces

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
OPEN_BLOOD_HID_TRACE=1 ./cmake-build-debug-native-llvm/bloody cpi-profile
./cmake-build-debug-native-llvm/bloody trace-show ~/Library/Logs/OpenBlood/bloody-*.hidtrace
```

`trace-show` prints one line per record with the time since the first
record, the bytes without trailing zero padding, and the request name.

## Back up device flash

```sh
./cmake-build-debug-native-llvm/bloody backup ~/bloody-a70-flash.bin
```

Flash backup supports one connected A70 in normal mode with firmware
`0x13` in either programming mode (`ff32:04ec` or `ff32:04ef`). The CLI compares two complete
reads and confirms that temporary read access is closed before publishing
the 32,768-byte raw image. Specify a new file in an existing directory.
Invalid destinations rejected during argument parsing return exit code 2.

## Read raw button slots

```sh
./cmake-build-debug-native-llvm/bloody button-slots
```

The command reads the configuration report from one supported mouse in
normal mode. It shows the firmware family and raw values for slots
`0x08` through `0x17`. Physical button assignments and action codes
require further verification.

## Read the active and saved CPI presets

```sh
./cmake-build-debug-native-llvm/bloody cpi-profile
./cmake-build-debug-native-llvm/bloody raw cpi-profile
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
See [the query protocol](docs/protocol/cpi.md#requesting-the-active-cpi-preset).

## Select a CPI preset for the current session

```sh
./cmake-build-debug-native-llvm/bloody cpi-select 4
```

Pass an enabled preset number from `bloody cpi-profile`. The command
reads the preset from the profile in use, applies it, and checks the active
index. The saved startup selection still applies after a power cycle.

## Save a startup CPI preset

```sh
./cmake-build-debug-native-llvm/bloody cpi-startup 4
```

Pass an enabled preset number from an enabled custom profile.
The command saves the selection in flash and verifies it by reading it back.
The mouse uses the saved preset after the next power cycle. Use `cpi-select`
to change the active preset in the current session.

## Save CPI values for a preset

```sh
./cmake-build-debug-native-llvm/bloody cpi-set 2 1300
./cmake-build-debug-native-llvm/bloody cpi-set 3 3200 4700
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
./cmake-build-debug-native-llvm/bloody cpi-custom disable
./cmake-build-debug-native-llvm/bloody cpi-custom enable
```

`disable` selects the factory profile for the next power cycle. `enable`
selects the saved custom profile. Both commands preserve the saved custom
presets and startup number. Reconnect the mouse to load the selected profile.

## Read and set the Key Response delay

```sh
./cmake-build-debug-native-llvm/bloody key-response
./cmake-build-debug-native-llvm/bloody key-response-set 7
```

On the A70 with firmware `0x13`, `key-response` shows the delay saved in
flash and identifies its button profile. `key-response-set` accepts an
integer from 0 to 16 ms. It requires a valid, enabled custom button profile.
The command verifies the saved setting before applying the new delay.

## Read and set the reporting rate

```sh
./cmake-build-debug-native-llvm/bloody report-rate
./cmake-build-debug-native-llvm/bloody report-rate-set 500
```

On the A70 with firmware `0x13`, `report-rate` shows the active device
setting and the saved startup rate. `report-rate-set` accepts 125, 250,
500, 1000, or 2000 Hz and requires a valid, enabled custom CPI profile.
It verifies the saved profile and confirms the active rate without
changing the selected CPI preset. In a virtual machine, use a low rate;
see [Known issues](#known-issues).

## Read and set sensor calibration

```sh
./cmake-build-debug-native-llvm/bloody calibration
./cmake-build-debug-native-llvm/bloody calibration-set 8
./cmake-build-debug-native-llvm/bloody calibration-default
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
./cmake-build-debug-native-llvm/bloody calibration-auto
./cmake-build-debug-native-llvm/bloody calibration-auto --save
```

Put the A70 on the tracking surface and press Enter to start. Move the
mouse in a Z pattern with the buttons released. Press Enter again to read
the measured level. Ctrl+C cancels the measurement. The default command
reports the level. Use `--save` to apply it and store it in the enabled
custom CPI profile. Keep the sensor over the surface throughout the
measurement. The device can report level 16 when lifted.

## Set lighting

```sh
./cmake-build-debug-native-llvm/bloody lighting
./cmake-build-debug-native-llvm/bloody brightness-set 2
./cmake-build-debug-native-llvm/bloody lighting-effect-set neon-glare
./cmake-build-debug-native-llvm/bloody lighting-color-set ff8000
./cmake-build-debug-native-llvm/bloody lighting-color-reset
```

`brightness-set` applies and saves a level from 0 to 3. Level 0 turns off
the body and wheel lighting. `lighting-effect-set` accepts `lights-off`,
`neon-glare`, `constant`, and `breathing`. It saves the effect in an enabled
custom button profile and applies it immediately. `bloody lighting` reports
the saved effect. Lights Off leaves the wheel lit at nonzero brightness.

`lighting-color-set` shows a constant color given as `RRGGBB` until the
mouse reconnects or `lighting-color-reset` restores the saved effect. It
writes nothing to flash. On the A70 only the rear-center LED shows the exact
color. The other body LEDs mix the same red, green, and blue channels
differently; see [the LED map](docs/protocol/lighting.md#lighting-engine-in-firmware-0x13).

### Use your own Neon Glare colors

Stock firmware cycles Neon Glare through a fixed palette. The
`profile-palette` firmware patch makes it cycle through the seven colors
saved in the button profile instead:

```sh
./cmake-build-debug-native-llvm/bloody switch-mode click --patch profile-palette --apply
./cmake-build-debug-native-llvm/bloody lighting-palette-set ff0000 ff8000 ffff00 00ff00 00ffff 0000ff ff00ff
```

With `--patch smooth-palette`, Breathing fades smoothly from each
saved color to the next at constant brightness, and Neon Glare also uses
the saved colors:

```sh
./cmake-build-debug-native-llvm/bloody switch-mode click --patch smooth-palette --apply
./cmake-build-debug-native-llvm/bloody lighting-effect-set breathing
./cmake-build-debug-native-llvm/bloody lighting-wave-set sine
./cmake-build-debug-native-llvm/bloody lighting-speed-set 5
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
./cmake-build-debug-native-llvm/bloody lighting-channel-set red --curve sine --speed 128 --phase 0 --high 255
./cmake-build-debug-native-llvm/bloody lighting-channel-set green --curve sine --speed 128 --phase 85 --high 255
./cmake-build-debug-native-llvm/bloody lighting-channel-set blue --curve sine --speed 128 --phase 170 --high 255
```

Curves are `triangle`, `sine`, `log`, `steps`, `sawtooth`, and `constant`.
`--speed` (0–255) sets how far the channel moves per Breathing step: 128 is
one cycle per breath at the stock speed, and `lighting-speed-set` scales
all three channels. `--phase` (0–255) shifts the channel along its curve,
and `--low` and `--high` set its range. The first channel command turns the
other channels off. The channel settings replace the saved colors, so
`lighting-palette-set` is needed again for Neon Glare or the colour fade.
The effects run in the mouse's main loop; see
[processor time](docs/protocol/lighting.md#processor-time).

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
./cmake-build-debug-native-llvm/bloody buttons
./cmake-build-debug-native-llvm/bloody buttons --profile 2
./cmake-build-debug-native-llvm/bloody button-profiles
./cmake-build-debug-native-llvm/bloody button-profile-count-set 2
./cmake-build-debug-native-llvm/bloody button-profile-select 2
./cmake-build-debug-native-llvm/bloody button-profile-trigger
./cmake-build-debug-native-llvm/bloody button-profile-trigger-set 3
./cmake-build-debug-native-llvm/bloody button-set middle --key a
./cmake-build-debug-native-llvm/bloody button-set forward --key keypad-enter
./cmake-build-debug-native-llvm/bloody button-set middle --mouse middle
./cmake-build-debug-native-llvm/bloody button-set scroll-up --mouse middle
./cmake-build-debug-native-llvm/bloody button-set scroll-up --scroll up
./cmake-build-debug-native-llvm/bloody button-set n --cpi cycle
./cmake-build-debug-native-llvm/bloody button-set forward --cpi hold
./cmake-build-debug-native-llvm/bloody button-set forward --sniper 2
./cmake-build-debug-native-llvm/bloody button-set back --office double-click
./cmake-build-debug-native-llvm/bloody button-set forward --media mute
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
keyboard keys (including keypad keys and modifiers), button and wheel
click assignments, vertical scrolling, CPI up/down/cycling,
No Setting, and built-in Office and Multi-Media bindings.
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
actions on mouse input are tracked separately in [FEATURES.md](FEATURES.md).

### Left Click Programming

```sh
./cmake-build-debug-native-llvm/bloody click-programming
./cmake-build-debug-native-llvm/bloody click-programming-set N double-hit
./cmake-build-debug-native-llvm/bloody click-programming-set 3 four-combos
./cmake-build-debug-native-llvm/bloody click-programming-swap on
./cmake-build-debug-native-llvm/bloody click-programming-swap off
```

On the A70 in Left Click Programming mode (`ff32:04ef`, firmware
`0x13`), the command shows the factory and saved custom assignments
for `N` and `3`, the profile in use, and the custom left/right button
swap setting.

`click-programming-set` accepts `double-hit`, `triple-hit`,
`four-combos`, and `right-click` for either `N` or `3`.
WorkShop saves its click presets with a movement word. After one of them
runs, the mouse ignores keyboard assignments until it restarts.
OpenBlood writes the presets without that word. Saving any preset also
rewrites a WorkShop preset on the other selector, and `click-programming`
marks the WorkShop presets that still need to be saved again.
Both write commands save the requested change to flash and apply it in the
same USB session.

Other settings use the same commands as in Full Key Programming. In this
mode they write the Left Click Programming records and follow the WorkShop
sequences captured in this mode. `buttons` and `button-set` cover profile 1, which WorkShop uses in
this mode. In this mode, `1`, `N`, and `3` select the click mode and
`button-set` keeps them. The profile commands `button-profile*` are
available only in Full Key Programming.

With factory settings, the first write creates the custom click record
from WorkShop's default, as in Full Key Programming.

## Restart, bootloader, and settings reset

```sh
./cmake-build-debug-native-llvm/bloody restart
./cmake-build-debug-native-llvm/bloody enter-bootloader
./cmake-build-debug-native-llvm/bloody reset
```

`restart` reboots the device and reports its USB state. On the A70 with
firmware `0x13`, `enter-bootloader` reboots into `09da:d022` from either
programming mode. Use `bloody recover` to return to normal operation.

From normal mode, `bloody switch-mode MODE --apply` switches between
`key` and `click` and loads the target mode's factory settings. They stay
editable: the first change creates the custom profiles, as WorkShop does. It uses
the verified firmware built into the CLI. Pass a `.sn8encode5` file after
`MODE` to use a local image instead.
See [Switch programming modes](docs/a70-recovery.md#switch-programming-modes-from-normal-mode).

On an A70 in normal mode with firmware `0x13`, `reset` disables the custom
CPI and button profiles, keeps the current brightness, and restarts the
mouse with factory profiles. The command confirms that the normal USB
and HID interfaces return. Use `bloody backup PATH` to keep a copy of
the flash before resetting.

For an A70 that appears as `09da:d022`, follow the
[bootloader recovery procedure](docs/a70-recovery.md).

## Known issues

### Slow movement is lost at 2000 Hz in a virtual machine

When the mouse is passed through to a virtual machine with a 2000 Hz
reporting rate, slow and steady movement does not move the pointer at
all. Fast movement moves it, but it stops again as soon as the movement
slows down. This happens whether or not OpenBlood is running.

Seen on 2026-11-26 with the A70 passed through by UTM (QEMU, Apple
silicon) to Ubuntu 26.04: 2000 Hz was nearly unusable and 125 Hz worked
normally. The emulated USB controller probably cannot keep up with the
interrupt rate, so the guest drops small motion reports. Set a low
reporting rate, such as 125 or 250 Hz, before passing the mouse to a
virtual machine, and restore it afterwards. Older or slower hosts may
need the same. Native installs have not shown the problem.

### Windows apps draw black windows in a virtual machine

In the Windows 11 ARM virtual machine in UTM with GPU acceleration, app
windows sometimes draw entirely black, on screen and in screen captures. The
OpenBlood window and other WinUI windows are affected. Restarting the app
brings the content back. While the machine is in this state, the app's own
snapshots can also lose parts: a white image, or a dash in place of a check
box's check mark. On 2026-11-28 a restart of the virtual machine fixed both. Native installs have not shown the problem. For
screenshots in such a machine, `OpenBlood.exe --snapshot` draws the window's
XAML straight into a PNG without the screen. See the
[Windows app](src/interface/gui/windows/README.md#build-and-run).

## Architecture

See [ARCHITECTURE.md](ARCHITECTURE.md) for the design discussion and the
proposed roadmap for multiple models, platforms, and frontends.

The `open_blood_core` target handles HID reports through HIDAPI and
contains the device protocol and codecs. The macOS engine target,
`open_blood_engine`, uses IOKit and Core Foundation for USB discovery and
reconnect tracking. The public status API returns C++ values. The CLI
uses CLI11 for command parsing and calls `DeviceStatus::printStatus()`
for console output. The targets use the shared headers template PCH and
fixed-width types. Device errors carry their captured stack and the entry
point reports them through the shared logger.

The [device catalog](resources/devices.json) currently describes the A70.
HID protocol constants live in [`Config.hpp`](src/core/device/Config.hpp).
Core Foundation and IOKit ownership utilities live in
[`src/platform/macos/`](src/platform/macos/).

The CLI links the engine in-process. The macOS and Linux apps call the same
device operations through their XPC and D-Bus services. See the
[repository layout](ARCHITECTURE.md#repository-layout) for their locations.

### Build the macOS app

```sh
./scripts/build.sh cmake-build-debug-native-llvm open_blood_app
open cmake-build-debug-native-llvm/OpenBlood.app
```

The target builds and signs the SwiftUI app and embeds
`OpenBloodCore.xpc`. Grant OpenBlood Input Monitoring on first launch
to allow access to the mouse. See the
[macOS app notes](src/interface/gui/macos/README.md).

### Connect another macOS UI

Build the `open_blood_xpc` target and embed `OpenBloodCore.xpc` in the
app's `Contents/XPCServices/` directory. Open an `NSXPCConnection` to
`com.tirlarim.openblood.core` and use the `OpenBloodXPC` protocol to
send versioned JSON requests. The service uses the same device operations
as the CLI. See the [client example](src/platform/macos/xpc/README.md) and the
[method reference](docs/service-protocol.md).

### Build the Linux app

The Qt Quick app in [`src/interface/gui/linux`](src/interface/gui/linux/README.md)
is a separate CMake project that uses the system Qt. Register
`open-blood-service` first, then:

```sh
cmake -S src/interface/gui/linux -B cmake-build-gui-linux -G Ninja
cmake --build cmake-build-gui-linux
./cmake-build-gui-linux/open-blood
```

### Connect a Linux UI

The Linux build also produces `open-blood-service`, which carries the
same JSON protocol on the session bus as `com.tirlarim.OpenBlood`. The
bus starts it on demand. See the
[D-Bus service notes](src/platform/linux/dbus/README.md) for registering
a development build and calling it.
