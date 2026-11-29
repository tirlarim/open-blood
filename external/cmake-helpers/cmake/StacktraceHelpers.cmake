#[[
apply_target_flags_for_stacktrace(<target>)

Purpose:
  Applies project default warning/optimization policy and adds stacktrace-friendly
  compiler/linker flags for better symbolization quality.

What it does:
  1) Calls `apply_target_flags(<target>)` from `cmake/TargetFlags.cmake`.
  2) Adds compile options:
     - `-fno-omit-frame-pointer` (Debug/RelWithDebInfo on Clang/GCC):
       Keeps frame pointers so unwinders/backtrace libraries can walk stacks
       reliably, especially in optimized code.
     - `-g3` (Debug/RelWithDebInfo):
       Emits rich debug info for source/line symbolization.
  3) Adds link options:
     - `-rdynamic` (non-MSVC, non-Darwin):
       Exports more symbols from the executable so runtime symbol lookup can
       recover function names from addresses.

Usage:
  add_executable(my_app ...)
  apply_target_flags_for_stacktrace(my_app)
]]
function(apply_target_flags_for_stacktrace target_name)
  get_target_property(_target_type ${target_name} TYPE)
  if(_target_type STREQUAL "INTERFACE_LIBRARY")
    set(_target_scope INTERFACE)
  else()
    set(_target_scope PRIVATE)
  endif()

  apply_target_flags(${target_name})

  target_compile_options(${target_name} ${_target_scope}
      $<$<AND:$<CXX_COMPILER_ID:AppleClang,Clang,GNU>,$<OR:$<CONFIG:Debug>,$<CONFIG:RelWithDebInfo>>>:-fno-omit-frame-pointer> # -fno-limit-debug-info
      $<$<AND:$<NOT:$<CXX_COMPILER_ID:MSVC>>,$<OR:$<CONFIG:Debug>,$<CONFIG:RelWithDebInfo>>>:-g3>
  )

  target_link_options(${target_name} ${_target_scope}
      $<$<AND:$<NOT:$<CXX_COMPILER_ID:MSVC>>,$<NOT:$<PLATFORM_ID:Darwin>>>:-rdynamic>
  )
endfunction()

#[[
generate_dSYM(<target>)

Purpose:
  Generates a `.dSYM` bundle for a target on macOS after link step.

What it does:
  - On `APPLE` and for `Debug`/`RelWithDebInfo`, finds `dsymutil`.
  - If found, adds a `POST_BUILD` command:
      dsymutil <path-to-target-binary>
  - This produces debug symbol files used by Boost.Stacktrace/libbacktrace to map
    addresses to source file and line.

Notes:
  - No-op on non-macOS platforms.
  - If `dsymutil` is unavailable, build remains valid; only file:line quality may
    be reduced.

Usage:
  add_executable(my_app ...)
  generate_dSYM(my_app)
]]
function(generate_dSYM target_name)
  if(APPLE AND (CMAKE_BUILD_TYPE STREQUAL "Debug" OR CMAKE_BUILD_TYPE STREQUAL "RelWithDebInfo"))
    find_program(DSYMUTIL_EXECUTABLE dsymutil)
    if(DSYMUTIL_EXECUTABLE)
      add_custom_command(TARGET ${target_name} POST_BUILD
          COMMAND ${DSYMUTIL_EXECUTABLE} $<TARGET_FILE:${target_name}>
          COMMENT "Generating dSYM for stacktrace file:line resolution"
          VERBATIM
      )
    endif()
  endif()
endfunction()
