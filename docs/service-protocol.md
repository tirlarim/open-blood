# Service protocol

Local services expose the engine to GUI clients with a versioned JSON
protocol. The engine implements it in
[`ServiceRequests`](../src/core/application/ServiceRequests.ixx): a service
passes each request to `handleServiceRequest` together with a
`ServiceHost`, which reports client cancellation and, on macOS, Input
Monitoring access. Each platform adds only the transport: the
[macOS XPC service](../src/platform/macos/xpc/README.md), the
[Linux D-Bus service](../src/platform/linux/dbus/README.md), and the
[Windows COM service](../src/platform/windows/com/README.md).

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
request made no changes. Treat the message as display text. The transport
reports a lost connection; refresh the affected settings after an
interruption before retrying a write.

A service runs requests on one dedicated HID thread and shares a
machine-wide HID lock with other service instances and the standalone CLI.
`device.apply` holds the lock from connection verification through the
last write in the batch. Setting operations use the engine's single
supported mouse in normal mode. `devices.scan` can report
multiple devices, so check the count before offering edits. Rescan on
connection changes. Preset numbers are one-based. Unknown readings are
returned as `null`.

`inputMonitoringGranted` in `devices.scan` reports macOS Input Monitoring.
Services on other systems report `true`.

## Methods

Requests without listed parameters can omit `params`. Write methods
return `{}` on success unless specified.

