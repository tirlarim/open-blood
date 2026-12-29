# Windows app

A WinUI 3 app in C# that follows the macOS and Linux one-page design with
Fluent cards and controls, the Bloody red accent, and neutral dark
surfaces. It talks the [service protocol](../../../../docs/service-protocol.md)
to the [COM service](../../../platform/windows/com/README.md), which runs
the engine in its own process, as XPC does on macOS and D-Bus on Linux.

The app is a .NET project of its own and is not part of the CMake build.

## Build and run

The app needs the .NET 10 SDK and the WinApp CLI (`winget install
Microsoft.winappcli --source winget`), and Windows Developer Mode for a
packaged run. Build the service of the engine first:

```powershell
cmake --build cmake-build-debug-native-msvc --target open_blood_service
cd src\interface\gui\windows
winapp run .
```

The [manifest](Package.appxmanifest) declares `open-blood-service.exe` as
the package's COM server, so Windows starts the service that the package
carries. A development build carries the service of
`cmake-build-debug-native-msvc`. The release packages carry the engine
builds of [package-windows.ps1](../../../../scripts/package-windows.ps1);
see [Windows packages](../../../../docs/building.md#windows-packages). Remove an
installed package before a development run, since both use the same
package identity.

`OpenBlood.exe --snapshot <file> [seconds]` draws the window into a PNG
after a few seconds and quits. It does not depend on screen capture, which
shows black windows in some virtual machines.

`OpenBlood.exe --render <screens.json> <directory>` draws every screen of a
sample file into PNGs at the display scale and quits. The sample service
replies in [`resources/screens`](../../../../resources/screens/a70.json)
stand in for the service, so no mouse is needed. The images show the
content below the title bar, with dialogs open over it. A screen's
`windowsHeight` overrides its `height`, since Windows controls are taller.
Run it in the desktop session, like `--snapshot`.

## Structure

| File | Role |
| --- | --- |
| `Service/ServiceClient.cs` | Starts the COM service and sends requests through generated COM interop |
| `Model/DeviceController.cs` | Screens, refresh, apply, firmware, and calibration, ported from the Linux app |
| `Model/DeviceSettings.cs` | The draft and the `device.apply` commands, the same batches as macOS and Linux |
| `Model/ButtonCatalog.cs` | Button actions and categories |
| `Model/KeyCodes.cs` | Windows scan codes and HID keyboard usages |
| `Views/SettingsView.xaml` | The connected mouse |
| `Views/StatusView.cs` | Loading, no mouse, errors, and the bootloader |
| `Views/Sheet.cs` | Sheets with the confirmation on the right, and the firmware and About sheets |
| `Views/AssignmentSheet.cs` | Button assignment with key recording |
| `Views/CalibrationSheet.cs` | Automatic calibration |
| `Model/LightingAnimation.cs` | Smooth-palette animations and their channel values over time |
| `Views/LightingEditorSheet.cs` | The lighting animation editor |
| `Views/LightingGraph.cs` | Channel graphs, the panel's curves, and the mixed color strip, drawn with shapes |
| `Views/WheelColorRow.cs` | The scroll wheel colors and their red × green picker |

Recording a key reads the scan code, so the mouse sends the same physical
key whatever the keyboard layout. Ctrl, Alt, Shift, and Windows held with
the key are recorded with it, and the **Modifiers** toggles add or remove
them afterwards. Keys that Windows intercepts are in **Special keys**.

WorkShop saves click series and a Triple Fire that
[stop keyboard assignments](../../../../docs/protocol/left-click-programming.md#records-that-hold-these-sequences).
When the app opens a mouse that still holds them, the service replaces them and
restarts the mouse, which takes a few seconds. The assignments and the lighting
stay the same. Keep the mouse connected meanwhile, and quit Bloody WorkShop,
which would write its own sequences again.

The button profiles that WorkShop calls M1–M7 are **Profile 1–7** in all
OpenBlood apps. The firmware's profile cycle is **Next profile**.
