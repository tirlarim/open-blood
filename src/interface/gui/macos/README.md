# macOS GUI

The SwiftUI app uses the [OpenBlood XPC service](../../../platform/macos/xpc/README.md).
Build it from the repository root with the macOS CMake profile.

```sh
./scripts/build.sh cmake-build-debug-native-apple open_blood_app
open cmake-build-debug-native-apple/OpenBlood.app
```

## Signing

Every build type signs the app and its XPC service with the first valid
Apple Development identity in the keychain. The free Personal Team
certificate that Xcode creates for an Apple ID is enough. macOS then
identifies the app by its bundle ID and certificate rather than by the
code hash, so Input Monitoring stays allowed across rebuilds and between
Debug, RelWithDebInfo, and Release builds. Without such an identity, the
build warns and signs ad hoc, and the app asks again after each rebuild.

When the app moves from an ad hoc signature to a certificate, the Input
Monitoring entry still holds the old code hash, so the switch stays on
while the app keeps asking. Remove OpenBlood from the list with **−**
and allow it again once.

The certificate name contains the Apple ID email, and the signature
shows it. To choose an identity explicitly, configure with
`-DOPEN_BLOOD_CODESIGN_IDENTITY=<SHA-1 or name>`, or pass `-` for ad hoc
signing.

## Disk image

`open_blood_dmg` packages the app into a drag-to-install disk image with
a branded background, the app icon as the volume icon, and an
Applications link. It needs `create-dmg` and `rsvg-convert`:

```sh
brew install create-dmg librsvg
cmake --preset relwithdebinfo-arm64-llvm
./scripts/build.sh cmake-build-relwithdebinfo-arm64-llvm open_blood_dmg
```

The image is written to the build directory as
`OpenBlood-VERSION-BUILD-macos-ARCH.dmg`. Use an `arm64` or `x86_64`
preset for distribution. The `native` presets tune the code for the
build machine's CPU. Release images come from RelWithDebInfo, since Release
builds have no debug information. The script keeps the dSYMs next to the
app's and the service's binaries, where the stack traces read source
files and lines, and signs the app again. The [background](../../../../resources/packaging/macos/dmg-background.svg)
is kept as SVG and rendered to a Retina TIFF at packaging time. Finder lays out the
window through AppleScript, so the first run asks to allow the terminal
to control Finder. Set `OPEN_BLOOD_DMG_NO_FINDER=1` on a machine without
a GUI session to skip the layout.

Without `OPEN_BLOOD_SIGN_IDENTITY`, the script signs the app with the same
Apple Development identity as the build, so Input Monitoring stays
allowed after an update. Without that identity, it signs ad hoc. On
another Mac, Gatekeeper blocks the downloaded app until the user allows it in
**System Settings → Privacy & Security**. For public releases, set
`OPEN_BLOOD_SIGN_IDENTITY` to a Developer ID Application identity and
`OPEN_BLOOD_NOTARY_PROFILE` to a `notarytool` keychain profile. The
script then signs with the hardened runtime, notarizes the image, and
staples the ticket.

## Screen renders

`--render <screens.json> <directory>` draws every screen of a sample file
into PNGs at the display scale, from the sample service replies instead of
the service, so no mouse is needed. Each screen is drawn from the view
hierarchy without the title bar, and dialogs over the dimmed window. Key
names follow the US layout. Controls take the accent color only in the
active app, and macOS activates an app that Launch Services opens, so
start the render with `open`:

```sh
./scripts/build.sh cmake-build-debug-native-llvm open_blood_app
open -W -a "$PWD/cmake-build-debug-native-llvm/OpenBlood.app" \
  --args --render "$PWD/resources/screens/a70.json" /tmp/openblood-macos
```

The app takes focus while it renders.

## Using the app

The About window shows the app version, build number, and packaging date.
The build number is the number of commits reachable from `HEAD`
(`git rev-list --count HEAD`). Rebuilding the same commit in a full clone
keeps the same number. With a shallow clone or a source archive, About shows
`—` for the unavailable build number.

**Check for Updates…** in the app menu asks [Sparkle](https://sparkle-project.org)
for a newer release. On the second launch Sparkle asks whether to check
automatically; then it checks once a day and installs an update when the
app quits or when you choose to relaunch. The feed and its signing key are
described in [Building](../../../../docs/building.md#macos-disk-image).

On first launch, choose **Allow Access** to request Input Monitoring for
OpenBlood. The app supports one connected mouse at a time.

Closing the last window quits OpenBlood. If a device write is already in
progress, OpenBlood waits for it to finish before quitting.

Use **File → Refresh** (⌘R) to reload settings. **File → Apply Changes**
(⌘S) or the **Apply changes** button sends staged edits to the service
and reloads the device settings. You can keep browsing and editing during
the write. New edits stay unsaved until the next Apply. Refresh and firmware
changes wait for the current write to finish. Programming mode changes and
catalog firmware recovery have their own confirmation. Editing is available
for operations supported by the active firmware and saved profiles.

Apply holds the shared device lock for the complete batch. If another
OpenBlood process is using the mouse, Apply reports that the device is busy
and keeps the edits available for retry.

**Calibration** chooses between **Sensor default** and **Manual**. The
sensor default (WorkShop's Preset mode) is the sensor's built-in
calibration and has no level, so the level slider appears only for Manual.
WorkShop shows 16 for the default instead, which is not a level the sensor
uses. In Manual, **Auto Calibrate** measures the level: hold the left button on
the measurement area, move the mouse in a Z across the surface, and
release. The measured level goes into the unsaved changes.

Left Click Programming shows every setting. The button card has no
profile selector. Button 1 sends a single click, N and 3 offer the click
series, and a check box swaps the left and right buttons.

WorkShop saves click series and a Triple Fire that
[stop keyboard assignments](../../../../docs/protocol/left-click-programming.md#records-that-hold-these-sequences).
When the app opens a mouse that still holds them, it replaces them and
restarts the mouse, which takes a few seconds. Your assignments and lighting
stay the same. Keep the mouse connected meanwhile, and quit Bloody WorkShop,
which would write its own sequences again. The S90Pro, S93Pro, S95Pro, and
P91Pro keep them in a separate chip. If you changed click combos or LED effects
there in WorkShop, choose a click series for N and for 3 in the app instead,
and assign a button with Triple Fire again.

Firmware with the `wheel-color` patch, which the app installs when the
image offers it, adds a **Wheel** row to the Lighting card: one color in
Full Key Programming and one per click mode of 1, N, and 3 in Left Click
Programming. A color opens a picker with a red × green square, since the
wheel has no blue. A drag redraws only the square or the slider it
moves; the fields and the draft follow when it ends. See
[Choose the scroll wheel colors](../../../../docs/cli.md#choose-the-scroll-wheel-colors).

Custom keyboard chords and local firmware files await core support.
