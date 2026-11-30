<p align="center">
  <img src=".github/images/icon.png" width="96" height="96" alt="OpenBlood"/>
</p>

# OpenBlood

OpenBlood configures A4Tech Bloody mice on macOS, Linux, and Windows
without Bloody WorkShop. It writes the settings into the mouse, so they
keep working on any computer, with or without OpenBlood.

- CPI presets, the startup preset, and custom or factory CPI profiles
- Report rate, Key Response, and sensor calibration, including measuring
  the calibration level on your surface
- Lighting effects, brightness, and your own colors and animations
- Button and wheel assignments, button profiles, and Left Click
  Programming
- Switching between Full Key and Left Click Programming, and recovering a
  mouse that is stuck in its bootloader

Each platform has a native app: SwiftUI on macOS, Qt Quick on Linux, and
WinUI 3 on Windows. The `bloody` command-line tool does the same from a
terminal.

![OpenBlood on macOS](.github/images/screenshot-macos.png)

OpenBlood is not affiliated with or endorsed by A4Tech. A4Tech, Bloody,
and Bloody WorkShop are trademarks of their owners.

## Supported mice

| Mouse | Status |
| --- | --- |
| Bloody A70 | Tested with every feature |
| Other wired mice that Bloody WorkShop 8 supports | Recognized, and their settings are read and written through the same records. Not yet tested on the mice themselves. Mode switching, recovery, and the lighting animations are available only for the A70. |

## Install

Download the files for your system from the
[latest release](https://github.com/tirlarim/open-blood/releases/latest).
Quit Bloody WorkShop before you use OpenBlood: while WorkShop runs, it
can rewrite the mouse's settings.

### macOS

OpenBlood needs macOS 27 or later on a Mac with Apple silicon.

1. Download [OpenBlood-macOS-app.dmg](https://github.com/tirlarim/open-blood/releases/latest/download/OpenBlood-macOS-app.dmg),
   open it, and drag OpenBlood to Applications.
2. Open OpenBlood. macOS reports that it cannot check the app for
   malicious software, because OpenBlood is not notarized by Apple.
   Click **Done**.
3. Open **System Settings → Privacy & Security**, scroll to
   **Security**, and click **Open Anyway** next to OpenBlood. Confirm
   with your password.
4. When OpenBlood asks for **Input Monitoring**, allow it in
   **System Settings → Privacy & Security → Input Monitoring**. macOS
   requires this permission for apps that talk to a mouse.

macOS remembers the choice. OpenBlood checks for updates once a day and
installs them itself; **OpenBlood → Check for Updates…** checks now.

For the command-line tool, download
[bloody-macOS-cli.zip](https://github.com/tirlarim/open-blood/releases/latest/download/bloody-macOS-cli.zip), extract `bloody`, and clear the download flag that makes macOS block it:

```sh
xattr -d com.apple.quarantine bloody
```

The terminal app that runs `bloody` needs Input Monitoring too.

### Windows

OpenBlood runs on Windows 10 version 1809 or later and Windows 11, on x64
and ARM64 PCs.

The app package is signed with OpenBlood's own certificate instead of one
bought from a certificate authority, so Windows asks you to trust it once:

1. Download [OpenBlood-Windows-app.appinstaller](https://github.com/tirlarim/open-blood/releases/latest/download/OpenBlood-Windows-app.appinstaller)
   and [OpenBlood-Windows-certificate.cer](https://github.com/tirlarim/open-blood/releases/latest/download/OpenBlood-Windows-certificate.cer).
2. Open the certificate and click **Install Certificate…**. Select
   **Local Machine**, then **Place all certificates in the following
   store**, and choose **Trusted People**. Finish the wizard.
3. Open the `.appinstaller` file and click **Install**. Windows downloads
   the app package for your PC.

Windows then checks for updates when OpenBlood starts and installs them.
The release also holds `OpenBlood-Windows-package.msixbundle`, which the
installer downloads; opened directly, it installs the app without updates.

For the command-line tool alone, download
[bloody-Windows-cli-x86-64.zip](https://github.com/tirlarim/open-blood/releases/latest/download/bloody-Windows-cli-x86-64.zip) or
[bloody-Windows-cli-arm64.zip](https://github.com/tirlarim/open-blood/releases/latest/download/bloody-Windows-cli-arm64.zip) and extract
`bloody.exe`.

### Linux

The packages are built for Ubuntu 26.04 and Fedora 44, on x86-64 and
ARM64, and install on later releases too. Download the package for your
system from the release, `OpenBlood-Ubuntu-x86-64.deb` for example, and
install it:

```sh
sudo apt install ./OpenBlood-Ubuntu-x86-64.deb   # Ubuntu
sudo dnf install ./OpenBlood-Fedora-x86-64.rpm   # Fedora
```

On ARM64, take the `arm64` package instead.

The package adds the OpenBlood repository, so later versions arrive with
the system's updates. On Fedora, the first update asks once to trust the
OpenBlood key.

The package installs the app, `bloody`, and a udev rule that lets your
user account open the mouse. If the app does not find the mouse right
after installation, unplug it and plug it in again.

For other distributions, [build OpenBlood from source](docs/building.md#linux)
and install the udev rule from `resources/packaging/linux`.

## Firmware

Switching between programming modes, installing the lighting animations,
and recovery write new firmware into the mouse. Each of them replaces the
saved settings with factory defaults. Keep the mouse connected until
OpenBlood reports that it is done. If the mouse is interrupted and stays
in its bootloader, OpenBlood can recover it; see
[A70 recovery](docs/a70-recovery.md).

The firmware images are A4Tech's and remain under A4Tech's copyright.
They are the images that Bloody WorkShop installs, and OpenBlood includes
them only to restore your own mouse. Before you use them, download
Bloody WorkShop from [bloody.com](https://www.bloody.com) and accept its
terms.

## Help

- **The mouse is not found.** On macOS, check Input Monitoring. On Linux,
  replug the mouse after installing the package. A mouse in a virtual
  machine must be passed through to it.
- **A setting changed by itself.** Bloody WorkShop can rewrite the
  settings while it runs. Quit it, or uninstall it if you no longer need it.
- **Something went wrong.** OpenBlood keeps logs that help to find the
  cause; see [Logs](docs/cli.md#logs) for their location. Please attach
  them to an [issue](https://github.com/tirlarim/open-blood/issues).

## Documentation

- [Features and their status](FEATURES.md)
- [Command-line reference](docs/cli.md)
- [A70 recovery](docs/a70-recovery.md)
- [Building from source](docs/building.md)
- [Service protocol](docs/service-protocol.md) for writing another client
- [HID protocol notes](docs/protocol/README.md)

## License

OpenBlood is source-available under the
[PolyForm Noncommercial License 1.0.0](LICENSE.md): you may use, change,
and share it for any noncommercial purpose. See [NOTICE](NOTICE) for the
required attribution. The firmware images in `resources/bin` are
A4Tech's, as described under [Firmware](#firmware). The third-party
libraries keep their own licenses; see
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
