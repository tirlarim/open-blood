# tlr named module

The package exposes all tirlarim C++ libraries through one named module. It
builds with LLVM Clang and libc++ on macOS and Linux, and with MSVC on
Windows:

```cpp
import tlr;

tlr::Logger::info("Hello");
tlr::hello();
```

The module currently also exposes the same API without namespace qualification:

```cpp
import tlr;

Logger::info("Hello");
hello();
```

This unconditional namespace export is a temporary workaround for LLVM/CLion
module-resolution failures around conditional compilation in module interface
units. `TLR_ENABLE_UNQUALIFIED_API` remains available in CMake for compatibility,
but does not gate the export while this workaround is active.

## MSVC

MSVC has no 128-bit integers, so the module exports `i128` and `u128` only
where the compiler defines `__SIZEOF_INT128__`. MSVC also does not let
importers reach template specializations from the module's global module
fragment. A unit that formats `tlr::ExceptionChain` with fmt or the logger
includes `<backtrace/errors/formatter.hpp>`.
