# Homebrew LLVM trunk

## Good path

LLVM trunk is a distinct keg-only formula, preset family, build directory, and
vcpkg installed tree. It can coexist with LLVM stable. The formula builds
current `llvm-project/main` Clang, `clang-scan-deps`, LLD, libc++,
libc++abi, libunwind, and native compiler-rt, which is the complete C++
toolchain needed by these templates.

Install or update it with:

```sh
brew install tirlarim/llvm-trunk/llvm-trunk --HEAD
brew fetch --force --HEAD tirlarim/llvm-trunk/llvm-trunk
brew reinstall tirlarim/llvm-trunk/llvm-trunk
```

The explicit fetch is required for updates because the HEAD formula uses the
moving `main` branch archive rather than a Git clone.

## Resolved in the template

- Release and RelWithDebInfo keep `-Werror` for project sources, while
  `-Wreserved-module-identifier` remains a non-fatal warning when CMake builds
  libc++'s own `export module std;` BMI. Clang 24 otherwise rejects its bundled
  standard-library module under the consuming target's warning policy.

- **Stable/trunk coexistence — template.** A separately named Homebrew formula
  avoids replacing `llvm`; presets resolve the exact `HEAD*` Cellar path.
- **No compiler/library/scanner mixing — template.** Trunk Clang, scanner,
  libc++ module JSON/source, ABI libraries, and LLD come from that same keg.
- **LLVM-22-only helper checks — template.** The project-local Clang setup and
  pre-project import-std selection accept the chosen Homebrew stable or trunk
  Cellar compiler while retaining the pinned CMake 4.4 BMI logic from
  `cmake-helpers`.
- **Reasonable source build — template.** The branch archive avoids cloning the
  multi-gigabyte monorepo history.
- **macOS SDK discovery — formula.** Clang is built with Homebrew-compatible
  system/user configuration directories, post-install generates the SDK
  config, and the keg links it locally. Direct compiler invocations therefore
  use the current CLT SDK just like the stable Homebrew LLVM formula.
- **Runtime self-location — formula.** libc++ and libc++abi carry
  `@loader_path` RPATHs to the colocated unwind runtime. Autotools configure
  probes linked against the trunk runtimes can execute without a global
  `DYLD_LIBRARY_PATH` workaround.

## Intentionally unresolved

- **Moving target — upstream.** HEAD can regress between two commits. A trunk
  update is accepted only after both templates and the coverage matrix pass.
- **No bottle — local policy.** Installation compiles from source. The bundled
  formula omits LLDB, MLIR, Polly, OpenMP, and non-native backends because they
  do not participate in this C++26 template; use the official full `llvm`
  formula if those products are required.
- **No x86_64 target — formula policy.** The installed trunk compiler contains
  only the AArch64 backend. Its x86_64 presets remain hidden until the formula
  deliberately builds and verifies the X86 backend and runtimes.
- **BMI/cache stability — by design.** Never reuse the stable LLVM vcpkg tree or
  BMI directory after a trunk update. The separate preset directories enforce
  this boundary.
- **Incomplete C++26 coverage — upstream.** Trunk implements more than stable
  but is not assumed to implement every voted C++26 paper. The compile probes
  are authoritative for the installed revision.

LLVM's module documentation also warns that compiler paths should be real
binaries rather than mismatched symlinks:
https://clang.llvm.org/docs/StandardCPlusPlusModules.html

## Upstream tracking

- Missing language/library features are tracked by the Clang and libc++ C++26
  status pages rather than one aggregate bug:
  https://clang.llvm.org/cxx_status.html and
  https://libcxx.llvm.org/Status/Cxx26.html
- **`std` reserved-module warning:** no exact LLVM/CMake ticket for the
  reproduced Clang 24 plus CMake 4.4 `-Werror` interaction was located as of
  2026-08-20. The workaround is deliberately one diagnostic wide. Retest after
  the next HEAD update; if it remains necessary, file a reduced report against
  LLVM with the generated BMI command line.
- No upstream ticket is needed for the local source formula itself; this tap is
  owned by the template. If a fresh HEAD stops passing `brew test`, reduce the
  failure before deciding whether it belongs to LLVM or the formula.
