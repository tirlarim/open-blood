# Selects one LLVM installation on Linux for the compiler, libc++ and import std.
#
# Distribution and apt.llvm.org packages install each release under
# /usr/lib/llvm-<major>. LINUX_LLVM_VERSION selects a major version; when it is
# empty, the newest installation that provides clang++ and libc++ is used.

function(linux_llvm_select_prefix)
  if(DEFINED LLVM_PREFIX AND EXISTS "${LLVM_PREFIX}/bin/clang++")
    return()
  endif()

  if(NOT DEFINED LINUX_LLVM_VERSION AND DEFINED ENV{LINUX_LLVM_VERSION})
    set(LINUX_LLVM_VERSION "$ENV{LINUX_LLVM_VERSION}")
  endif()
  set(LINUX_LLVM_VERSION "${LINUX_LLVM_VERSION}" CACHE STRING
      "LLVM major version under /usr/lib/llvm-<version>; empty selects the newest")

  if(LINUX_LLVM_VERSION)
    set(_candidates "/usr/lib/llvm-${LINUX_LLVM_VERSION}")
  else()
    file(GLOB _candidates LIST_DIRECTORIES true "/usr/lib/llvm-[0-9]*")
    list(SORT _candidates COMPARE NATURAL ORDER DESCENDING)
  endif()

  set(_prefix "")
  foreach(_candidate IN LISTS _candidates)
    if(EXISTS "${_candidate}/bin/clang++" AND EXISTS "${_candidate}/include/c++/v1/version")
      set(_prefix "${_candidate}")
      break()
    endif()
  endforeach()
  if(NOT _prefix)
    message(FATAL_ERROR
        "No LLVM installation with libc++ was found under /usr/lib/llvm-${LINUX_LLVM_VERSION}*. "
        "Install clang-<N>, clang-tools-<N>, lld-<N>, libc++-<N>-dev and libc++abi-<N>-dev "
        "from apt.llvm.org.")
  endif()
  set(LLVM_PREFIX "${_prefix}" CACHE PATH "Selected Linux LLVM installation" FORCE)
endfunction()
