# OpenBlood macOS XPC service

Build the `open_blood_xpc` target from the repository root and embed
`<build-directory>/OpenBloodCore.xpc` in your app's
`Contents/XPCServices/` directory. Sign the nested service with the app.
The service runs on demand in the host app's session.

```sh
./scripts/build.sh cmake-build-debug-native-apple open_blood_xpc
```

Debug and RelWithDebInfo builds produce `OpenBloodCore.xpc.dSYM` in the
build directory. Keep it with the matching build to resolve crash addresses
to source lines.

Import [`OpenBloodXPC.h`](OpenBloodXPC.h) in your app's bridging header.
Create a Foundation connection using the service bundle identifier.

```swift
let connection = NSXPCConnection(serviceName: "com.tirlarim.openblood.core")
connection.remoteObjectInterface = NSXPCInterface(with: OpenBloodXPC.self)
connection.resume()

let proxy = connection.remoteObjectProxyWithErrorHandler { @Sendable error in
    // Handle a lost or unavailable XPC connection.
    print(error)
} as! OpenBloodXPC

let request = Data(#"{"version":1,"method":"devices.scan"}"#.utf8)
proxy.sendRequest(request) { @Sendable response in
    // Decode the response and update UI state on the main actor.
    print(String(decoding: response, as: UTF8.self))
}
```

