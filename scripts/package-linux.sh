#!/bin/sh
# Builds the engine and the Linux app for the /usr prefix and packages them as one
# open-blood package for the host distribution: .deb on Debian and Ubuntu, .rpm on Fedora.
# Build on the oldest release the package should support; it needs that glibc and Qt.
#
# Usage: scripts/package-linux.sh [output-directory]
#
# Requires VCPKG_ROOT, the LLVM toolchain of the engine presets, Qt 6.8 or later with
# its development files, and dpkg-deb or rpmbuild.
# Optional environment:
#   OPEN_BLOOD_PACKAGE_FORMATS  CPack generators, "DEB", "RPM", or "DEB;RPM"; the host's
#                               format when unset
#   OPEN_BLOOD_MAINTAINER       "Name <email>"; the Git user when unset
set -eu

if [ "$#" -gt 1 ]; then
  printf 'Usage: %s [output-directory]\n' "$0" >&2
  exit 2
fi

repo=$(cd "$(dirname "$0")/.." && pwd)
build_root="$repo/cmake-build-package-linux"
engine="$build_root/engine"
gui="$build_root/gui"
output_dir=${1:-$build_root}

case $(uname -m) in
  x86_64) triplet=x64-linux-llvm ;;
  aarch64 | arm64) triplet=arm64-linux-llvm ;;
  *)
    printf 'No vcpkg triplet for %s.\n' "$(uname -m)" >&2
    exit 1
    ;;
esac

formats=${OPEN_BLOOD_PACKAGE_FORMATS:-}
if [ -z "$formats" ]; then
  if [ -f /etc/debian_version ]; then
    formats=DEB
  elif [ -f /etc/fedora-release ] || [ -f /etc/redhat-release ]; then
    formats=RPM
  else
    printf 'Set OPEN_BLOOD_PACKAGE_FORMATS to DEB or RPM for this distribution.\n' >&2
    exit 1
  fi
fi
case ";$formats;" in *";DEB;"*) tools=dpkg-deb ;; *) tools= ;; esac
case ";$formats;" in *";RPM;"*) tools="$tools rpmbuild" ;; esac
for tool in cmake cpack $tools; do
  if ! command -v "$tool" >/dev/null 2>&1; then
    printf '%s is required.\n' "$tool" >&2
    exit 1
  fi
done
if [ -z "${VCPKG_ROOT:-}" ]; then
  printf 'Set VCPKG_ROOT to the vcpkg checkout.\n' >&2
  exit 1
fi

maintainer=${OPEN_BLOOD_MAINTAINER:-}
if [ -z "$maintainer" ]; then
  name=$(git -C "$repo" config user.name || true)
  email=$(git -C "$repo" config user.email || true)
  if [ -z "$name" ] || [ -z "$email" ]; then
    printf 'Set OPEN_BLOOD_MAINTAINER to "Name <email>".\n' >&2
    exit 1
  fi
  maintainer="$name <$email>"
fi

work=$(mktemp -d "${TMPDIR:-/tmp}/open-blood-package.XXXXXX")
trap 'rm -rf "$work"' EXIT INT TERM
# Runs a step quietly and shows the end of its output when it fails.
quiet() {
  "$@" >"$work/step.log" 2>&1 || {
    status=$?
    tail -n 30 "$work/step.log" >&2
    exit "$status"
  }
}

# Generic CPU code, so the package runs on any machine of the architecture. The /usr
# prefix goes into the D-Bus activation file and the desktop entry at configure time.
cd "$repo"
quiet cmake --preset release-native-linux-llvm -B "$engine" \
  -DCPU_MODE=none -DVCPKG_TARGET_TRIPLET="$triplet" \
  -DCMAKE_INSTALL_PREFIX=/usr -DBUILD_TESTING=OFF
"$repo/scripts/build.sh" "$engine" bloody
"$repo/scripts/build.sh" "$engine" open_blood_service
quiet cmake -S "$repo/src/interface/gui/linux" -B "$gui" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr -DBUILD_TESTING=OFF
"$repo/scripts/build.sh" "$gui" open_blood_gui

cache_value() {
  sed -n "s/^$1:[A-Z]*=//p" "$gui/CMakeCache.txt"
}
version=$(cache_value CMAKE_PROJECT_VERSION)
qt_version=$(cache_value OPEN_BLOOD_QT_VERSION)
if [ -z "$version" ] || [ -z "$qt_version" ]; then
  printf 'The app build in %s reports no version.\n' "$gui" >&2
  exit 1
fi
# The build number counts the commits reachable from HEAD, as in the macOS app.
release=1
if [ "$(git -C "$repo" rev-parse --is-shallow-repository 2>/dev/null)" = false ]; then
  release=$(git -C "$repo" rev-list --count HEAD)
fi

cat >"$work/CPackConfig.cmake" <<EOF
set(OPEN_BLOOD_ENGINE_BUILD_DIR [[$engine]])
set(OPEN_BLOOD_GUI_BUILD_DIR [[$gui]])
set(OPEN_BLOOD_VERSION [[$version]])
set(OPEN_BLOOD_RELEASE [[$release]])
set(OPEN_BLOOD_QT_VERSION [[$qt_version]])
set(OPEN_BLOOD_MAINTAINER [[$maintainer]])
include([[$repo/resources/packaging/linux/CPackConfig.cmake]])
EOF

mkdir -p "$output_dir"
quiet cpack --config "$work/CPackConfig.cmake" -G "$formats" -B "$work/cpack"
for package in "$work"/cpack/*.deb "$work"/cpack/*.rpm; do
  [ -f "$package" ] || continue
  mv -f "$package" "$output_dir/"
  printf '%s\n' "$output_dir/${package##*/}"
done
