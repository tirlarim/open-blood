# macOS GUI

The SwiftUI app uses the [OpenBlood XPC service](../../../platform/macos/xpc/README.md).
Build it from the repository root with the macOS CMake profile.

```sh
./scripts/build.sh cmake-build-debug-native-apple open_blood_app
open cmake-build-debug-native-apple/OpenBlood.app
```

Each time CMake packages the app, it increments the build number for that
build directory. An up-to-date build keeps the previous number. The About
window shows the app version, build number, and packaging date.

On first launch, choose **Allow Access…** to request Input Monitoring for
OpenBlood. The app supports one connected mouse at a time.

Use **File → Refresh** (⌘R) to reload settings. **File → Apply Changes**
(⌘S) or the **Apply changes** button sends staged edits to the service
and reloads the device settings. You can keep browsing and editing during
the write. New edits stay unsaved until the next Apply. Refresh and firmware
changes wait for the current write to finish. Programming mode changes and
catalog firmware recovery have their own confirmation. Editing is available
for operations supported by the active firmware and saved profiles.

Interactive automatic calibration, custom keyboard chords, ordinary
button editing in Left Click Programming, and local firmware files
await core support.
