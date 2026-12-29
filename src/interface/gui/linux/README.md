# Linux GUI

OpenBlood for Linux is a Qt Quick app. It talks to the engine through the
[D-Bus service](../../../platform/linux/dbus/README.md) with the
[service protocol](../../../../docs/service-protocol.md), the same JSON
requests that the macOS app sends over XPC. The look follows the macOS app:
a black window, dark panels, and the Bloody red.

The app is a CMake project of its own. It builds against the system Qt and
C++ library, while the engine uses libc++ and C++ modules, so the two
cannot share a process anyway.

## Build and run

The app needs Qt 6.4 or later: Ubuntu 24.04 provides 6.4 and Ubuntu 26.04
provides 6.10. Keep the code and the QML working with 6.4, because the .deb
is built with it. Build the service with the main project
first and register it with the session bus as described in its
[README](../../../platform/linux/dbus/README.md).

```sh
sudo apt install qt6-base-dev qt6-declarative-dev qt6-svg-dev libgl-dev \
  qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-layouts \
  qml6-module-qtquick-shapes qml6-module-qtquick-templates qml6-module-qtquick-window
cmake -S src/interface/gui/linux -B cmake-build-gui-linux -G Ninja
cmake --build cmake-build-gui-linux
ctest --test-dir cmake-build-gui-linux
./cmake-build-gui-linux/open-blood
```

`cmake --install` adds `open-blood`, its desktop entry, and the app icon.
QML compiles to byte code only, without the generated C++ that calls
private Qt API, so a packaged app keeps working when the distribution
updates Qt. [Linux packages](../../../../docs/building.md#linux-packages) describes
the .deb and .rpm.

`--screenshot FILE` saves the window after a few seconds and quits. With
`-platform offscreen` it works without a display, for example over SSH.
`--window-size 760x800` opens the window at another size, for example to
check the one-column layout.

`--render <screens.json> <directory>` draws every screen of a sample file
into PNGs from the sample service replies, so neither the service nor a
mouse is needed. The page fills the image without the title bar, and
dialogs open over it. For 2x images without a display:

```sh
QT_SCALE_FACTOR=2 ./cmake-build-gui-linux/open-blood -platform offscreen \
  --render resources/screens/a70.json /tmp/openblood-linux
```

## Using the app

The app reads the mouse when it starts and rescans every two seconds while
no usable mouse is connected. If the mouse needs the udev rule, **Install
Access Rule** adds it through `pkexec`, which asks for an administrator
password, and replays the device events so that no replug is needed.

Edits stay in a draft until **Apply changes** (Ctrl+S) sends them in one
`device.apply` batch, in the same order as the macOS app. You can keep
editing during the write. Refresh (Ctrl+R) and the other commands are in
the menu at the top right. Closing the window during a write waits for it
to finish.

To assign a key, open a button, choose **Keyboard**, click the field, and
press the key with any of Ctrl, Alt, Shift, and Super held, or press a
modifier alone to assign it. The **Modifiers** toggles add or remove them
afterwards, for combinations that the desktop would handle itself. Keys
that the desktop intercepts, such as Print Screen or Super, are in
**Special keys**. Key names follow the US layout.

**Calibration** chooses between **Sensor default** and **Manual**. The
sensor default (WorkShop's Preset mode) is the sensor's built-in
calibration and has no level, so the level slider appears only for Manual.
WorkShop shows 16 for the default instead, which is not a level the sensor
uses. In Manual, **Auto Calibrate** measures the level: hold the left button on
the measurement area, move the mouse in a Z across the surface, and
release. The measured level goes into the draft.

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

With the `smooth-palette` firmware patch, the Effect menu lists the
animation presets and **Custom Animation** in place of Breathing, and
**Edit…** opens graphs of red, green, and blue over time. Without the
patch, **Install…** in the Lighting card installs it, and the mode switch
keeps it with **Lighting animations**. See
[Set lighting](../../../../docs/cli.md#set-lighting) for the animation commands.

Firmware with the `wheel-color` patch, which the app installs when the
image offers it, adds a **Wheel** row: one color in Full Key Programming
and one per click mode of 1, N, and 3 in Left Click Programming. A color
opens a picker with a red × green square, since the wheel has no blue. A
drag updates only the picker and reaches the draft when it ends. See
[Choose the scroll wheel colors](../../../../docs/cli.md#choose-the-scroll-wheel-colors).

In a virtual machine with USB passthrough, a 2000 Hz reporting rate can
make the mouse ignore slow movement.

## Code

| File | Role |
| --- | --- |
| `ServiceClient` | Blocking D-Bus call of `Request`, run on the thread pool |
| `DeviceController` | Screens, one operation at a time, apply and firmware flows |
| `DeviceSettings` | Read settings, the draft, and the `device.apply` commands |
| `ButtonCatalog`, `Catalog` | Button actions, inputs, and keys, also for QML |
| `LightingAnimation` | Smooth-palette animations and their channel values over time |
| `LightingEditor` | The editor's animation and `LightingGraph`, which paints and drags the curves |
| `AccessRule` | Installs the udev rule with `pkexec` |
| `qml/` | The window, panels, and dialogs; `WheelColorRow` and `WheelColorPicker` choose the wheel colors |

The tests in `tests/` check the draft and the command batches without a
mouse or a bus.
