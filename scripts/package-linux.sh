#!/bin/sh
# Builds the engine and the Linux app for the /usr prefix and packages them as one
# open-blood package for the host distribution: .deb on Debian and Ubuntu, .rpm on Fedora.
# Build on the oldest release the package should support; it needs that glibc and Qt.
# scripts/package-linux-docker.sh runs this script in containers for every package.
#
# Usage: scripts/package-linux.sh [output-directory]
#
# Requires Qt 6.4 or later with its development files and dpkg-dev or rpmbuild. The
# engine build also needs vcpkg and the LLVM toolchain of the engine presets.
# Optional environment:
#   OPEN_BLOOD_PACKAGE_FORMATS  CPack generators, "DEB", "RPM", or "DEB;RPM"; the host's
#                               format when unset
#   OPEN_BLOOD_MAINTAINER       "Name <email>"; the project maintainer when unset
#   VCPKG_ROOT                  vcpkg checkout; when unset, the first one found in
#                               ~/vcpkg, /opt/vcpkg, /usr/local/vcpkg,
#                               /usr/local/share/vcpkg, or next to vcpkg on the PATH
#   OPEN_BLOOD_BUILD_DIR        build directory; cmake-build-package-linux when unset
#   OPEN_BLOOD_ENGINE_STAGE     engine files installed by an earlier run, used instead of
#                               building the engine; it links only glibc, libudev, and
#                               libsystemd, so one build serves several distributions
#   OPEN_BLOOD_RELEASE_URL      releases address of the update repositories the package
#                               adds, https://github.com/tirlarim/open-blood/releases when
#                               unset; a local server tests updates
#   OPEN_BLOOD_SIGNING_KEY      armored private key that signs the .rpm, as the
#                               repository metadata is signed (scripts/make-linux-repos.sh)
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
case ";$formats;" in *";DEB;"*) tools="dpkg-deb dpkg-shlibdeps" ;; *) tools= ;; esac
case ";$formats;" in *";RPM;"*) tools="$tools rpmbuild" ;; esac
for tool in cmake cpack git $tools; do
  if ! command -v "$tool" >/dev/null 2>&1; then
    printf '%s is required.\n' "$tool" >&2
    exit 1
  fi
done

maintainer=${OPEN_BLOOD_MAINTAINER:-"Stanislav Romanov <openblood20k@gmail.com>"}
case $maintainer in
  ?*" <"?*@?*">") ;;
  *)
    printf 'Set OPEN_BLOOD_MAINTAINER to "Name <email>", not "%s".\n' "$maintainer" >&2
    exit 1
    ;;
esac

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
  # The presets take the vcpkg toolchain from VCPKG_ROOT. A value that is set must
  # name a checkout; otherwise the usual places and the vcpkg on the PATH are tried.
  is_vcpkg() {
    [ -n "$1" ] && [ -f "$1/scripts/buildsystems/vcpkg.cmake" ]
  }
  if [ -n "${VCPKG_ROOT:-}" ]; then
    if ! is_vcpkg "$VCPKG_ROOT"; then
      printf 'VCPKG_ROOT=%s is not a vcpkg checkout.\n' "$VCPKG_ROOT" >&2
      exit 1
    fi
  else
    vcpkg_tool=$(command -v vcpkg 2>/dev/null || true)
    if [ -n "$vcpkg_tool" ]; then
      vcpkg_tool=$(dirname "$(readlink -f "$vcpkg_tool")")
    fi
    for candidate in "${HOME:+$HOME/vcpkg}" /opt/vcpkg /usr/local/vcpkg \
      /usr/local/share/vcpkg "$vcpkg_tool"; do
      if is_vcpkg "$candidate"; then
        VCPKG_ROOT=$candidate
        break
      fi
    done
    if [ -z "${VCPKG_ROOT:-}" ]; then
      printf 'No vcpkg checkout in ~/vcpkg, /opt/vcpkg, /usr/local/vcpkg,\n' >&2
      printf '/usr/local/share/vcpkg, or next to vcpkg on the PATH; set VCPKG_ROOT.\n' >&2
      exit 1
    fi
    export VCPKG_ROOT
  fi
  # Generic CPU code, so the package runs on any machine of the architecture. libc++
  # is linked statically, so the binaries need no run path into the LLVM installation.
  # vcpkg builds its host tools with the same LLVM toolchain, so no GCC is needed.
  # RelWithDebInfo gives the engine the DWARF that libbacktrace reads to put source
  # files and lines in the stack traces of its errors, as the dSYMs do on macOS.
  engine="$build_root/engine"
  # A newer LLVM build at the same path rejects the std module and the BMIs that the
  # old one wrote, so a compiler change starts the engine build afresh.
  if [ -f "$engine/CMakeCache.txt" ]; then
    compiler=$(sed -n 's/^CMAKE_CXX_COMPILER:[A-Z]*=//p' "$engine/CMakeCache.txt")
    if [ "$("$compiler" --version 2>/dev/null | head -n 1)" != "$(cat "$engine/compiler-version" 2>/dev/null)" ]; then
      rm -rf "$engine"
    fi
  fi
  quiet cmake --preset relwithdebinfo-native-linux-llvm -B "$engine" \
    -DCPU_MODE=none -DVCPKG_TARGET_TRIPLET="$triplet" -DVCPKG_HOST_TRIPLET="$triplet" \
    -DVCPKG_INSTALLED_DIR="$build_root/vcpkg_installed" \
    -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_SKIP_INSTALL_RPATH=ON -DBUILD_TESTING=OFF
  compiler=$(sed -n 's/^CMAKE_CXX_COMPILER:[A-Z]*=//p' "$engine/CMakeCache.txt")
  "$compiler" --version | head -n 1 >"$engine/compiler-version"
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

