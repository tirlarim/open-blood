# --- Homebrew LLVM-only toolchain (macOS) ---
# clang/clang++, the selected Mach-O linker, and Brew libc++/abi/unwind.

include("${CMAKE_CURRENT_LIST_DIR}/vcpkg-osx-platform.cmake")

# 1) Discover brew prefixes
if(NOT DEFINED LLVM_PREFIX)
  execute_process(COMMAND brew --prefix llvm
      OUTPUT_VARIABLE LLVM_PREFIX
      OUTPUT_STRIP_TRAILING_WHITESPACE)
endif()
if(NOT EXISTS "${LLVM_PREFIX}")
  message(FATAL_ERROR "LLVM_PREFIX not found. Install with: brew install llvm")
endif()

if(NOT DEFINED CMAKE_LINKER_TYPE OR CMAKE_LINKER_TYPE STREQUAL "")
  set(CMAKE_LINKER_TYPE "SYSTEM" CACHE STRING "Mach-O linker type: SYSTEM|LLD")
endif()
if(CMAKE_LINKER_TYPE STREQUAL "LLD")
  if(NOT DEFINED LLD_PREFIX)
    execute_process(COMMAND brew --prefix lld
        OUTPUT_VARIABLE LLD_PREFIX
        OUTPUT_STRIP_TRAILING_WHITESPACE)
  endif()
  if(NOT EXISTS "${LLD_PREFIX}")
    message(FATAL_ERROR "LLD_PREFIX not found. brew install lld")
  endif()
elseif(NOT CMAKE_LINKER_TYPE STREQUAL "SYSTEM")
  message(FATAL_ERROR
      "Unsupported CMAKE_LINKER_TYPE='${CMAKE_LINKER_TYPE}'; expected SYSTEM or LLD")
endif()

# 2) SDKROOT
if(NOT DEFINED SDKROOT OR NOT SDKROOT)
  execute_process(COMMAND xcrun --sdk macosx --show-sdk-path
      OUTPUT_VARIABLE SDKROOT
      OUTPUT_STRIP_TRAILING_WHITESPACE)
endif()
if(NOT EXISTS "${SDKROOT}")
  message(FATAL_ERROR "Invalid SDKROOT; fix Xcode/CLT.")
endif()

# 3) Compilers (force brew clang)
set(CMAKE_C_COMPILER "${LLVM_PREFIX}/bin/clang" CACHE FILEPATH "" FORCE)
set(CMAKE_CXX_COMPILER "${LLVM_PREFIX}/bin/clang++" CACHE FILEPATH "" FORCE)
set(CMAKE_OBJCXX_COMPILER "${LLVM_PREFIX}/bin/clang++" CACHE FILEPATH "" FORCE)

# 4) LLVM binutils for LTO-safe archives
set(CMAKE_AR "${LLVM_PREFIX}/bin/llvm-ar" CACHE FILEPATH "" FORCE)
set(CMAKE_RANLIB "${LLVM_PREFIX}/bin/llvm-ranlib" CACHE FILEPATH "" FORCE)
set(CMAKE_NM "${LLVM_PREFIX}/bin/llvm-nm" CACHE FILEPATH "" FORCE)

# 5) libc++ headers dir (prefer <prefix>/lib/c++/v1 include root)
set(_LIBCXX_INCLUDE "${LLVM_PREFIX}/include/c++/v1")
if(NOT EXISTS "${_LIBCXX_INCLUDE}")
  message(FATAL_ERROR "libc++ headers not found at ${_LIBCXX_INCLUDE}")
endif()
# Always block system headers and point to brew libc++ headers. Availability
# annotations describe Apple's system libc++, whereas we link this keg's runtime.
# Preinclude float.h before SDK headers request only its infinity/NaN subset.
set(_BREW_LLVM_COMPILE_FLAGS
    "-nostdinc++ -isysroot ${SDKROOT} -isystem ${_LIBCXX_INCLUDE} -D_LIBCPP_DISABLE_AVAILABILITY -include float.h")
set(CMAKE_CXX_FLAGS_INIT "${_BREW_LLVM_COMPILE_FLAGS}")
set(CMAKE_OBJCXX_FLAGS_INIT "${_BREW_LLVM_COMPILE_FLAGS}")

# 6) libc++/unwind lib dirs (probe robustly)
set(_LIBCXX_DIR_CANDIDATES
    "${LLVM_PREFIX}/lib/c++"
    "${LLVM_PREFIX}/lib"
)
set(_UNWIND_DIR_CANDIDATES
    "${LLVM_PREFIX}/lib/unwind"
    "${LLVM_PREFIX}/lib"
)

set(_LIBCXX_DIR "")
foreach(d ${_LIBCXX_DIR_CANDIDATES})
  if(EXISTS "${d}/libc++.dylib" OR EXISTS "${d}/libc++.a")
    set(_LIBCXX_DIR "${d}")
    break()
  endif()
endforeach()
if(NOT _LIBCXX_DIR)
  message(FATAL_ERROR "libc++ not found under ${LLVM_PREFIX}/lib")
endif()

set(_UNWIND_DIR "")
foreach(d ${_UNWIND_DIR_CANDIDATES})
  if(EXISTS "${d}/libunwind.dylib" OR EXISTS "${d}/libunwind.a")
    set(_UNWIND_DIR "${d}")
    break()
  endif()
endforeach()
if(NOT _UNWIND_DIR)
  message(FATAL_ERROR "libunwind not found under ${LLVM_PREFIX}/lib")
endif()

# 7) Optional Mach-O LLD linker
if(CMAKE_LINKER_TYPE STREQUAL "LLD")
  set(_LD64_LLD "${LLD_PREFIX}/bin/ld64.lld")
  if(NOT EXISTS "${_LD64_LLD}")
    message(FATAL_ERROR "ld64.lld not found at ${_LD64_LLD}")
  endif()
  set(BREW_LLVM_LD64_LLD "${_LD64_LLD}" CACHE FILEPATH "Resolved Homebrew ld64.lld path" FORCE)
else()
  unset(BREW_LLVM_LD64_LLD CACHE)
endif()
unset(CLANG22_LD64_LLD CACHE)

# 8) Link flags
set(_BASE_LINK "-nostdlib++ -L${_LIBCXX_DIR} -L${_UNWIND_DIR} -lc++ -lc++abi -lunwind")
set(_SYSROOT_LINK "-Wl,-syslibroot,${SDKROOT}")

set(CMAKE_EXE_LINKER_FLAGS_INIT "${_BASE_LINK} ${_SYSROOT_LINK}")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "${_BASE_LINK} ${_SYSROOT_LINK}")
set(CMAKE_MODULE_LINKER_FLAGS_INIT "${_BASE_LINK} ${_SYSROOT_LINK}")

# 9) RPATH so binaries run without DYLD hacks
set(CMAKE_INSTALL_RPATH "${_LIBCXX_DIR};${_UNWIND_DIR}")
set(CMAKE_BUILD_RPATH "${_LIBCXX_DIR};${_UNWIND_DIR}")
