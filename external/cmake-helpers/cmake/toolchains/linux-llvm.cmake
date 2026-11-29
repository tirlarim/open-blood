# LLVM toolchain for Linux: clang, clang++, libc++, libc++abi and the LLVM
# binutils from one /usr/lib/llvm-<major> installation.
#
# CMAKE_LINKER_TYPE selects the linker (MOLD, LLD or SYSTEM); it defaults to
# mold when installed and to LLD otherwise.

include("${CMAKE_CURRENT_LIST_DIR}/vcpkg-linux-platform.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/../LinuxLlvm.cmake")
linux_llvm_select_prefix()

set(CMAKE_C_COMPILER "${LLVM_PREFIX}/bin/clang" CACHE FILEPATH "" FORCE)
set(CMAKE_CXX_COMPILER "${LLVM_PREFIX}/bin/clang++" CACHE FILEPATH "" FORCE)
set(CMAKE_AR "${LLVM_PREFIX}/bin/llvm-ar" CACHE FILEPATH "" FORCE)
set(CMAKE_RANLIB "${LLVM_PREFIX}/bin/llvm-ranlib" CACHE FILEPATH "" FORCE)
set(CMAKE_NM "${LLVM_PREFIX}/bin/llvm-nm" CACHE FILEPATH "" FORCE)

if(NOT DEFINED CMAKE_LINKER_TYPE OR CMAKE_LINKER_TYPE STREQUAL "")
  find_program(_linux_llvm_mold mold)
  if(_linux_llvm_mold)
    set(CMAKE_LINKER_TYPE "MOLD" CACHE STRING "ELF linker type: MOLD|LLD|SYSTEM")
  else()
    set(CMAKE_LINKER_TYPE "LLD" CACHE STRING "ELF linker type: MOLD|LLD|SYSTEM")
  endif()
  unset(_linux_llvm_mold CACHE)
endif()
if(NOT CMAKE_LINKER_TYPE MATCHES "^(MOLD|LLD|SYSTEM)$")
  message(FATAL_ERROR
      "Unsupported CMAKE_LINKER_TYPE='${CMAKE_LINKER_TYPE}'; expected MOLD, LLD or SYSTEM")
endif()

set(_LIBCXX_DIR "${LLVM_PREFIX}/lib")
if(NOT EXISTS "${_LIBCXX_DIR}/libc++.so" AND NOT EXISTS "${_LIBCXX_DIR}/libc++.a")
  message(FATAL_ERROR "libc++ not found under ${_LIBCXX_DIR}; install libc++-<N>-dev")
endif()

set(CMAKE_C_FLAGS_INIT "")
set(CMAKE_CXX_FLAGS_INIT "-stdlib=libc++")
set(_LINUX_LLVM_LINK "-stdlib=libc++ -L${_LIBCXX_DIR}")
set(CMAKE_EXE_LINKER_FLAGS_INIT "${_LINUX_LLVM_LINK}")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "${_LINUX_LLVM_LINK}")
set(CMAKE_MODULE_LINKER_FLAGS_INIT "${_LINUX_LLVM_LINK}")

# The release directory is not on the default loader path.
set(CMAKE_BUILD_RPATH "${_LIBCXX_DIR}")
set(CMAKE_INSTALL_RPATH "${_LIBCXX_DIR}")

list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES
    CMAKE_LINKER_TYPE
    LINUX_LLVM_VERSION
    LLVM_PREFIX
)