# The package adds the OpenBlood repository of its distribution, so the system's updates
# bring new versions.
release_url=${OPEN_BLOOD_RELEASE_URL:-https://github.com/tirlarim/open-blood/releases}
release_url=${release_url%/}
packaging="$repo/resources/packaging/linux"
case ";$formats;" in *";DEB;"*)
  mkdir -p "$root/etc/apt/sources.list.d" "$root/usr/share/keyrings"
  sed "s|@RELEASE_URL@|$release_url|" "$packaging/open-blood.sources" >"$root/etc/apt/sources.list.d/open-blood.sources"
  cp "$packaging/open-blood.asc" "$root/usr/share/keyrings/open-blood.asc"
  ;;
esac
case ";$formats;" in *";RPM;"*)
  mkdir -p "$root/etc/yum.repos.d" "$root/etc/pki/rpm-gpg"
  sed "s|@RELEASE_URL@|$release_url|" "$packaging/open-blood.repo" >"$root/etc/yum.repos.d/open-blood.repo"
  cp "$packaging/open-blood.asc" "$root/etc/pki/rpm-gpg/RPM-GPG-KEY-open-blood"
  ;;
esac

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

# Ubuntu 24.04 renamed libraries with a t64 suffix, and later releases dropped it from
# some of them, Qt GUI and Qt D-Bus among them. Either name satisfies the package, so one
# .deb installs on all of them. dpkg-shlibdeps needs a debian/control to run.
deb_libraries=
case ";$formats;" in *";DEB;"*)
  mkdir -p "$work/shlibdeps/debian"
  : >"$work/shlibdeps/debian/control"
  (cd "$work/shlibdeps" && quiet dpkg-shlibdeps -Tsubstvars "$root/usr/bin/open-blood" \
    "$root/usr/bin/bloody" "$root/usr/libexec/open-blood/open-blood-service")
  deb_libraries=$(sed -n 's/^shlibs:Depends=//p' "$work/shlibdeps/substvars" |
    sed -E 's/([a-z0-9.+-]+)t64( \([^)]*\))?/\1t64\2 | \1\2/g')
  if [ -z "$deb_libraries" ]; then
    printf 'dpkg-shlibdeps found no library dependencies.\n' >&2
    exit 1
  fi
  ;;
esac

cat >"$work/CPackConfig.cmake" <<EOF
set(OPEN_BLOOD_PACKAGE_ROOT [[$root]])
set(OPEN_BLOOD_VERSION [[$version]])
set(OPEN_BLOOD_RELEASE [[$release]])
set(OPEN_BLOOD_QT_VERSION [[$qt_version]])
set(OPEN_BLOOD_DEB_LIBRARIES [[$deb_libraries]])
set(OPEN_BLOOD_MAINTAINER [[$maintainer]])
set(OPEN_BLOOD_RPM_CHANGELOG [[$work/rpm-changelog]])
include([[$repo/resources/packaging/linux/CPackConfig.cmake]])
EOF

mkdir -p "$output_dir"
export SOURCE_DATE_EPOCH="$epoch"
quiet cpack --config "$work/CPackConfig.cmake" -G "$formats" -B "$work/cpack"
if [ -n "${OPEN_BLOOD_SIGNING_KEY:-}" ]; then
  export GNUPGHOME="$work/gnupg"
  mkdir -m 700 "$GNUPGHOME"
  gpg --batch --quiet --import "$OPEN_BLOOD_SIGNING_KEY" 2>/dev/null
  signer=$(gpg --batch --list-secret-keys --with-colons | awk -F: '/^fpr/ { print $10; exit }')
  for package in "$work"/cpack/*.rpm; do
    [ -f "$package" ] || continue
    quiet rpmsign --define "_gpg_name $signer" --addsign "$package"
  done
fi
for package in "$work"/cpack/*.deb "$work"/cpack/*.rpm; do
  [ -f "$package" ] || continue
  mv -f "$package" "$output_dir/"
  printf '%s\n' "$output_dir/${package##*/}"
done
