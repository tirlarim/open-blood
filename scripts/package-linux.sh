#!/bin/sh
# Builds the engine and the Linux app for the /usr prefix and packages them as one
# open-blood package for the host distribution: .deb on Debian and Ubuntu, .rpm on Fedora.
# Build on the oldest release the package should support; it needs that glibc and Qt.
# scripts/package-linux-docker.sh runs this script in containers for every package.
#
# Usage: scripts/package-linux.sh [output-directory]
#
# Requires Qt 6.8 or later with its development files and dpkg-deb or rpmbuild. The
# engine build also needs VCPKG_ROOT and the LLVM toolchain of the engine presets.
# Optional environment:
#   OPEN_BLOOD_PACKAGE_FORMATS  CPack generators, "DEB", "RPM", or "DEB;RPM"; the host's
#                               format when unset
#   OPEN_BLOOD_MAINTAINER       "Name <email>"; the Git user when unset
#   OPEN_BLOOD_BUILD_DIR        build directory; cmake-build-package-linux when unset
#   OPEN_BLOOD_ENGINE_STAGE     engine files installed by an earlier run, used instead of
#                               building the engine; it links only glibc, libudev, and
#                               libsystemd, so one build serves several distributions
set -eu
umask 022

if [ "$#" -gt 1 ]; then
  printf 'Usage: %s [output-directory]\n' "$0" >&2
  exit 2
fi

repo=$(cd "$(dirname "$0")/.." && pwd)
build_root=${OPEN_BLOOD_BUILD_DIR:-"$repo/cmake-build-package-linux"}
output_dir=${1:-$build_root}
engine_stage=${OPEN_BLOOD_ENGINE_STAGE:-}
mkdir -p "$build_root"
build_root=$(cd "$build_root" && pwd)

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
for tool in cmake cpack git $tools; do
  if ! command -v "$tool" >/dev/null 2>&1; then
    printf '%s is required.\n' "$tool" >&2
    exit 1
  fi
done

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
# Installs a build tree for /usr into an empty directory.
stage() {
  rm -rf "$2"
  DESTDIR="$2" quiet cmake --install "$1" --strip
}

# The /usr prefix goes into the D-Bus activation file and the desktop entry at
# configure time.
cd "$repo"
if [ -z "$engine_stage" ]; then
  case $(uname -m) in
    x86_64) triplet=x64-linux-llvm ;;
    aarch64 | arm64) triplet=arm64-linux-llvm ;;
    *)
      printf 'No vcpkg triplet for %s.\n' "$(uname -m)" >&2
      exit 1
      ;;
  esac
  if [ -z "${VCPKG_ROOT:-}" ]; then
    printf 'Set VCPKG_ROOT to the vcpkg checkout.\n' >&2
    exit 1
  fi
  # Generic CPU code, so the package runs on any machine of the architecture. libc++
  # is linked statically, so the binaries need no run path into the LLVM installation.
  # vcpkg builds its host tools with the same LLVM toolchain, so no GCC is needed.
  # RelWithDebInfo gives the engine the DWARF that libbacktrace reads to put source
  # files and lines in the stack traces of its errors, as the dSYMs do on macOS.
  engine="$build_root/engine"
  quiet cmake --preset relwithdebinfo-native-linux-llvm -B "$engine" \
    -DCPU_MODE=none -DVCPKG_TARGET_TRIPLET="$triplet" -DVCPKG_HOST_TRIPLET="$triplet" \
    -DVCPKG_INSTALLED_DIR="$build_root/vcpkg_installed" \
    -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_SKIP_INSTALL_RPATH=ON -DBUILD_TESTING=OFF
  # The build output goes to stderr: stdout lists only the packages, which the Docker
  # script reads, so a failed build still shows its log there.
  "$repo/scripts/build.sh" "$engine" bloody >&2
  "$repo/scripts/build.sh" "$engine" open_blood_service >&2
  engine_stage="$build_root/engine-stage"
  rm -rf "$engine_stage"
  DESTDIR="$engine_stage" quiet cmake --install "$engine"
  objcopy=$(sed -n 's/^CMAKE_OBJCOPY:[A-Z]*=//p' "$engine/CMakeCache.txt")
  if [ ! -x "$objcopy" ]; then
    printf 'The engine build in %s names no objcopy.\n' "$engine" >&2
    exit 1
  fi
  # The command-line tool is often copied on its own, so it keeps its DWARF,
  # compressed. The service moves its DWARF to /usr/lib/debug, where libbacktrace and
  # gdb follow the debug link to it.
  quiet "$objcopy" --compress-debug-sections=zlib "$engine_stage/usr/bin/bloody"
  service=usr/libexec/open-blood/open-blood-service
  mkdir -p "$engine_stage/usr/lib/debug/${service%/*}"
  quiet "$objcopy" --only-keep-debug --compress-debug-sections=zlib \
    "$engine_stage/$service" "$engine_stage/usr/lib/debug/$service.debug"
  chmod 644 "$engine_stage/usr/lib/debug/$service.debug"
  quiet "$objcopy" --strip-all \
    --add-gnu-debuglink="$engine_stage/usr/lib/debug/$service.debug" "$engine_stage/$service"
fi
if [ ! -x "$engine_stage/usr/libexec/open-blood/open-blood-service" ]; then
  printf 'No engine files in %s.\n' "$engine_stage" >&2
  exit 1
fi

# A fresh cache keeps no options from earlier runs; the app is small to rebuild.
gui="$build_root/gui"
quiet cmake --fresh -S "$repo/src/interface/gui/linux" -B "$gui" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr -DBUILD_TESTING=OFF
"$repo/scripts/build.sh" "$gui" open_blood_gui >&2
stage "$gui" "$build_root/gui-stage"

root="$build_root/package-root"
rm -rf "$root"
mkdir -p "$root"
cp -R "$engine_stage/." "$build_root/gui-stage/." "$root/"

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

# RPM dates the package files by the changelog, so its entry carries the commit date.
epoch=$(git -C "$repo" log -1 --format=%ct)
commit=$(git -C "$repo" rev-parse --short HEAD)
cat >"$work/rpm-changelog" <<EOF
* $(LC_ALL=C date -u -d "@$epoch" '+%a %b %d %Y') $maintainer - $version-$release
- Build $release from commit $commit.
EOF

cat >"$work/CPackConfig.cmake" <<EOF
set(OPEN_BLOOD_PACKAGE_ROOT [[$root]])
set(OPEN_BLOOD_VERSION [[$version]])
set(OPEN_BLOOD_RELEASE [[$release]])
set(OPEN_BLOOD_QT_VERSION [[$qt_version]])
set(OPEN_BLOOD_MAINTAINER [[$maintainer]])
set(OPEN_BLOOD_RPM_CHANGELOG [[$work/rpm-changelog]])
include([[$repo/resources/packaging/linux/CPackConfig.cmake]])
EOF

mkdir -p "$output_dir"
export SOURCE_DATE_EPOCH="$epoch"
quiet cpack --config "$work/CPackConfig.cmake" -G "$formats" -B "$work/cpack"
for package in "$work"/cpack/*.deb "$work"/cpack/*.rpm; do
  [ -f "$package" ] || continue
  mv -f "$package" "$output_dir/"
  printf '%s\n' "$output_dir/${package##*/}"
done
