# Compiler support notes

These files separate a green template build from experimental or
platform-specific behavior. Status was reproduced locally on Apple Silicon on
2026-08-22 with CMake 4.4.

| Toolchain | Headers template | Named modules | Public architectures |
|---|---:|---:|---:|
| Apple Clang | supported | hidden: scanner unavailable | native, arm64, x86_64 (headers) |
| Homebrew LLVM stable | supported | `import std` supported | native, arm64, x86_64 |
| Homebrew LLVM trunk | supported after each HEAD verification | `import std` supported after verification | native, arm64 |

A workaround marked **template** is intentionally carried here. A limitation
marked **upstream** should not be papered over in application code; remove it
only after the relevant compiler, standard library, CMake, or Homebrew package
has been fixed and the matrix has been rerun.

- [Apple Clang](apple-clang.md)
- [LLVM stable](llvm-stable.md)
- [LLVM trunk](llvm-trunk.md)
- [CLion and CMake 4.5](clion.md)
