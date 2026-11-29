# Shared Clang policy for C++26 projects using Homebrew LLVM on macOS or
# /usr/lib/llvm-<major> on Linux.

function(clang_enforce_homebrew_llvm)
  if(CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang")
    message(FATAL_ERROR
        "Apple Clang is a separate toolchain. Select an Apple preset or a Homebrew LLVM preset explicitly.")
  endif()
  if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    message(FATAL_ERROR "Expected Homebrew LLVM Clang, got ${CMAKE_CXX_COMPILER_ID}: ${CMAKE_CXX_COMPILER}")
  endif()
  if(CMAKE_CXX_COMPILER_VERSION VERSION_LESS 22)
    message(FATAL_ERROR "LLVM 22 or newer is required; found ${CMAKE_CXX_COMPILER_VERSION}")
  endif()
  if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
    if(NOT CMAKE_CXX_COMPILER STREQUAL "${LLVM_PREFIX}/bin/clang++")
      message(FATAL_ERROR
          "Expected the selected Linux LLVM compiler ${LLVM_PREFIX}/bin/clang++; found ${CMAKE_CXX_COMPILER}")
    endif()
    return()
  endif()
  if(NOT CMAKE_CXX_COMPILER MATCHES
      "^(/usr/local|/opt/homebrew)/Cellar/(llvm|llvm-trunk)/(HEAD(-[^/]+)?|[0-9][^/]*)/bin/clang\\+\\+$")
    message(FATAL_ERROR
        "Expected an exact Homebrew LLVM Cellar compiler; found ${CMAKE_CXX_COMPILER}")
  endif()
  if(BREW_LLVM_CHANNEL STREQUAL "head"
      AND NOT CMAKE_CXX_COMPILER MATCHES "/Cellar/llvm-trunk/HEAD")
    message(FATAL_ERROR "LLVM trunk preset selected a non-trunk compiler: ${CMAKE_CXX_COMPILER}")
  endif()
  if(BREW_LLVM_CHANNEL STREQUAL "stable"
      AND CMAKE_CXX_COMPILER MATCHES "/Cellar/llvm-trunk/")
    message(FATAL_ERROR "LLVM stable preset selected the trunk compiler: ${CMAKE_CXX_COMPILER}")
  endif()
endfunction()

function(clang_configure_linker)
  if(NOT CMAKE_SYSTEM_NAME STREQUAL "Darwin" OR NOT CMAKE_LINKER_TYPE STREQUAL "LLD")
    return()
  endif()
  if(NOT DEFINED BREW_LLVM_LD64_LLD
      OR BREW_LLVM_LD64_LLD STREQUAL ""
      OR NOT BREW_LLVM_LD64_LLD MATCHES "ld64\\.lld$")
    message(FATAL_ERROR
        "CMAKE_LINKER_TYPE=LLD requires BREW_LLVM_LD64_LLD to point at ld64.lld; "
        "current value is '${BREW_LLVM_LD64_LLD}'.")
  endif()

  set(_lld_flag "-fuse-ld=${BREW_LLVM_LD64_LLD}")
  foreach(lang IN ITEMS C CXX OBJCXX)
    if(DEFINED CMAKE_${lang}_COMPILER AND NOT CMAKE_${lang}_COMPILER STREQUAL "")
      set(CMAKE_${lang}_USING_LINKER_LLD "${_lld_flag}" PARENT_SCOPE)
    endif()
  endforeach()
endfunction()

function(clang_assert_import_std_available)
  if(CMAKE_VERSION VERSION_LESS 4.5 AND NOT 26 IN_LIST CMAKE_CXX_COMPILER_IMPORT_STD)
    message(FATAL_ERROR
        "This build requires native Clang import std support for C++26. "
        "CMAKE_CXX_COMPILER_IMPORT_STD='${CMAKE_CXX_COMPILER_IMPORT_STD}', "
        "reason='${CMAKE_CXX_COMPILER_IMPORT_STD_ERROR_MESSAGE}'.")
  endif()
endfunction()

function(configure_clang_target target)
  get_target_property(_target_type ${target} TYPE)
  if(_target_type STREQUAL "INTERFACE_LIBRARY")
    set(_compile_scope INTERFACE)
    set(_feature_scope INTERFACE)
  else()
    set(_compile_scope PRIVATE)
    set(_feature_scope PUBLIC)
  endif()

  if(MSVC)
    # CMake knows no C++26 mode for MSVC; C++23 selects /std:c++latest. MSVC
    # uses its own STL, so only the module properties below apply.
    target_compile_features(${target} ${_feature_scope} cxx_std_23)
  else()
    target_compile_features(${target} ${_feature_scope} cxx_std_26)
    target_compile_options(${target} ${_compile_scope} -stdlib=libc++)
    target_link_options(${target} ${_compile_scope} -stdlib=libc++)
  endif()
  if(NOT MSVC AND NOT VERBOSE_LINKAGE_WARNINGS)
    target_compile_options(${target} ${_compile_scope} -Wno-unused-command-line-argument)
    target_link_options(${target} ${_compile_scope} -Wno-unused-command-line-argument)
  endif()
  if(NOT _target_type STREQUAL "INTERFACE_LIBRARY")
    set_property(TARGET ${target} PROPERTY CXX_SCAN_FOR_MODULES ON)
    if(CMAKE_VERSION VERSION_LESS 4.5)
      set_property(TARGET ${target} PROPERTY CXX_MODULE_STD ON)
    endif()
  endif()
endfunction()

# Compatibility entry point for consumers pinned before cfda306. The warning
# policy it used to apply is now scoped directly to libc++'s module sources by
# clang_finish_import_std_setup().
function(clang_finalize_target_flags target)
endfunction()

function(clang_finish_import_std_setup)
  if(NOT LLVM_RUNTIME_PREFIX)
    set(LLVM_RUNTIME_PREFIX "${LLVM_PREFIX}")
  endif()
  set(_libcxx_std_module_sources
      "${LLVM_RUNTIME_PREFIX}/share/libc++/v1/std.cppm"
      "${LLVM_RUNTIME_PREFIX}/share/libc++/v1/std.compat.cppm")

  foreach(_required_file IN ITEMS
      "${CMAKE_CXX_COMPILER_CLANG_SCAN_DEPS}"
      "${CMAKE_CXX_STDLIB_MODULES_JSON}"
      ${_libcxx_std_module_sources})
    if(NOT EXISTS "${_required_file}")
      message(FATAL_ERROR
          "Selected LLVM compiler cannot provide import std: ${_required_file}")
    endif()
  endforeach()

  # CMake applies the consuming target's -Werror policy while synthesizing
  # libc++ BMIs. Clang consequently rejects libc++'s mandated module name
  # `std`; disable that compiler diagnostic only for libc++'s module sources.
  set_property(SOURCE ${_libcxx_std_module_sources}
      APPEND PROPERTY COMPILE_OPTIONS
      -Wno-reserved-module-identifier
  )
endfunction()
