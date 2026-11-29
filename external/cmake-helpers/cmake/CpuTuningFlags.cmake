# cmake/CpuTuningFlags.cmake
# Compute CPU tuning flags from cache vars and compiler/host.
# Default: CPU_MODE=native (good for "build for this Mac").
# Cross-target builds automatically disable "native".

# ---- User-configurable cache variables --------------------------------------

# CPU_MODE: native | custom | none
set(CPU_MODE "native" CACHE STRING "CPU tuning mode: native|custom|none")
set_property(CACHE CPU_MODE PROPERTY STRINGS native custom none)

# x86 only
set(CPU_ARCH "" CACHE STRING "-march value for x86 (e.g., x86-64-v3, znver4, skx)")
set(CPU_TUNE "" CACHE STRING "-mtune value for x86 (e.g., znver4, generic)")

# arm64 only
set(CPU_MCPU "" CACHE STRING "-mcpu value for ARM64 (e.g., apple-m3, cortex-a78)")

# ---- Helpers ----------------------------------------------------------------

# Normalize an architecture string into a family token we can compare.
# Outputs one of: x86_64, arm64, or the lowercased input if unknown.
function(_cpu_tuning_normalize_arch in out_var)
  if(NOT DEFINED in)
    set(${out_var} "" PARENT_SCOPE)
    return()
  endif()

  string(TOLOWER "${in}" _l)

  set(_fam "${_l}")
  if(_l MATCHES "amd64|x86_64")
    set(_fam "x86_64")
  elseif(_l MATCHES "aarch64|arm64")
    set(_fam "arm64")
  endif()

  set(${out_var} "${_fam}" PARENT_SCOPE)
endfunction()

# Determine host and target families and guard CPU_MODE=native for cross builds.
# This is executed at include time so presets don’t have to remember.
# Target arch prefers CMAKE_OSX_ARCHITECTURES (single-arch), else CMAKE_SYSTEM_PROCESSOR.
set(_CPU_TUNING_HOST_RAW "${CMAKE_HOST_SYSTEM_PROCESSOR}")

if(DEFINED CMAKE_OSX_ARCHITECTURES AND NOT CMAKE_OSX_ARCHITECTURES STREQUAL "")
  # If multiple are ever provided, we take the first (typical builds are single-arch).
  list(GET CMAKE_OSX_ARCHITECTURES 0 _CPU_TUNING_TARGET_RAW)
else()
  set(_CPU_TUNING_TARGET_RAW "${CMAKE_SYSTEM_PROCESSOR}")
endif()

_cpu_tuning_normalize_arch("${_CPU_TUNING_HOST_RAW}"   _CPU_TUNING_HOST_FAM)
_cpu_tuning_normalize_arch("${_CPU_TUNING_TARGET_RAW}" _CPU_TUNING_TARGET_FAM)

# If cross-targeting, forbid CPU_MODE=native (flip to none with a note).
if(NOT _CPU_TUNING_HOST_FAM STREQUAL _CPU_TUNING_TARGET_FAM)
  if(CPU_MODE STREQUAL "native")
    message(STATUS
        "CpuTuningFlags: cross-targeting (host=${_CPU_TUNING_HOST_FAM}, target=${_CPU_TUNING_TARGET_FAM}); "
        "ignoring CPU_MODE=native -> CPU_MODE=none")
    set(CPU_MODE "none" CACHE STRING "CPU tuning mode: native|custom|none" FORCE)
    set_property(CACHE CPU_MODE PROPERTY STRINGS native custom none)
  endif()
endif()

# ---- Public API --------------------------------------------------------------

# Usage: compute_cpu_tuning_flags(<out_list_var>)
# Sets <out_list_var> in the caller’s scope to the list of tuning flags.
function(compute_cpu_tuning_flags out_list)
  set(flags "")

  if(CPU_MODE STREQUAL "none")
    set(${out_list} "${flags}" PARENT_SCOPE)
    return()
  endif()

  # Identify compiler
  string(TOLOWER "${CMAKE_CXX_COMPILER_ID}" _ccid)
  set(is_clang OFF)
  set(is_gcc OFF)
  if(_ccid STREQUAL "clang")
    set(is_clang ON)
  elseif(_ccid STREQUAL "gnu")
    set(is_gcc ON)
  endif()

  # Identify target family (again; function scope)
  # Prefer CMAKE_OSX_ARCHITECTURES if set, else CMAKE_SYSTEM_PROCESSOR.
  if(DEFINED CMAKE_OSX_ARCHITECTURES AND NOT CMAKE_OSX_ARCHITECTURES STREQUAL "")
    list(GET CMAKE_OSX_ARCHITECTURES 0 _proc_raw)
  else()
    set(_proc_raw "${CMAKE_SYSTEM_PROCESSOR}")
  endif()

  _cpu_tuning_normalize_arch("${_proc_raw}" _fam)

  set(is_x86 OFF)
  set(is_arm OFF)
  if(_fam STREQUAL "x86_64")
    set(is_x86 ON)
  elseif(_fam STREQUAL "arm64")
    set(is_arm ON)
  endif()

  # Emit flags
  if(CPU_MODE STREQUAL "native")
    if(is_x86)
      list(APPEND flags "-march=native")
      list(APPEND flags "-mtune=native")
    elseif(is_arm)
      # Clang/GCC accept -mcpu=native on Apple Silicon & Linux.
      list(APPEND flags "-mcpu=native")
    endif()
  elseif(CPU_MODE STREQUAL "custom")
    if(is_x86)
      if(CPU_ARCH)
        list(APPEND flags "-march=${CPU_ARCH}")
      endif()
      if(CPU_TUNE)
        list(APPEND flags "-mtune=${CPU_TUNE}")
      endif()
    elseif(is_arm)
      if(CPU_MCPU)
        list(APPEND flags "-mcpu=${CPU_MCPU}")
      endif()
    endif()
  endif()

  set(${out_list} "${flags}" PARENT_SCOPE)
endfunction()
