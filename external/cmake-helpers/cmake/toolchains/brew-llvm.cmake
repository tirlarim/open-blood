# Homebrew LLVM toolchain selector for macOS.
#
# BREW_LLVM_CHANNEL selects an exact installed Cellar keg instead of trusting
# PATH or Homebrew's opt symlink:
#   stable -> /opt/homebrew/Cellar/llvm/<version>
#   head   -> /opt/homebrew/Cellar/llvm-trunk/HEAD-<revision>

include("${CMAKE_CURRENT_LIST_DIR}/vcpkg-osx-platform.cmake")

set(BREW_LLVM_CHANNEL "stable" CACHE STRING "Homebrew LLVM channel: stable|head")
set_property(CACHE BREW_LLVM_CHANNEL PROPERTY STRINGS stable head)
string(TOLOWER "${BREW_LLVM_CHANNEL}" _llvm_channel)

find_program(_brew_executable NAMES brew REQUIRED)
if(_llvm_channel STREQUAL "stable")
  execute_process(
      COMMAND "${_brew_executable}" --cellar llvm
      OUTPUT_VARIABLE _llvm_cellar
      OUTPUT_STRIP_TRAILING_WHITESPACE
      RESULT_VARIABLE _llvm_cellar_result
  )
  file(GLOB _llvm_keg_candidates LIST_DIRECTORIES true "${_llvm_cellar}/[0-9]*")
elseif(_llvm_channel STREQUAL "head")
  execute_process(
      COMMAND "${_brew_executable}" --cellar tirlarim/llvm-trunk/llvm-trunk
      OUTPUT_VARIABLE _llvm_cellar
      OUTPUT_STRIP_TRAILING_WHITESPACE
      RESULT_VARIABLE _llvm_cellar_result
      ERROR_QUIET
  )
  file(GLOB _llvm_keg_candidates LIST_DIRECTORIES true "${_llvm_cellar}/HEAD*")
else()
  message(FATAL_ERROR
      "Unknown BREW_LLVM_CHANNEL='${BREW_LLVM_CHANNEL}'; expected stable or head")
endif()

if(NOT _llvm_cellar_result EQUAL 0 OR NOT IS_DIRECTORY "${_llvm_cellar}")
  if(_llvm_channel STREQUAL "head")
    message(FATAL_ERROR
        "LLVM trunk is not installed. Run: "
        "brew install tirlarim/llvm-trunk/llvm-trunk --HEAD")
  endif()
  message(FATAL_ERROR "Homebrew LLVM stable is not installed. Run: brew install llvm")
endif()

set(_llvm_kegs "")
foreach(_candidate IN LISTS _llvm_keg_candidates)
  if(EXISTS "${_candidate}/bin/clang++")
    list(APPEND _llvm_kegs "${_candidate}")
  endif()
endforeach()
list(SORT _llvm_kegs COMPARE NATURAL ORDER DESCENDING)
list(LENGTH _llvm_kegs _llvm_keg_count)
if(_llvm_keg_count EQUAL 0)
  message(FATAL_ERROR
      "No usable ${BREW_LLVM_CHANNEL} LLVM keg was found below ${_llvm_cellar}")
endif()
list(GET _llvm_kegs 0 _llvm_prefix)

set(LLVM_PREFIX "${_llvm_prefix}" CACHE PATH "Selected Homebrew LLVM keg" FORCE)
if(NOT DEFINED CMAKE_LINKER_TYPE OR CMAKE_LINKER_TYPE STREQUAL "")
  set(CMAKE_LINKER_TYPE "SYSTEM" CACHE STRING "Mach-O linker type: SYSTEM|LLD")
endif()
if(CMAKE_LINKER_TYPE STREQUAL "LLD")
  if(_llvm_channel STREQUAL "head")
    set(LLD_PREFIX "${_llvm_prefix}" CACHE PATH "Selected LLVM trunk LLD keg" FORCE)
  else()
    execute_process(
        COMMAND "${_brew_executable}" --prefix lld
        OUTPUT_VARIABLE _lld_prefix
        OUTPUT_STRIP_TRAILING_WHITESPACE
        RESULT_VARIABLE _lld_prefix_result
    )
    if(NOT _lld_prefix_result EQUAL 0 OR NOT EXISTS "${_lld_prefix}/bin/ld64.lld")
      message(FATAL_ERROR "Homebrew LLD is not installed. Run: brew install lld")
    endif()
    set(LLD_PREFIX "${_lld_prefix}" CACHE PATH "Selected Homebrew stable LLD keg" FORCE)
  endif()
elseif(NOT CMAKE_LINKER_TYPE STREQUAL "SYSTEM")
  message(FATAL_ERROR
      "Unsupported CMAKE_LINKER_TYPE='${CMAKE_LINKER_TYPE}'; expected SYSTEM or LLD")
endif()

set(ENV{CC} "${LLVM_PREFIX}/bin/clang")
set(ENV{CXX} "${LLVM_PREFIX}/bin/clang++")
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES
    BREW_LLVM_CHANNEL
    CMAKE_LINKER_TYPE
    LLVM_PREFIX
)
if(CMAKE_LINKER_TYPE STREQUAL "LLD")
  list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES LLD_PREFIX)
endif()

include("${CMAKE_CURRENT_LIST_DIR}/brew-llvm-only.cmake")
