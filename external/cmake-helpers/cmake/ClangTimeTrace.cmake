function(enable_clang_time_trace)
  foreach(target_name IN LISTS ARGN)
    if(NOT TARGET "${target_name}")
      message(FATAL_ERROR "enable_clang_time_trace: target '${target_name}' does not exist")
    endif()

    get_target_property(target_type "${target_name}" TYPE)
    if(NOT target_type)
      message(FATAL_ERROR "enable_clang_time_trace: failed to read TYPE for target '${target_name}'")
    endif()
    if(target_type STREQUAL "INTERFACE_LIBRARY" OR target_type STREQUAL "UTILITY")
      message(STATUS "Clang time trace: skipping target '${target_name}' of type ${target_type}")
      continue()
    endif()

    target_compile_options("${target_name}" PRIVATE
        $<$<COMPILE_LANG_AND_ID:C,Clang,AppleClang>:-ftime-trace>
        $<$<COMPILE_LANG_AND_ID:CXX,Clang,AppleClang>:-ftime-trace>
        $<$<COMPILE_LANG_AND_ID:OBJCXX,Clang,AppleClang>:-ftime-trace>
    )
    message(STATUS "Clang time trace: enabled for target '${target_name}'")
  endforeach()
endfunction()
