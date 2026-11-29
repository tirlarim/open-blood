#!/bin/sh
# Copies the latest TLR libraries and the CMake helpers that OpenBlood builds
# with from their private upstream repositories into external/.
#
# Usage: scripts/sync-external.sh
#
# The upstream repositories stay the source of truth: edit them there, push,
# and run this script. The copies here are replaced on every run.
set -eu

root=$(cd "$(dirname "$0")/.." && pwd)
libs_url=${TLR_LIBS_URL:-git@github.com:tirlarim/tirlarim-libs-cpp.git}
helpers_url=${CMAKE_HELPERS_URL:-git@github.com:tirlarim/cmake-helpers.git}

# The libraries that the tlr port depends on.
libs="backtrace hello logger random traitify types tlr"

# The helpers that the OpenBlood presets, toolchains, triplets, and
# CMakeLists.txt use. The rest of cmake-helpers is not copied.
helpers="
LICENSE
cmake/ClangProjectSetup.cmake
cmake/ClangTimeTrace.cmake
cmake/ConfigureImportStd.cmake
cmake/CpuTuningFlags.cmake
cmake/EmbedAssetSource.cmake
cmake/EmbedAssets.cmake
cmake/LinuxLlvm.cmake
cmake/NativeVcpkg.cmake
cmake/StacktraceHelpers.cmake
cmake/TargetFlags.cmake
cmake/toolchains/brew-llvm.cmake
cmake/toolchains/brew-llvm-only.cmake
cmake/toolchains/brew-llvm-stable.cmake
cmake/toolchains/brew-llvm-trunk.cmake
cmake/toolchains/linux-llvm.cmake
cmake/toolchains/vcpkg-linux-platform.cmake
cmake/toolchains/vcpkg-osx-platform.cmake
cmake/toolchains/windows-msvc.cmake
cmake/vcpkg-triplets/TrackActiveMacosSdk.cmake
cmake/vcpkg-triplets/arm64-linux-llvm.cmake
cmake/vcpkg-triplets/arm64-osx-llvm.cmake
cmake/vcpkg-triplets/arm64-osx-llvm-trunk.cmake
cmake/vcpkg-triplets/arm64-osx-toolchain-common.cmake
cmake/vcpkg-triplets/arm64-windows-msvc.cmake
cmake/vcpkg-triplets/linux-toolchain-common.cmake
cmake/vcpkg-triplets/windows-toolchain-common.cmake
cmake/vcpkg-triplets/x64-linux-llvm.cmake
cmake/vcpkg-triplets/x64-osx-llvm.cmake
cmake/vcpkg-triplets/x64-osx-llvm-trunk.cmake
cmake/vcpkg-triplets/x64-osx-toolchain-common.cmake
cmake/vcpkg-triplets/x64-windows-msvc.cmake
presets/linux-modules.json
presets/macos-modules.json
presets/windows-modules.json
"

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

git clone --quiet --depth 1 "$libs_url" "$work/libs"
git clone --quiet --depth 1 "$helpers_url" "$work/helpers"

# Libraries: replace each library directory. Their presets and vcpkg
# configurations point at the private registry and are only for working on
# the libraries themselves.
dest="$root/external/tirlarim-libs"
for lib in $libs; do
  rm -rf "${dest:?}/$lib"
  mkdir -p "$dest/$lib"
  git -C "$work/libs" archive HEAD "$lib" | tar -x -C "$dest"
  rm -f "$dest/$lib/CMakePresets.json" "$dest/$lib/vcpkg-configuration.json"
  # vcpkg hashes every file in a port directory, so the upstream tree ID makes
  # a new copy rebuild the port.
  git -C "$work/libs" rev-parse "HEAD:$lib" >"$dest/ports/$lib/source-tree"
done
git -C "$work/libs" rev-parse HEAD >"$dest/REVISION"

# Helpers: replace the directory with the listed files.
dest="$root/external/cmake-helpers"
rm -rf "$dest"
for file in $helpers; do
  mkdir -p "$(dirname "$dest/$file")"
  cp "$work/helpers/$file" "$dest/$file"
done
git -C "$work/helpers" rev-parse HEAD >"$dest/REVISION"

# The AppleClang presets need toolchains that are not copied, and OpenBlood
# does not build with AppleClang.
python3 - "$dest/presets/macos-modules.json" <<'EOF'
import json, sys
path = sys.argv[1]
with open(path) as f:
    presets = json.load(f)
for kind in ("configurePresets", "buildPresets", "testPresets"):
    presets[kind] = [p for p in presets.get(kind, []) if "apple" not in p["name"]]
with open(path, "w") as f:
    json.dump(presets, f, indent=2)
    f.write("\n")
EOF

printf 'Synced tirlarim-libs-cpp %s and cmake-helpers %s.\n' \
  "$(cut -c1-12 "$root/external/tirlarim-libs/REVISION")" \
  "$(cut -c1-12 "$root/external/cmake-helpers/REVISION")"
