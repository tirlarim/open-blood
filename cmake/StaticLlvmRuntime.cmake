# Links the C++ runtime of the selected LLVM installation statically.
#
# The LLVM toolchain links its libc++, libc++abi, and libunwind shared
# libraries from the Homebrew keg on macOS or /usr/lib/llvm-<major> on Linux.
# A copied CLI or a distributed app would then fail to start without that exact
# installation. The static archives keep each executable self-contained. The
# system unwinder handles unwinding: libunwind in libSystem on macOS and
# libgcc_s on Linux.

function(open_blood_llvm_runtime_archives out_var)
  if(APPLE)
    set(_directory "${LLVM_PREFIX}/lib/c++")
  else()
    set(_directory "${LLVM_PREFIX}/lib")
  endif()
  set(${out_var} "${_directory}/libc++.a" "${_directory}/libc++abi.a" PARENT_SCOPE)
endfunction()

function(open_blood_link_llvm_runtime_statically)
  open_blood_llvm_runtime_archives(_archives)
  foreach(_archive IN LISTS _archives)
    if(NOT EXISTS "${_archive}")
      message(FATAL_ERROR "The selected LLVM installation has no static C++ runtime: ${_archive}")
    endif()
  endforeach()

  foreach(_kind IN ITEMS EXE SHARED MODULE)
    separate_arguments(_flags NATIVE_COMMAND "${CMAKE_${_kind}_LINKER_FLAGS}")
    list(FILTER _flags EXCLUDE REGEX "^-L.*/lib/(c\\+\\+|unwind)$")
    list(FILTER _flags EXCLUDE REGEX "^-L${LLVM_PREFIX}/lib$")
    list(FILTER _flags EXCLUDE REGEX "^-l(c\\+\\+|c\\+\\+abi|unwind)$")
    list(REMOVE_ITEM _flags -nostdlib++)
    list(PREPEND _flags -nostdlib++)
    list(APPEND _flags ${_archives})
    if(APPLE AND _kind STREQUAL "EXE")
      # System frameworks load Apple's libc++. If an executable exported its weak
      # libc++ definitions, dyld would coalesce them with Apple's copies and mix
      # the two runtimes. Executables need no exports beyond their Mach-O header.
      list(APPEND _flags "-Wl,-exported_symbol,__mh_execute_header")
    endif()
    list(JOIN _flags " " _flags)
    set(CMAKE_${_kind}_LINKER_FLAGS "${_flags}" PARENT_SCOPE)
  endforeach()

  # The binaries no longer load shared libraries from the LLVM installation.
  set(CMAKE_BUILD_RPATH "" PARENT_SCOPE)
  set(CMAKE_INSTALL_RPATH "" PARENT_SCOPE)
endfunction()

# Languages enabled after the switch detect the archives as implicit link
# libraries. Mixed C++ and Objective-C++ targets would then link them twice.
function(open_blood_drop_llvm_runtime_implicit_libraries lang)
  set(_libraries "${CMAKE_${lang}_IMPLICIT_LINK_LIBRARIES}")
  open_blood_llvm_runtime_archives(_archives)
  list(REMOVE_ITEM _libraries ${_archives})
  set(CMAKE_${lang}_IMPLICIT_LINK_LIBRARIES "${_libraries}" PARENT_SCOPE)
endfunction()
