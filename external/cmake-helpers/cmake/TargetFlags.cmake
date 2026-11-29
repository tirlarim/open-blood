# Per-target compile flags. No LTO here—toolchains handle it project-wide.
include(CheckCXXCompilerFlag)
include("${CMAKE_CURRENT_LIST_DIR}/CpuTuningFlags.cmake")

function(filter_supported_cxx_flags out_var)
  set(_ok "")
  foreach(_f IN LISTS ARGN)
    string(MAKE_C_IDENTIFIER "${_f}" _id)
    set(_cache "HAVE_CXX_FLAG_${_id}")
    check_cxx_compiler_flag("${_f}" ${_cache})
    if(${_cache})
      list(APPEND _ok "${_f}")
    else()
      message(STATUS "Skipping unsupported C++ flag: ${_f}")
    endif()
  endforeach()
  set(${out_var} "${_ok}" PARENT_SCOPE)
endfunction()

function(apply_global_cxx_cpu_tuning_flags)
  if(MSVC)
    return()
  endif()

  set(_updated_cxx_flags "${CMAKE_CXX_FLAGS}")
  # Remove flags recorded by older builds before this helper was renamed from
  # arch flags to CPU tuning flags.
  foreach(_flag IN LISTS PROJECT_GLOBAL_CXX_ARCH_FLAGS PROJECT_GLOBAL_CXX_CPU_TUNING_FLAGS)
    string(REPLACE " ${_flag} " " " _updated_cxx_flags " ${_updated_cxx_flags} ")
    string(STRIP "${_updated_cxx_flags}" _updated_cxx_flags)
  endforeach()
  set(CMAKE_CXX_FLAGS "${_updated_cxx_flags}" CACHE STRING "Flags used by the C++ compiler" FORCE)
  unset(PROJECT_GLOBAL_CXX_ARCH_FLAGS CACHE)

  compute_cpu_tuning_flags(CPU_TUNING_FLAGS_RAW)
  filter_supported_cxx_flags(CPU_TUNING_FLAGS ${CPU_TUNING_FLAGS_RAW})

  foreach(_flag IN LISTS CPU_TUNING_FLAGS)
    string(FIND " ${_updated_cxx_flags} " " ${_flag} " _flag_index)
    if(_flag_index EQUAL -1)
      string(APPEND _updated_cxx_flags " ${_flag}")
    endif()
  endforeach()
  string(STRIP "${_updated_cxx_flags}" _updated_cxx_flags)
  set(CMAKE_CXX_FLAGS "${_updated_cxx_flags}" CACHE STRING "Flags used by the C++ compiler" FORCE)
  set(PROJECT_GLOBAL_CXX_CPU_TUNING_FLAGS "${CPU_TUNING_FLAGS}" CACHE INTERNAL "Project-wide C++ CPU tuning flags")

  message(STATUS "apply_global_cxx_cpu_tuning_flags: tune=[${CPU_TUNING_FLAGS}]")
endfunction()

function(enable_objc_arc target)
  if(NOT TARGET ${target})
    message(FATAL_ERROR "enable_objc_arc: target '${target}' does not exist")
  endif()
  set_property(TARGET ${target} PROPERTY OBJC_ARC ON)
endfunction()

function(disable_objc_arc target)
  if(NOT TARGET ${target})
    message(FATAL_ERROR "disable_objc_arc: target '${target}' does not exist")
  endif()
  set_property(TARGET ${target} PROPERTY OBJC_ARC OFF)
endfunction()

function(apply_target_flags target)
  get_target_property(_target_type ${target} TYPE)
  if(_target_type STREQUAL "INTERFACE_LIBRARY")
    set(_target_scope INTERFACE)
  else()
    set(_target_scope PRIVATE)
  endif()

  if(MSVC)
    # Warnings as errors in optimized builds, as with Clang and GCC. The
    # optimizer reports C4702 (unreachable code) inside inlined library
    # templates such as fmt, which /external:W0 cannot silence.
    target_compile_options(${target} ${_target_scope}
        /W4 /permissive- /utf-8 /Zc:__cplusplus /wd4702
        $<$<CONFIG:Release,RelWithDebInfo>:/WX>
    )
    target_compile_definitions(${target} ${_target_scope}
        $<$<CONFIG:Release>:NDEBUG>
        $<$<CONFIG:RelWithDebInfo>:NDEBUG>
        $<$<CONFIG:Debug>:DEBUG=1>
    )
    message(STATUS "apply_target_flags: ${target} msvc")
    return()
  endif()

  set(BASE_WARNINGS
      -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion
      -Wmissing-include-dirs -Wundef -Wunused -Wredundant-decls
      -Wnull-dereference -Werror=vla -Wformat=2
      -Wno-unused-parameter -Wno-missing-field-initializers
  )
  if(CMAKE_GENERATOR STREQUAL "Xcode")
    list(REMOVE_ITEM BASE_WARNINGS -Wmissing-include-dirs)
    # Xcode's PCH invocation may append a trailing "-x c++" after input files.
    # Newer AppleClang reports it as an unused command-line argument; keep
    # RelWithDebInfo Werror policy while silencing this generator-specific noise.
    list(APPEND BASE_WARNINGS -Wno-unused-command-line-argument)
  endif()
  if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    list(APPEND BASE_WARNINGS -Wlogical-op -Wduplicated-cond -Wduplicated-branches)
  endif()

  set(ALWAYS_FLAGS
      -Wunused-variable -Wno-error=unused-variable
      -Wunused-local-typedefs -Wno-error=unused-local-typedefs
  )

  get_property(_objc_arc_set TARGET ${target} PROPERTY OBJC_ARC SET)
  if(_objc_arc_set)
    get_property(_objc_arc TARGET ${target} PROPERTY OBJC_ARC)
  else()
    set(_objc_arc ON)
  endif()

  set(_objc_arc_flags "")
  if(_objc_arc)
    list(APPEND _objc_arc_flags
        $<$<COMPILE_LANGUAGE:OBJC>:-fobjc-arc>
        $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>
    )
  else()
    list(APPEND _objc_arc_flags
        $<$<COMPILE_LANGUAGE:OBJC>:-fno-objc-arc>
        $<$<COMPILE_LANGUAGE:OBJCXX>:-fno-objc-arc>
    )
  endif()

  target_compile_options(${target} ${_target_scope}
      ${BASE_WARNINGS}
      ${ALWAYS_FLAGS}
      $<$<CONFIG:Release>:-O3 -Werror>
      $<$<CONFIG:RelWithDebInfo>:-O2 -g -Werror>
      $<$<CONFIG:Debug>:-O0 -g3 -gdwarf-5 -fstandalone-debug -fno-omit-frame-pointer>
      ${_objc_arc_flags}
  )

  target_compile_definitions(${target} ${_target_scope}
      $<$<CONFIG:Release>:NDEBUG>
      $<$<CONFIG:RelWithDebInfo>:NDEBUG>
      $<$<CONFIG:Debug>:DEBUG=1>
  )

  message(STATUS "apply_target_flags: ${target} osx_arch=${CMAKE_OSX_ARCHITECTURES}")
endfunction()
