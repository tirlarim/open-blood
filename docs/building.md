# Building OpenBlood

The project is written as C++26 named modules with `import std`. It uses
the shared CLion CMake presets for modules, Homebrew LLVM, Ninja, CMake 4.4
or later, and vcpkg. Apple Clang lacks the dependency scanner that CMake
needs for modules, so its presets are hidden. Set `VCPKG_ROOT` to your
vcpkg installation. The TLR libraries and the CMake helpers are copied
into [external](../external/README.md), so the build needs no access to
other repositories.

```sh
brew install cmake ninja llvm
cmake --preset debug-native-llvm
./scripts/build.sh cmake-build-debug-native-llvm
ctest --test-dir cmake-build-debug-native-llvm --output-on-failure
```

In CLion, load the project with the bundled CMake 4.4. CLion 2026.3 fails
to read the CMake 4.5 project model with `CMake File API: Index: 0`; see
[CLion and CMake 4.5](compiler-notes/clion.md).

The `ob` module holds the engine and the `ob.cli` module holds the
command-line interface. Each `.ixx` partition sits next to its `.cpp`
implementation under `src/`, and CMake picks up new files there without
listing them. The engine handles the JSON
[service protocol](service-protocol.md) for GUI clients, and the XPC
service's Objective-C++ code reaches it through the plain C++ header
[`Requests.hpp`](../src/platform/macos/xpc/Requests.hpp).
The executables link the libc++ of the selected Homebrew LLVM keg
statically and export no symbols, so Apple's libc++ in the same process
stays separate. Homebrew builds that libc++ for the current macOS, so the
app requires macOS 27. Linker warnings are hidden; configure with
`-DVERBOSE_LINKAGE_WARNINGS=ON` to show them.

The build script keeps Ninja output in a log. On failure it shows the
last 30 lines and the path to the full log. Pass a CMake target as the
second argument to build only that target.

`bloody` is a single self-contained executable. CMake compiles
`resources/devices.json`, `resources/firmware.json`,
`resources/buttons.json`, and the recovery images that the firmware
catalog references into the engine, so the CLI
can be copied anywhere without other files. The XPC service in the app
uses the same embedded resources. Rebuild after editing the catalogs.
See Adding a model for the catalog
format.

GoogleTest comes from vcpkg. CTest discovers the GoogleTest cases when
`BUILD_TESTING` is enabled. The status smoke test also works with no mouse attached.

## macOS disk image

```sh
brew install create-dmg librsvg
cmake --preset relwithdebinfo-arm64-llvm
./scripts/build.sh cmake-build-relwithdebinfo-arm64-llvm open_blood_dmg
```

