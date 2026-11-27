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
packaged run. Build and register the service of the engine build first:

```powershell
cmake --build cmake-build-debug-native-msvc --target open_blood_service
.\cmake-build-debug-native-msvc\open-blood-service.exe --register
cd src\interface\gui\windows
winapp run .
```

`--register` registers the service executable for the current user, so
Windows starts it when the app connects. `--unregister` removes it.

`OpenBlood.exe --snapshot <file> [seconds]` draws the window into a PNG
after a few seconds and quits. It does not depend on screen capture, which
loses windows in some virtual machines.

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

Recording a key reads the scan code, so the mouse sends the same physical
key whatever the keyboard layout. Keys that Windows intercepts are in
**Special keys**.

The button profiles that WorkShop calls M1–M7 are **Profile 1–7** in all
OpenBlood apps. The firmware's profile cycle is **Next profile**.
