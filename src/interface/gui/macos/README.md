# macOS GUI

The SwiftUI app uses the [OpenBlood XPC service](../../../platform/macos/xpc/README.md).
Build it from the repository root with the macOS CMake profile.

```sh
./scripts/build.sh cmake-build-debug-native-apple open_blood_app
open cmake-build-debug-native-apple/OpenBlood.app
```

The About window shows the app version, build number, and packaging date.
The build number is the number of commits reachable from `HEAD`
(`git rev-list --count HEAD`). Rebuilding the same commit in a full clone
keeps the same number. With a shallow clone or a source archive, About shows
`—` for the unavailable build number.

On first launch, choose **Allow Access…** to request Input Monitoring for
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

Interactive automatic calibration, custom keyboard chords, ordinary
button editing in Left Click Programming, and local firmware files
await core support.
