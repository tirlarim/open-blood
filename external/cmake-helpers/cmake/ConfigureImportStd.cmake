# Configure CMake's import-std support for the selected LLVM keg on macOS, the
# selected /usr/lib/llvm-<major> installation on Linux, or MSVC on Windows.

include("${CMAKE_CURRENT_LIST_DIR}/LinuxLlvm.cmake")

# CMake 4.5 provides import std natively; CMake 4.4 needs its experimental gate.
macro(prepare_import_std_gate)
  if(CMAKE_VERSION VERSION_LESS 4.4)
    message(FATAL_ERROR "CMake 4.4 or newer is required.")
  elseif(CMAKE_VERSION VERSION_LESS 4.5)
    set(CMAKE_EXPERIMENTAL_CXX_IMPORT_STD "f35a9ac6-8463-4d38-8eec-5d6008153e7d" CACHE STRING
        "CMake experimental import std activation gate" FORCE)
    list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES CMAKE_EXPERIMENTAL_CXX_IMPORT_STD)
  endif()
endmacro()

# MSVC provides the std module with its STL; only the CMake gate is needed.
macro(msvc_prepare_import_std)
  prepare_import_std_gate()
endmacro()

macro(clang_prepare_import_std)
  prepare_import_std_gate()
  set(CMAKE_CXX_STANDARD_LIBRARY "libc++" CACHE STRING "" FORCE)

  if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
    linux_llvm_select_prefix()
    set(_libcxx_modules_json "${LLVM_PREFIX}/lib/libc++.modules.json")
  else()
    find_program(_brew_executable NAMES brew REQUIRED)
    if(BREW_LLVM_CHANNEL STREQUAL "head")
      set(_llvm_formula "tirlarim/llvm-trunk/llvm-trunk")
      set(_llvm_keg_pattern "HEAD*")
    else()
      set(_llvm_formula "llvm")
      set(_llvm_keg_pattern "[0-9]*")
    endif()
    execute_process(
        COMMAND "${_brew_executable}" --cellar "${_llvm_formula}"
        OUTPUT_VARIABLE _selected_llvm_cellar
        OUTPUT_STRIP_TRAILING_WHITESPACE
        RESULT_VARIABLE _selected_llvm_result
    )
    if(NOT _selected_llvm_result EQUAL 0 OR NOT IS_DIRECTORY "${_selected_llvm_cellar}")
      message(FATAL_ERROR
          "The selected LLVM channel '${BREW_LLVM_CHANNEL}' is not installed "
          "(formula ${_llvm_formula}).")
    endif()
    file(GLOB _selected_llvm_kegs LIST_DIRECTORIES true
        "${_selected_llvm_cellar}/${_llvm_keg_pattern}")
    list(SORT _selected_llvm_kegs COMPARE NATURAL ORDER DESCENDING)
    set(_selected_llvm_prefix "")
    foreach(_candidate IN LISTS _selected_llvm_kegs)
      if(EXISTS "${_candidate}/bin/clang++")
        set(_selected_llvm_prefix "${_candidate}")
        break()
      endif()
    endforeach()
    if(NOT _selected_llvm_prefix)
      message(FATAL_ERROR
          "No usable LLVM keg was found below ${_selected_llvm_cellar}.")
    endif()

    set(LLVM_PREFIX "${_selected_llvm_prefix}" CACHE PATH "Selected Homebrew LLVM keg" FORCE)
    set(CMAKE_CXX_COMPILER_ID_ARG1 "-B${LLVM_PREFIX}/lib/c++" CACHE STRING "" FORCE)
    set(_libcxx_modules_json "${LLVM_PREFIX}/lib/c++/libc++.modules.json")
  endif()
  set(CMAKE_CXX_COMPILER_CLANG_SCAN_DEPS
      "${LLVM_PREFIX}/bin/clang-scan-deps" CACHE FILEPATH "" FORCE)
  set(CMAKE_CXX_STDLIB_MODULES_JSON
      "${_libcxx_modules_json}" CACHE FILEPATH "" FORCE)

  foreach(_required_file IN ITEMS
      "${CMAKE_CXX_COMPILER_CLANG_SCAN_DEPS}"
      "${CMAKE_CXX_STDLIB_MODULES_JSON}")
    if(NOT EXISTS "${_required_file}")
      message(FATAL_ERROR
          "Selected LLVM keg is missing an import-std component: ${_required_file}")
    endif()
  endforeach()

  list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES
      BREW_LLVM_CHANNEL
      LLVM_PREFIX
      CMAKE_CXX_COMPILER_CLANG_SCAN_DEPS
      CMAKE_CXX_COMPILER_ID_ARG1
      CMAKE_CXX_STANDARD_LIBRARY
      CMAKE_CXX_STDLIB_MODULES_JSON)
endmacro()