Keep the connection alive while the client uses it, then call
`invalidate()`. See [Apple's XPC bundling guide](https://developer.apple.com/library/archive/documentation/MacOSX/Conceptual/BPSystemStartup/Chapters/CreatingXPCServices.html).

## Request and response

The payload is UTF-8 JSON. Requests contain `version` (currently `1`),
a `method` string, and an optional `params` object. Requests are limited
to 64 KiB. Handle one of these response shapes.

```json
{"version":1,"result":{"devices":[],"inputMonitoringGranted":false}}
{"version":1,"error":{"code":"invalid-request","message":"preset must be between 1 and 7."}}
```

Codes are `invalid-request`, `unsupported-version`, `unknown-method`,
`device-busy`, `device-error`, `cancelled`, and `internal-error`. A
`device-busy` reply means another process owns the HID lock and the
request made no changes. Treat the message as display text. A connection
error is reported through NSXPCConnection's proxy error handler. Refresh
the affected settings after an interruption before retrying a write.

The service runs requests on one dedicated HID thread and shares a
machine-wide HID lock with other service instances and the standalone CLI.
`device.apply` holds the lock from connection verification through the
last write in the batch. Setting operations use the engine's single
supported mouse in normal mode. `devices.scan` can report
multiple devices, so check the count before offering edits. Rescan on
connection changes. Preset numbers are one-based. Unknown readings are
returned as `null`.

On macOS, HID access can require Input Monitoring for the host app.
Use `inputMonitoringGranted` with the device state to guide the user to
System Settings when a mouse appears as `detected`. The host app can
request access with `CGRequestListenEventAccess()`, then reconnect to the
service after the user grants access.
[Apple's Input Monitoring settings](https://support.apple.com/guide/mac-help/mchl4cedafb6/mac)

## Methods

Requests without listed parameters can omit `params`. Write methods
return `{}` on success unless specified.

| Method | Parameters | Result |
| --- | --- | --- |
| `service.info` | | `protocolVersion`, `limits` with CPI, reporting rates, button delay, calibration levels, brightness and lighting effects for the implemented protocol |
| `devices.scan` | | `inputMonitoringGranted` and `devices` with USB IDs, location, optional `connectionId`, state (`ready`, `detected`, `bootloader`), detail and optional identity |
| `bootloader.identify` | | Verified `modelId` or `null` for an unconfirmed bootloader |
| `cpi.get` | | `factory` and `custom` tables, selected `source`, `activePreset`, temporary `override` flag |
| `cpi.set` | `preset`, `x`, `y` | |
| `cpi.select`, `cpi.setStartup` | `preset` | |
| `cpi.setPresetEnabled` | `preset`, `enabled` | |
| `cpi.setCustomEnabled` | `enabled` | |
| `reportingRate.get` | | `savedHz`, `activeHz` |
| `reportingRate.set` | `hertz` | |
| `buttonDelay.get` | | `milliseconds`, `custom` |
| `buttonDelay.set` | `milliseconds` | |
| `calibration.get` | | `active` and `saved`, with `level` and `manual` |
| `calibration.set` | `level` | |
| `lighting.get` | | `activeBrightness`, `savedBrightness`, `savedEffect` |
| `lighting.setBrightness` | `level` | |
| `lighting.setEffect` | `effect` ID from `service.info` | |
| `buttons.get` | Optional `preset`, defaults to active | `preset`, `custom`, `inputs` keyed by button name with `label`, `keyboardUsage`, `cpiAction`, `pressWord`, `releaseWord` |
| `buttons.presets` | | `active`, `enabledCount`, `storedCount` |
| `buttons.selectPreset` | `preset` | |
| `buttons.setEnabledCount` | `count` | `enabledCount` |
| `buttons.trigger` | | Profile-switch `input` or `null` |
| `buttons.setTrigger` | `input` | |
| `buttons.assign` | `input`, `action` object | |
| `click.get` | | `factory` mapping and optional `custom` object with `assignments`, `enabled`, `swapped` |
| `click.assign` | `input` (`N` or `3`), `action` | |
| `click.swap` | `enabled` | |
| `device.apply` | `connectionId`, nonempty `commands` array of `{ "method": ..., "params": {...} }` settings writes | |
| `device.restart`, `device.reset` | | Restart returns device status |
| `firmware.catalog` | | `images` with `modelId`, `modelName`, `mode`, numeric `version`, and `filename` |
| `firmware.switch`, `firmware.recover` | `modelId`, `mode`, numeric `version` from the catalog, optional `connectionId` | Switch returns `changed` |

A ready device's `identity` contains `modelId`, `modelName`,
`firmwareVersion`, `firmwareFamily`, `configurationPage`,
`configurationUsage`, and `mode` (`key`, `click`, or `null`).
An empty scan means no catalog USB device is visible. Use
`bootloader.identify` before presenting recovery images for the
detected model.
Send the `connectionId` from `devices.scan` in `device.apply` and firmware
requests. The service rechecks it while holding the device lock.

A CPI table provides `startupPreset`, `enabledCount`, and `presets`.
Each preset has `number`, `enabled`, and `axes` with `x` and `y` CPI.
Setting the startup preset and selecting the active preset are separate
operations. Send dependent writes in the same `device.apply` request. For
example, send `buttons.selectPreset` together with its `buttons.assign`
commands. The service validates all command arguments before writing and
executes the commands in order. A device error stops the batch. Earlier
writes can already be saved, so re-read settings after applying a batch.

In Full Key Programming, pass an input from `left`, `right`, `middle`,
`forward`, `back`, `scroll-up`, `scroll-down`, `1`, `n`, or `3`.
For a saved single-key assignment, `buttons.get` includes its numeric
HID `keyboardUsage`. Other actions return `null` in that field. Use the
usage to display the key in the current keyboard layout.
For a CPI preset action, `cpiAction` contains the action ID (`up`, `down`,
or `cycle`). Other actions return `null` in that field.
Example for Back → Tab.

```json
{"version":1,"method":"buttons.assign","params":{"input":"back","action":{"kind":"keyboard","usage":43}}}
```

Other action kinds are `none`, `mouse`, `cpi`, `scroll`, `office`,
`media`, and `sniper`. Pass `name` with the corresponding CLI option
value, or `preset` for `sniper`. The engine validates the action against
the button and active profile. In Left Click Programming the available
click actions are `double-hit`, `triple-hit`, `four-combos`, and
`right-click`.

Confirm the selected image and the factory settings reset before sending
a firmware request. The service selects only bundled catalog images and
uses the engine's image and hardware checks. Send model, mode and version
from the catalog rather than a file path. Show a pending state until the
reply and rescan after a mode change or recovery.

The v1 endpoint supports manual sensor calibration. Interactive sampling
and custom image import are future additions.
