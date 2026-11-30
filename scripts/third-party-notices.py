#!/usr/bin/env python3
"""Writes THIRD_PARTY_NOTICES.md from the license files that vcpkg installs.

Usage: scripts/third-party-notices.py <vcpkg-installed-triplet-dir> [output]

Run it after a dependency changes, with the installed directory of any
triplet, for example vcpkg_installed/llvm/arm64-osx-llvm.
"""
import json
import sys
from pathlib import Path

# The vcpkg ports whose code the released programs contain. GoogleTest only
# builds the tests.
PORTS = {
    "abseil": "Abseil",
    "boost-stacktrace": "Boost (Stacktrace and the headers it uses)",
    "cli11": "CLI11",
    "fmt": "{fmt}",
    "hidapi": "HIDAPI",
    "libbacktrace": "libbacktrace",
    "mbedtls": "Mbed TLS",
    "nlohmann-json": "JSON for Modern C++",
    "spdlog": "spdlog",
    "stduuid": "stduuid",
}

# Mbed TLS is dual licensed; OpenBlood uses it under Apache-2.0, whose text
# the Abseil section already holds.
CHOSEN = {
    "mbedtls": "Copyright The Mbed TLS Contributors.\n\n"
    "Mbed TLS is available under Apache-2.0 OR GPL-2.0-or-later. OpenBlood "
    "uses it under the Apache License 2.0; its text is in the Abseil section.",
}

# Libraries that the build downloads outside vcpkg, with their license files in
# resources/licenses. Keep the version in step with the build.
BUNDLED = {
    "Sparkle.txt": "Sparkle 2.10.1 (macOS app updates)",
}

PLATFORM = """\
## Platform components

These are not part of the OpenBlood source and are covered by their own terms:

- **Qt 6** on Linux, under the GNU LGPL 3.0. The Linux packages use the Qt
  libraries of the distribution and link them dynamically.
- **Windows App SDK** and the **.NET runtime** in the Windows package, under
  the Microsoft Software License Terms of the Windows App SDK and the MIT
  license of .NET.
- **libudev** and **libsystemd** on Linux, under the GNU LGPL 2.1 or later,
  from the system.
"""


def version(share: Path, port: str) -> str:
    spdx = share / port / "vcpkg.spdx.json"
    if not spdx.exists():
        return ""
    for package in json.loads(spdx.read_text()).get("packages", []):
        if package.get("name") == port and package.get("versionInfo"):
            return package["versionInfo"].split("#")[0]
    return ""


def main() -> None:
    if len(sys.argv) not in (2, 3):
        sys.exit(__doc__)
    share = Path(sys.argv[1]) / "share"
    output = Path(sys.argv[2] if len(sys.argv) == 3 else "THIRD_PARTY_NOTICES.md")
    parts = [
        "# Third-party notices\n\n"
        "OpenBlood's programs include the following libraries. Each section "
        "gives the library's copyright notice and license.\n"
    ]
    for port, name in PORTS.items():
        text = CHOSEN.get(port) or (share / port / "copyright").read_text().strip()
        number = version(share, port)
        title = f"{name} {number}".strip()
        parts.append(f"## {title}\n\n```text\n{text}\n```\n")
    licenses = Path(__file__).resolve().parent.parent / "resources" / "licenses"
    for file, title in BUNDLED.items():
        text = (licenses / file).read_text().strip()
        parts.append(f"## {title}\n\n```text\n{text}\n```\n")
    parts.append(PLATFORM)
    output.write_text("\n".join(parts))


if __name__ == "__main__":
    main()
