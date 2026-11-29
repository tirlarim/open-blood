# Configures LLVM/Clang `import std;` support for module verification: Homebrew
# LLVM on macOS, or the compiler's own libc++ installation on Linux. MSVC on
# Windows needs only the CMake gate.

macro(clang22_prepare_import_std)
  # CMake 4.5 supports import std without an experimental gate.
  if(CMAKE_VERSION VERSION_GREATER_EQUAL 4.5)
    set(_import_std_gate "")
  elseif(CMAKE_VERSION VERSION_GREATER_EQUAL 4.4)
    set(_import_std_gate "f35a9ac6-8463-4d38-8eec-5d6008153e7d")
  elseif(CMAKE_VERSION VERSION_GREATER_EQUAL 4.3)
    set(_import_std_gate "451f2fe2-a8a2-47c3-bc32-94786d8fc91b")
  elseif(CMAKE_VERSION VERSION_GREATER_EQUAL 4.2)
    set(_import_std_gate "d0edc3af-4c50-42ea-a356-e2862fe7a444")
  else()
    message(FATAL_ERROR
        "CMake ${CMAKE_VERSION} is unsupported; CMake 4.2 or newer is required.")
  endif()

  if(_import_std_gate)
    set(CMAKE_EXPERIMENTAL_CXX_IMPORT_STD "${_import_std_gate}" CACHE STRING
        "CMake experimental import std activation gate" FORCE)
    list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES CMAKE_EXPERIMENTAL_CXX_IMPORT_STD)
  endif()
  unset(_import_std_gate)

  # MSVC provides the std module with its own STL.
  if(NOT CMAKE_HOST_WIN32)
    _clang22_prepare_libcxx()
  endif()
endmacro()

macro(_clang22_prepare_libcxx)
  set(CMAKE_CXX_STANDARD_LIBRARY "libc++" CACHE STRING "" FORCE)

  if(NOT DEFINED CMAKE_CXX_COMPILER_ID_ARG1)
    if(EXISTS "/usr/local/opt/llvm/lib/c++")
      set(CMAKE_CXX_COMPILER_ID_ARG1 "-B/usr/local/opt/llvm/lib/c++")
    elseif(EXISTS "/opt/homebrew/opt/llvm/lib/c++")
      set(CMAKE_CXX_COMPILER_ID_ARG1 "-B/opt/homebrew/opt/llvm/lib/c++")
    endif()
  endif()

  if(NOT CMAKE_CXX_COMPILER_CLANG_SCAN_DEPS OR NOT CMAKE_CXX_STDLIB_MODULES_JSON)
    find_program(_brew_executable NAMES brew)
    if(_brew_executable)
      execute_process(
        COMMAND "${_brew_executable}" --prefix llvm
        OUTPUT_VARIABLE _brew_llvm_prefix
        OUTPUT_STRIP_TRAILING_WHITESPACE
        RESULT_VARIABLE _brew_prefix_result
      )
      if(_brew_prefix_result EQUAL 0 AND _brew_llvm_prefix)
        if(NOT CMAKE_CXX_COMPILER_CLANG_SCAN_DEPS)
          set(_clang_scan_deps_candidate "${_brew_llvm_prefix}/bin/clang-scan-deps")
          if(EXISTS "${_clang_scan_deps_candidate}")
            set(CMAKE_CXX_COMPILER_CLANG_SCAN_DEPS "${_clang_scan_deps_candidate}" CACHE FILEPATH "" FORCE)
          endif()
        endif()
        if(NOT CMAKE_CXX_STDLIB_MODULES_JSON)
          set(_stdlib_modules_candidate "${_brew_llvm_prefix}/lib/c++/libc++.modules.json")
          if(EXISTS "${_stdlib_modules_candidate}")
            set(CMAKE_CXX_STDLIB_MODULES_JSON "${_stdlib_modules_candidate}" CACHE FILEPATH "" FORCE)
          endif()
        endif()
      endif()
    endif()
  endif()

  list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES
    CMAKE_CXX_COMPILER_CLANG_SCAN_DEPS
    CMAKE_CXX_COMPILER_ID_ARG1
    CMAKE_CXX_STANDARD_LIBRARY
    CMAKE_CXX_STDLIB_MODULES_JSON
  )
endmacro()

function(clang22_finish_import_std_setup)
  if(MSVC)
    return()
  endif()
  if(NOT CMAKE_CXX_COMPILER_CLANG_SCAN_DEPS)
    get_filename_component(_compiler_bin_dir "${CMAKE_CXX_COMPILER}" DIRECTORY)
    find_program(_clang_scan_deps NAMES clang-scan-deps HINTS "${_compiler_bin_dir}")
    if(_clang_scan_deps)
      set(CMAKE_CXX_COMPILER_CLANG_SCAN_DEPS "${_clang_scan_deps}" CACHE FILEPATH "" FORCE)
    endif()
  endif()

  if(CMAKE_CXX_STDLIB_MODULES_JSON)
    return()
  endif()

  execute_process(
    COMMAND "${CMAKE_CXX_COMPILER}" -print-file-name=libc++.modules.json
    OUTPUT_VARIABLE _stdlib_modules_json
    OUTPUT_STRIP_TRAILING_WHITESPACE
    RESULT_VARIABLE _print_file_name_result
  )
  if(_print_file_name_result EQUAL 0 AND IS_ABSOLUTE "${_stdlib_modules_json}" AND EXISTS "${_stdlib_modules_json}")
    set(CMAKE_CXX_STDLIB_MODULES_JSON "${_stdlib_modules_json}" CACHE FILEPATH "" FORCE)
    return()
  endif()

  get_filename_component(_compiler_bin_dir "${CMAKE_CXX_COMPILER}" DIRECTORY)
  get_filename_component(_llvm_root "${_compiler_bin_dir}/.." ABSOLUTE)
  set(_compiler_relative_modules_json "${_llvm_root}/lib/c++/libc++.modules.json")
  if(EXISTS "${_compiler_relative_modules_json}")
    set(CMAKE_CXX_STDLIB_MODULES_JSON "${_compiler_relative_modules_json}" CACHE FILEPATH "" FORCE)
    return()
  endif()

  message(FATAL_ERROR "Could not locate libc++.modules.json for import std support.")
endfunction()
