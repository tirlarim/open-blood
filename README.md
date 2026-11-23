# bloody-a70

A C++26 application using CMake, precompiled headers and Conan
2 by default, with optional vcpkg compatibility and selectable Apple Clang or
Homebrew LLVM stable/trunk toolchains.

## Conan 2

Use the system-installed Conan 2.32.0 and CMake 4.4. Authenticate the private
`tlr-private` remote before the first build; Conan downloads the private TLR
recipes and their sources from Cloudsmith when they are absent from the cache.

Select one stable compiler preset (Apple Clang is supported for headers only):

```sh
python3 external/cmake-helpers/conan/install.py --preset debug-native-apple-conan
cmake --fresh --preset debug-native-apple-conan
cmake --build --preset debug-native-apple-conan
ctest --test-dir cmake-build-debug-native-apple-conan --output-on-failure
```

Set `CONAN` to an explicit Conan executable if it is not on PATH.
Conan presets cover native/arm64/x86_64 and Debug/Release/RelWithDebInfo.
Their build directories are independent of the existing vcpkg presets.
The runtime baseline is macOS 26.0; compiler and SDK are resolved when installing.
The installed Apple SDK and LLVM keg must stay available for a configured build.

## Requirements

- macOS on Apple Silicon;
- CMake 4.4 or newer and Ninja;
- vcpkg through `VCPKG_ROOT`;
- GitHub access to the private `tirlarim/cmake-helpers` repository and vcpkg registry.

```sh
xcode-select --install
brew install cmake ninja llvm lld
```

LLVM trunk follows the same coexistence model and contains Clang,
`clang-scan-deps`, LLD, and the trunk libc++ runtimes:

```sh
brew tap tirlarim/llvm-trunk
brew install --HEAD tirlarim/llvm-trunk/llvm-trunk
```

The presets resolve exact Cellar paths; the compiler currently selected by
`PATH`, `ccache`, or `brew link` does not affect them.

Shared presets, toolchains, vcpkg triplets, and compiler setup come from the
pinned `cmake-helpers` submodule; this project does not keep local copies.

## Build

Choose one preset family:

```sh
cmake --preset debug-native-apple
cmake --preset debug-native-llvm
cmake --preset debug-native-llvm-trunk
cmake --preset debug-arm64-llvm-trunk
cmake --preset debug-x86_64-llvm
cmake --preset debug-x86_64-apple
```

Then use the preset with the same name, for example:

```sh
cmake --build --preset debug-x86_64-apple
./cmake-build-debug-x86_64-apple/bloody_a70
```

The public preset matrix contains LLVM stable and Apple Clang for `native`,
`arm64`, and `x86_64`, plus LLVM trunk for `native` and `arm64`. Every
combination has `Debug`, `Release`, and `RelWithDebInfo`: 24 configure presets
with matching build presets. The installed trunk compiler contains only the
AArch64 backend, so its x86_64 presets are hidden.

### Compile-time trace

Create one chronological Perfetto timeline from a clean LLVM trunk build:

```sh
build_preset=debug-native-llvm-trunk
trace_dir="cmake-build-${build_preset}/CMakeFiles/project_core.dir"
cmake --preset "$build_preset" --log-level=WARNING
find "$trace_dir" -type f -name '*.json' \
  ! -name CXXDependInfo.json ! -name CXXModules.json -exec trash {} +
cmake --build --preset "$build_preset" \
  --target project_core --clean-first -- --quiet
./external/cmake-helpers/scripts/merge_clang_time_traces.py "$trace_dir" \
  --output "cmake-build-${build_preset}/project-core-clang-trace.json"
```

`enable_clang_time_trace(project_core)` directly enables trace generation for
Clang builds; there is no cache toggle or separate trace preset. The shared
merger orders tracks by compiler start time, rejects traces mixed from separate
build sessions, and emits a minified JSON file for
[Perfetto UI](https://ui.perfetto.dev/).

Each public compiler/architecture pair has its own vcpkg triplet and installed
tree, which prevents architecture or ABI mixing between Apple Clang and the two
Homebrew LLVM channels.

The unsuffixed `*-native-llvm` preset names remain backward-compatible aliases
for LLVM stable. LLVM trunk always has the explicit `-llvm-trunk` suffix.

List all configure and build presets with:

```sh
cmake --list-presets
cmake --build --list-presets
```

Known-good paths, template workarounds, and limitations that should wait for an
upstream fix are indexed in [docs/compiler-notes](docs/compiler-notes/README.md).
