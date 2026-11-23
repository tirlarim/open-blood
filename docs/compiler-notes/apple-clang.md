# Apple Clang

## Good path

The Apple presets pin `/usr/bin/clang` and `/usr/bin/clang++`, the SDK, and
Apple binutils. They do not inherit a compiler from `PATH`, `ccache`, or
shell-wide `CC`/`CXX`. The headers template builds and runs with the locally
installed Apple Clang.

## Resolved in the template

- **Compiler selection — template.** The local Apple toolchain hard-pins the
  Xcode/CLT compiler and SDK.
- **Dependency ABI separation — template.** Apple Clang has its own vcpkg
  triplet and installed tree.

## Intentionally unresolved

- **CMake named-module dependency scan — upstream.** The local Apple toolchain
  does not provide the Clang `clang-scan-deps` executable that CMake needs for
  its P1689 import graph. Apple presets are therefore hidden in the modules
  template.
- Do not borrow `clang-scan-deps` from Homebrew LLVM: scanner and compiler
  revisions must agree. Use the LLVM stable/trunk preset for modules and wait
  for Apple/CMake toolchain support.

CMake documents that module builds require a compiler-provided scan step:
https://cmake.org/cmake/help/v4.4/manual/cmake-cxxmodules.7.html

## Upstream tracking

- **Public ticket:** no Apple or CMake issue matching the missing scanner in
  this installed Apple toolchain was located as of 2026-08-20. This is treated
  as a compiler-distribution capability gap, not patched with a foreign
  scanner. Retest after an Xcode/CLT update; until then use a Homebrew LLVM
  preset for module builds.
