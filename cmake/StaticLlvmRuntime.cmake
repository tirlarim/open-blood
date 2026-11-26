# Links the C++ runtime of the selected Homebrew LLVM keg statically.
#
# The LLVM toolchain links its libc++, libc++abi, and libunwind dylibs from
# the keg. A copied CLI or a distributed app would then fail to start on a Mac
# without that exact keg. The static archives keep each executable
# self-contained, and the system libunwind in libSystem handles unwinding.

function(open_blood_link_llvm_runtime_statically)
  set(_libcxx "${LLVM_PREFIX}/lib/c++/libc++.a")
  set(_libcxxabi "${LLVM_PREFIX}/lib/c++/libc++abi.a")
  foreach(_archive IN ITEMS "${_libcxx}" "${_libcxxabi}")
    if(NOT EXISTS "${_archive}")
      message(FATAL_ERROR "The selected LLVM keg has no static C++ runtime: ${_archive}")
    endif()
  endforeach()

  foreach(_kind IN ITEMS EXE SHARED MODULE)
    separate_arguments(_flags NATIVE_COMMAND "${CMAKE_${_kind}_LINKER_FLAGS}")
    list(FILTER _flags EXCLUDE REGEX "^-L.*/lib/(c\\+\\+|unwind)$")
    list(FILTER _flags EXCLUDE REGEX "^-l(c\\+\\+|c\\+\\+abi|unwind)$")
    list(REMOVE_ITEM _flags -nostdlib++)
    list(PREPEND _flags -nostdlib++)
    list(APPEND _flags "${_libcxx}" "${_libcxxabi}")
    if(_kind STREQUAL "EXE")
      # System frameworks load Apple's libc++. If an executable exported its weak
      # libc++ definitions, dyld would coalesce them with Apple's copies and mix
      # the two runtimes. Executables need no exports beyond their Mach-O header.
      list(APPEND _flags "-Wl,-exported_symbol,__mh_execute_header")
    endif()
    list(JOIN _flags " " _flags)
    set(CMAKE_${_kind}_LINKER_FLAGS "${_flags}" PARENT_SCOPE)
  endforeach()

  # The binaries no longer load dylibs from the keg.
  set(CMAKE_BUILD_RPATH "" PARENT_SCOPE)
  set(CMAKE_INSTALL_RPATH "" PARENT_SCOPE)
endfunction()

# Languages enabled after the switch detect the archives as implicit link
# libraries. Mixed C++ and Objective-C++ targets would then link them twice.
function(open_blood_drop_llvm_runtime_implicit_libraries lang)
  set(_libraries "${CMAKE_${lang}_IMPLICIT_LINK_LIBRARIES}")
  list(REMOVE_ITEM _libraries "${LLVM_PREFIX}/lib/c++/libc++.a" "${LLVM_PREFIX}/lib/c++/libc++abi.a")
  set(CMAKE_${lang}_IMPLICIT_LINK_LIBRARIES "${_libraries}" PARENT_SCOPE)
endfunction()
