<p align="center">
  <img src=".github/images/icon.png" width="128" height="128" alt="">
</p>

<h1 align="center">OpenBlood</h1>

<p align="center">Configure A4Tech Bloody mice on macOS, Linux, and Windows without Bloody WorkShop.</p>

<p align="center">
  <a href="https://github.com/tirlarim/open-blood/releases/latest"><strong>Download</strong></a> ·
  <a href="FEATURES.md">Features</a> ·
  <a href="docs/cli.md">Command line</a> ·
  <a href="docs/building.md">Build from source</a>
</p>

![OpenBlood on macOS](.github/images/screenshot-macos.png)

## Features

- Set CPI presets, report rate, Key Response, and sensor calibration.
- Choose lighting effects, brightness, and your own colors and animations.
- Assign buttons and the wheel, with button profiles and Left Click Programming.
- Keep the settings in the mouse, so they work on any computer.
- Use the native app for your system or the `bloody` command-line tool.

Tested on the Bloody A70. Other wired mice that Bloody WorkShop 8 supports
are recognized but not yet tested.

## Install

Quit Bloody WorkShop first: while it runs, it can overwrite the mouse's settings.

**macOS 27 or later, Apple silicon.** Open
[OpenBlood-macOS-app.dmg](https://github.com/tirlarim/open-blood/releases/latest/download/OpenBlood-macOS-app.dmg)
and drag OpenBlood to **Applications**. The app is not notarized, so allow it
once in **System Settings → Privacy & Security → Open Anyway**, then allow
**Input Monitoring** when asked.

**Windows 10 1809 or later, x64 or ARM64.** Install
[the certificate](https://github.com/tirlarim/open-blood/releases/latest/download/OpenBlood-Windows-certificate.cer)
into **Local Machine → Trusted People**, then open
[OpenBlood-Windows-app.appinstaller](https://github.com/tirlarim/open-blood/releases/latest/download/OpenBlood-Windows-app.appinstaller).

**Ubuntu 26.04 or Fedora 44 and later, x86-64 or ARM64.** Install the package
from the release, then replug the mouse:

```sh
sudo apt install ./OpenBlood-Ubuntu-x86-64.deb
sudo dnf install ./OpenBlood-Fedora-x86-64.rpm
```

The apps update themselves. If something goes wrong, open an
[issue](https://github.com/tirlarim/open-blood/issues) with the
[logs](docs/cli.md#logs).

Switching programming modes, installing animations, and recovery reflash the
mouse and reset its settings. If a reflash is interrupted, see
[A70 recovery](docs/a70-recovery.md).

## License

[PolyForm Noncommercial License 1.0.0](LICENSE.md) · [Copyright notice](NOTICE) · [Third-party licenses](THIRD_PARTY_NOTICES.md)

The firmware images in `resources/bin` are A4Tech's, included only to restore
your own mouse; accept Bloody WorkShop's terms at [bloody.com](https://www.bloody.com)
before using them. OpenBlood is not affiliated with A4Tech. A4Tech, Bloody,
and Bloody WorkShop are trademarks of their owners.
