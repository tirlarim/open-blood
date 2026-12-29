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

Tested on the Bloody A70. The other wired mice that Bloody WorkShop 8 supports
were checked only by running their firmware in an emulator. Mice with the
S90Pro, S93Pro, S95Pro, or P91Pro firmware need Bloody WorkShop once before
OpenBlood can change their buttons.

The first change to a button, Key Response, or the lighting effect on a mouse
with factory settings also brings Bloody WorkShop's default settings, as in
Bloody WorkShop itself. Buttons `1`, `N`, and `3` can then do something else than
before. In Left Click Programming, they select the click mode.

## Install

Download the file for your system from the
[latest release](https://github.com/tirlarim/open-blood/releases/latest) and
quit Bloody WorkShop: while it runs, it can overwrite the mouse's settings.

- **macOS 27+, Apple silicon.** The app is not notarized: allow it once in
  **System Settings → Privacy & Security → Open Anyway**, then allow
  **Input Monitoring** when asked.
- **Windows 10 1809+, x64 or ARM64.** Before opening
  [the installer](https://github.com/tirlarim/open-blood/releases/latest/download/OpenBlood-Windows-app.appinstaller),
  add [the certificate](https://github.com/tirlarim/open-blood/releases/latest/download/OpenBlood-Windows-certificate.cer)
  to **Local Machine → Trusted People**.
- **Ubuntu 24.04+, Linux Mint 22+, or Fedora 44+, x86-64 or ARM64.** After
  installing the package, replug the mouse.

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