| Method | Parameters | Result |
| --- | --- | --- |
| `service.info` | | `protocolVersion`, `limits` with CPI, reporting rates, button delay, calibration levels, brightness, lighting effects, and the smooth-palette `lightingWaves`, `lightingCurves`, `lightingSpeed`, and `lightingPresets` for the implemented protocol |
| `devices.scan` | | `inputMonitoringGranted` and `devices` with USB IDs, location, optional `connectionId`, state (`ready`, `detected`, `bootloader`), detail and optional identity |
| `bootloader.identify` | | Verified `modelId` or `null` for an unconfirmed bootloader |
| `cpi.get` | | `factory` and `custom` tables, selected `source`, `activePreset`, temporary `override` flag, and `maxCpi`, the highest CPI that `cpi.set` accepts for this mouse |
| `cpi.set` | `preset`, `x`, `y` | |
| `cpi.select`, `cpi.setStartup` | `preset` | |
| `cpi.setPresetEnabled` | `preset`, `enabled` | |
| `cpi.setCustomEnabled` | `enabled` | |
| `reportingRate.get` | | `savedHz`, `activeHz`, and `maxHz`, the highest rate of this mouse |
| `reportingRate.set` | `hertz` | |
| `buttonDelay.get` | | `milliseconds`, `custom` |
| `buttonDelay.set` | `milliseconds` | |
| `calibration.get` | | `active` and `saved`, with `level` and `manual` |
| `calibration.set` | `level` | |
| `calibration.setDefault` | | |
| `calibration.measureStart`, `calibration.measureCancel` | | |
| `calibration.measureFinish` | | `level` |
| `lighting.get` | | `activeBrightness`, `savedBrightness`, `savedEffect`, `savedWave`, `savedSpeed`, `savedPalette`, `savedChannels` (channel mode only), `smoothPalettePatch`, `wheelColorPatch`, and `wheelColors` |
| `lighting.setBrightness` | `level` | |
| `lighting.setEffect` | `effect` ID from `service.info` | |
| `lighting.setAnimation` | `wave`, `speed`, `palette`, `channels` (see below) | |
| `lighting.setWheelColors` | `colors`: three `RRGG00` strings for slots 1, 2, and 3 | |
| `buttons.get` | Optional `preset`, defaults to active | `preset`, `custom`, `inputs` keyed by button name with `label`, `keyboardUsage`, `cpiAction`, `pressWord`, `releaseWord` |
| `buttons.presets` | | `active`, `enabledCount`, `storedCount` |
| `buttons.selectPreset` | `preset` | |
| `buttons.setEnabledCount` | `count` | `enabledCount` |
| `buttons.trigger` | | Profile-switch `input` or `null` |
| `buttons.setTrigger` | `input` | |
| `buttons.assign` | `input`, `action` object | |
| `buttons.repair` | | `changed`, after replacing [sequences that stop key presses](protocol/left-click-programming.md#records-that-hold-these-sequences) in the saved button record |
| `buttons.catalog` | | `office` and `media` actions in menu order, each with `name` and `label`; `office` entries add `menu` (`shortcuts` or `mouse`) |
| `click.get` | | `factory` mapping and optional `custom` object with `assignments`, `enabled`, `swapped` |
| `click.assign` | `input` (`N` or `3`), `action` | |
| `click.swap` | `enabled` | |
| `device.apply` | `connectionId`, nonempty `commands` array of `{ "method": ..., "params": {...} }` settings writes | |
| `device.restart`, `device.reset` | | Restart returns device status |
| `firmware.catalog` | | `images` with `modelId`, `modelName`, `mode`, numeric `version`, `filename`, and the `patches` that fit the image |
| `firmware.switch`, `firmware.recover` | `modelId`, `mode`, numeric `version` from the catalog, optional `patch` from the image's `patches`, optional `connectionId` | Switch returns `changed` |

`lighting.setAnimation` requires the `smooth-palette` firmware patch,
which `lighting.get` reports as `smoothPalettePatch`. It selects Breathing
and writes the wave, speed, and colours or channels in one button record
save. `palette` holds seven `RRGGBB` strings. `channels` holds red, green,
and blue, each with `speed`, `curve`, `phase`, `low`, and `high`. Channel
mode (`wave` `channels`) stores the channels over the first five colours
and keeps the last two; other waves store the palette. Each entry of
`lightingPresets` has `id`, `label`, and an `animation` in the same shape.
Reading `smoothPalettePatch` compares every patch word in flash, which
adds about 0.6 s to `lighting.get` on the test A70.

`lighting.setWheelColors` requires the `wheel-color` firmware patch, which
includes `smooth-palette` and which `lighting.get` reports as
`wheelColorPatch`. With the patch, `wheelColors` holds the three slots,
the stock red, green, and yellow until any are saved; without it,
`null`. Slot 1 is the wheel color in Full Key Programming; Left Click
Programming shows slots 1, 2, and 3 for the click modes of buttons 1, N,
and 3. The wheel has no blue, so each color ends in `00`. The colors live
in unused words of the custom CPI record, and saving them keeps the
factory or custom CPI presets that the mouse uses. When the firmware
catalog lists both patches for an image, the apps install `wheel-color`.

A ready device's `identity` contains `modelId`, `modelName`,
`firmwareVersion`, `firmwareFamily`, `configurationPage`,
`configurationUsage`, and `mode` (`key`, `click`, or `null`).
An empty scan means no catalog USB device is visible. Use
`bootloader.identify` before presenting recovery images for the
detected model.
Send the `connectionId` from `devices.scan` in `device.apply` and firmware
requests. The service rechecks it while holding the device lock.
`firmware.recover` accepts the single loader present even if its
`connectionId` changed. The loader enumerates again when macOS resets its
USB connection or a virtual machine attaches and releases it.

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
usage to display the key in the current keyboard layout. A key with
modifiers returns `null` in `keyboardUsage` and an object in
`keyboardShortcut` with `usage` and `modifiers`, a list of `ctrl`,
`shift`, `alt`, and `gui`. Other actions return `null` in
`keyboardShortcut`.
For a CPI preset action, `cpiAction` contains the action ID (`up`, `down`,
or `cycle`). Other actions return `null` in that field.
Example for Back → Tab.

```json
{"version":1,"method":"buttons.assign","params":{"input":"back","action":{"kind":"keyboard","usage":43}}}
```

Add `modifiers` to hold modifiers with the key. Example for
Back → Ctrl+Shift+U:

```json
{"version":1,"method":"buttons.assign","params":{"input":"back","action":{"kind":"keyboard","usage":24,"modifiers":["ctrl","shift"]}}}
```

Other action kinds are `none`, `mouse`, `cpi`, `scroll`, `office`,
`media`, and `sniper`. Pass `name` with the corresponding CLI option
value, or `preset` for `sniper`. `buttons.catalog` lists the `office` and
`media` names with labels for the platform the service runs on, from
[`resources/buttons.json`](../resources/buttons.json). The engine validates the action against
the button and active profile. In Left Click Programming the available
click actions are `double-hit`, `triple-hit`, `four-combos`, and
`right-click`. That mode has one button table, so `buttons.get` reads it
without `preset`, and `buttons.presets`, `buttons.trigger`,
`buttons.setTrigger`, and `buttons.selectPreset` are unavailable there.

When a scan finds a ready mouse, send `buttons.repair` before reading its
settings, as the apps do. WorkShop's click presets and its Triple Fire stop all
key presses, and a mouse keeps them until its button record is saved again. The
request replaces them, restarts the mouse, and returns `changed: true` once it is
back. Scan again then, because the mouse has a new `connectionId`. The assignments
and the lighting stay the same. With `changed: false`, nothing was written: the
record has no such sequences, or OpenBlood
[cannot replace them](protocol/left-click-programming.md#records-that-hold-these-sequences).
After a device error, scan and read once more. Show the message of the repair also
if the mouse is gone, since it can say that the user has to reconnect it. The apps
skip the request when they read a mouse again after `device.apply` on the same
connection, because a restart would drop the edits made meanwhile.

Confirm the selected image and the factory settings reset before sending
a firmware request. The service selects only bundled catalog images and
uses the engine's image and hardware checks. Send model, mode and version
from the catalog rather than a file path. Show a pending state until the
reply and rescan after a mode change or recovery.

`calibration.get` reports `manual: false` for the sensor's default
calibration, WorkShop's Preset mode. Its `level` is then the manual level
that the firmware keeps for a return to manual mode; the sensor does not
use it meanwhile, so show the mode rather than the number. `calibration.set` selects a
manual level, and `calibration.setDefault` returns to the default. Both
save the custom CPI profile and can be sent in `device.apply`.

To measure a level, ask the user to put the mouse on the tracking surface
and send `calibration.measureStart`. While the user moves the mouse in a Z,
the sensor records the measurement. `calibration.measureFinish` returns
the measured `level` and ends the measurement; it reports a device error
when the mouse recorded nothing usable, for example when it was lifted.
`calibration.measureCancel` ends it without a result. The steps are
separate requests, so the service does not block during the movement and
other requests can run in between; send cancel when the user abandons the
measurement. A new start discards a measurement that another client left
running. The result is not saved: send it with `calibration.set`.

Custom firmware image import is a future addition.
