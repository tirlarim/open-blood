# Homebrew LLVM stable

## Good path

The backward-compatible `*-native-llvm` presets mean **LLVM stable**. They
resolve the newest numeric `llvm` Cellar keg, use Homebrew libc++ and
`clang-scan-deps`, and keep their vcpkg tree separate. Both templates build;
the modules template also builds native `import std`.

## Resolved in the template

- **Exact compiler — template.** No `PATH` or `brew link` lookup is used.
- **Matching standard library and scanner — template.** Compiler, libc++ module
  JSON/source, headers, ABI libraries, and scanner come from the same LLVM keg.
- **BMI compatibility — template.** CMake 4.4 and the pinned `cmake-helpers`
  revision are required; CMake 4.3-era consumer behavior is rejected.

## Intentionally unresolved

- **Incomplete C++26 language coverage — upstream.** A successful module build
  does not imply Contracts or Reflection support. Follow the generated coverage
  matrix and Clang's status page rather than adding fake compatibility syntax:
  https://clang.llvm.org/cxx_status.html
- **libc++ modules remain experimental — upstream.** Keep standard headers in
  the global module fragment when an external dependency needs them; importing
  headers after `std` is a documented sharp edge:
  https://libcxx.llvm.org/Modules.html
- Stable LLVM uses Homebrew's separately packaged stable `ld64.lld`. That is
  deliberate and not an ABI mix: the compiler, scanner, and libc++ are all from
  the LLVM stable keg.

## Upstream tracking

- Missing C++26 features are tracked by Clang's status table linked above; they
  are feature gaps rather than template defects. Do not add emulation syntax.
- The libc++ module restrictions are documented limitations, not a separate
  local issue. Recheck the official module guide after each LLVM upgrade.