This builds `OpenBlood-VERSION-BUILD-macos-arm64.dmg` in the build
directory. See [Disk image](../src/interface/gui/macos/README.md#disk-image)
for signing and notarization.

The app checks for updates with [Sparkle](https://sparkle-project.org),
which the build downloads. It reads `appcast.xml` from the Update feeds
release (see [Update feeds](#update-feeds)), which names the disk image of
the latest release:

```sh
./scripts/make-appcast.sh OpenBlood-macOS-app.dmg v1.1.0
```

Pass the disk image under its published name. The appcast is signed with
the Ed25519 key in the release machine's keychain, account `open-blood`;
its public half is
[SparklePublicKey.txt](../src/interface/gui/macos/SparklePublicKey.txt).
Sparkle compares the build number, so a release must come from a later
commit than the one before it. `OPEN_BLOOD_UPDATE_FEED` in CMake and
`OPEN_BLOOD_DOWNLOAD_URL` for the script point both at a local server to
test an update.

## Linux

The Linux presets use LLVM from apt.llvm.org, libc++, and mold. Add the
`llvm-toolchain-noble-23` repository on Ubuntu 24.04 or
`llvm-toolchain-resolute-23` on Ubuntu 26.04, install CMake 4.4 or later
from Kitware, and run:

```sh
sudo apt install clang-23 clang-tools-23 lld-23 llvm-23 libc++-23-dev libc++abi-23-dev \
  mold ninja-build git curl zip unzip tar pkg-config libudev-dev
export VCPKG_FORCE_SYSTEM_BINARIES=1   # required by vcpkg on ARM64
cmake --preset debug-native-linux-llvm
./scripts/build.sh cmake-build-debug-native-linux-llvm
sudo install -m 0644 resources/packaging/linux/70-open-blood.rules /etc/udev/rules.d/
sudo udevadm control --reload
```

Replug the mouse after installing the rule.

## Linux packages

```sh
./scripts/package-linux-docker.sh
```

This builds four packages in Docker, for ARM64 and x86-64:
`open-blood_VERSION-BUILD_ARCH.deb` on Ubuntu 24.04 and
`open-blood-VERSION-BUILD.fc44.ARCH.rpm` on Fedora 44. Each package installs
`bloody`, the [Linux app](../src/interface/gui/linux/README.md), the D-Bus
service, and the udev rule, and applies the rule to a connected mouse.
On Apple silicon, select the Apple Virtualization framework in Docker Desktop
and turn on Rosetta for the x86-64 builds, and give it about 30 GB of disk.

The engine uses generic CPU code and links only glibc 2.38, libudev, and
libsystemd, so each architecture builds it once on Ubuntu and both packages
use it. The app is built against the Qt of each distribution, 6.4 or later,
so a package installs on that release and later ones. The .deb is built on
the oldest supported Ubuntu, and one package serves all later releases and
the distributions based on them, such as Linux Mint 22.

The engine is built as RelWithDebInfo, so the stack traces of its errors
show source files and lines. `bloody` keeps its DWARF, compressed, and
works on its own when it is copied out of the package. The D-Bus service
is stripped, and its DWARF goes to
`/usr/lib/debug/usr/libexec/open-blood/open-blood-service.debug`, which
libbacktrace and gdb find through the debug link. The app is a stripped
Release build.

`scripts/package-linux.sh` builds the package for the machine it runs on;
the Docker script runs it in the containers.

### Updates

Each package adds the OpenBlood repository of its distribution, so apt and
dnf install new versions with the system's updates. The repositories are
signed with the key in
[open-blood.asc](../resources/packaging/linux/open-blood.asc), which the
package also installs, and hosted in the GitHub releases. The metadata of
both lives in the [Update feeds](#update-feeds) release and names the
packages of the latest release. apt reads it as a flat repository
([open-blood.sources](../resources/packaging/linux/open-blood.sources)),
dnf as `repodata/repomd.xml`
([open-blood.repo](../resources/packaging/linux/open-blood.repo)).

Build the packages with the private key so the .rpm files are signed,
rename them to their published names, and write the metadata:

```sh
export OPEN_BLOOD_SIGNING_KEY=open-blood-packages-private.asc
./scripts/package-linux-docker.sh
./scripts/make-linux-repos.sh v1.1.0 <directory-with-the-renamed-packages>
```

Upload the files in `repodata/` to the Update feeds release. `OPEN_BLOOD_RELEASE_URL`
points the repositories of the packages at a local server to test an
update.

## Windows

The Windows presets use MSVC from Visual Studio 2022 17.6 or later with
Ninja, CMake 4.4 or later, and vcpkg. Run CMake from a Developer
PowerShell, which provides `cl.exe` and the Windows SDK. CLion and Visual
Studio set up that environment when they open the CMake project.

```powershell
winget install Kitware.CMake Ninja-build.Ninja Git.Git
cmake --preset debug-native-msvc
cmake --build cmake-build-debug-native-msvc
ctest --test-dir cmake-build-debug-native-msvc --output-on-failure
```

Native presets build for the developer environment's target architecture,
ARM64 or x64. `bloody.exe` links the static CRT and needs no Visual C++
redistributable. Windows lets HID clients open the mouse's vendor
collection without extra permissions.

## Windows packages

```powershell
.\scripts\package-windows.ps1 -Certificate OpenBlood.pfx -CertificatePassword <password>
```

This builds the engine for x64 and ARM64 with generic CPU code, the
other architecture with the cross compiler of Visual Studio, and writes
the GitHub release files to `cmake-build-package-windows`:

| File | Published as | Contents |
| --- | --- | --- |
| `OpenBlood_VERSION.msixbundle` | `OpenBlood-Windows-package.msixbundle` | The [Windows app](../src/interface/gui/windows/README.md) and the COM service for both architectures, with the Windows App SDK and .NET runtimes |
| `OpenBlood_VERSION.appinstaller` | `OpenBlood-Windows-app.appinstaller` | The App Installer file that installs the bundle and keeps it updated |
| `OpenBlood-Windows-certificate.cer` | the same | The public certificate that signed the bundle |
| `bloody_VERSION_ARCH.zip` | `bloody-Windows-cli-x86-64.zip`, `bloody-Windows-cli-arm64.zip` | `bloody.exe` for one architecture |

The package declares the [COM service](../src/platform/windows/com/README.md),
so installing it registers the service and removing it unregisters the
service. VERSION is the app's version from the repository's `VERSION`
file followed by the commit count, so each release installs over the
previous one.

GitHub releases are signed with a self-signed certificate; the project
does not buy a trusted one or publish through the Microsoft Store. Sign
every release with the same certificate, so users trust it only once, and
keep the `.pfx` and its password out of the repository. The certificate's
Publisher must match `CN=tirlarim` in the
[manifest](../src/interface/gui/windows/Package.appxmanifest). The release
certificate was created with:

```powershell
winapp cert generate --publisher "CN=tirlarim" --output OpenBlood.pfx --password <password> --valid-days 1825
```

Windows installs a package with a self-signed signature only after the
user trusts its certificate once, from an administrator PowerShell:

```powershell
Import-Certificate -FilePath OpenBlood-Windows-certificate.cer -CertStoreLocation Cert:\LocalMachine\TrustedPeople
Add-AppxPackage OpenBlood_VERSION.msixbundle
```

After that, opening the bundle installs or updates the app. Windows picks
the package for its architecture.

Installed from the App Installer file instead, the app stays updated:
Windows checks the file's copy in the [Update feeds](#update-feeds)
release when the app starts, at most once a day, and in the background,
and offers the newer bundle. The file names the published bundle, so
publish both under the names above; `-ReleaseUrl` points both at a local
server to test an update.

## Release files

Each GitHub release of a version holds only the files people download,
named `<name>-<system>-<app|cli>[-<architecture>]`, with `x86-64` and
`arm64` as the architectures:

| File | Contents |
| --- | --- |
| `OpenBlood-macOS-app.dmg` | The macOS app |
| `bloody-macOS-cli.zip` | `bloody` for macOS |
| `OpenBlood-Windows-app.appinstaller` | Installs the Windows app and keeps it updated |
| `OpenBlood-Windows-package.msixbundle` | The Windows app package that the installer downloads |
| `OpenBlood-Windows-certificate.cer` | The certificate users trust once |
| `bloody-Windows-cli-x86-64.zip`, `bloody-Windows-cli-arm64.zip` | `bloody.exe` |
| `OpenBlood-Ubuntu-x86-64.deb`, `OpenBlood-Ubuntu-arm64.deb` | The Ubuntu package with the app and `bloody` |
| `OpenBlood-Fedora-x86-64.rpm`, `OpenBlood-Fedora-arm64.rpm` | The Fedora package with the app and `bloody` |

The README links them through `releases/latest/download/<name>`, so the
names stay the same from release to release.

### Update feeds

The apps and packages look for updates in one more release, titled
Update feeds and tagged `repodata`; dnf requires that name in the
repository address. Mark it as a pre-release so that it never becomes the
latest release. Each release replaces its files, which name the files of
the new version:

| File | Read by | Written by |
| --- | --- | --- |
| `appcast.xml` | Sparkle in the macOS app | `scripts/make-appcast.sh` |
| `OpenBlood-Windows-app.appinstaller` | Windows App Installer | `scripts/package-windows.ps1`, the same file as in the version release |
| `InRelease`, `Packages` | apt | `scripts/make-linux-repos.sh` |
| `repomd.xml`, `repomd.xml.asc`, `primary.xml.zst`, `filelists.xml.zst`, `other.xml.zst` | dnf | `scripts/make-linux-repos.sh` |

## Architecture

The `open_blood_core` target handles HID reports through HIDAPI and
contains the device protocol and codecs. The macOS engine target,
`open_blood_engine`, uses IOKit and Core Foundation for USB discovery and
reconnect tracking. The public status API returns C++ values. The CLI
uses CLI11 for command parsing and calls `DeviceStatus::printStatus()`
for console output. The targets use the shared headers template PCH and
fixed-width types. Device errors carry their captured stack and the entry
point reports them through the shared logger.

The [device catalog](../resources/devices.json) describes the wired mice by firmware family.
HID protocol constants live in [`Config.ixx`](../src/core/device/Config.ixx).
Core Foundation and IOKit ownership utilities live in
[`src/platform/macos/`](../src/platform/macos).

The CLI links the engine in-process. The macOS and Linux apps call the same
device operations through their XPC and D-Bus services.

## Build the macOS app

```sh
./scripts/build.sh cmake-build-debug-native-llvm open_blood_app
open cmake-build-debug-native-llvm/OpenBlood.app
```

The target builds and signs the SwiftUI app and embeds
`OpenBloodCore.xpc`. Grant OpenBlood Input Monitoring on first launch
to allow access to the mouse. See the
[macOS app notes](../src/interface/gui/macos/README.md).

## Connect another macOS UI

Build the `open_blood_xpc` target and embed `OpenBloodCore.xpc` in the
app's `Contents/XPCServices/` directory. Open an `NSXPCConnection` to
`com.tirlarim.openblood.core` and use the `OpenBloodXPC` protocol to
send versioned JSON requests. The service uses the same device operations
as the CLI. See the [client example](../src/platform/macos/xpc/README.md) and the
[method reference](service-protocol.md).

## Build the Linux app

The Qt Quick app in [`src/interface/gui/linux`](../src/interface/gui/linux/README.md)
is a separate CMake project that uses the system Qt. Register
`open-blood-service` first, then:

```sh
cmake -S src/interface/gui/linux -B cmake-build-gui-linux -G Ninja
cmake --build cmake-build-gui-linux
./cmake-build-gui-linux/open-blood
```

## Connect a Linux UI

The Linux build also produces `open-blood-service`, which carries the
same JSON protocol on the session bus as `com.tirlarim.OpenBlood`. The
bus starts it on demand. See the
[D-Bus service notes](../src/platform/linux/dbus/README.md) for registering
a development build and calling it.
