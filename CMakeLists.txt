cmake_minimum_required(VERSION 4.4 FATAL_ERROR)

set(CMAKE_CXX_EXTENSIONS ON)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_CXX_STANDARD 26 CACHE STRING "" FORCE)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

list(APPEND CMAKE_MODULE_PATH
    "${CMAKE_CURRENT_SOURCE_DIR}/external/cmake-helpers/cmake"
)

project(open_blood LANGUAGES CXX)

if(NOT APPLE)
  message(FATAL_ERROR "The engine currently uses the macOS IOKit USB and HID APIs.")
endif()
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
option(VERBOSE_LINKAGE_WARNINGS "Show noisy Homebrew LLVM linkage warnings during local builds." OFF)

include(TargetFlags)
include(StacktraceHelpers)
include(ClangTimeTrace)
include(ClangProjectSetup)

if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
  clang_enforce_homebrew_llvm()
  clang_configure_linker()
endif()
if(APPLE AND VERBOSE_LINKAGE_WARNINGS)
  foreach(_rpath IN LISTS CMAKE_BUILD_RPATH)
    add_link_options("-Wl,-rpath,${_rpath}")
  endforeach()
endif()

apply_global_cxx_cpu_tuning_flags()

set(SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src")
set(PCH_HEADER "${SRC_DIR}/pch.h")
find_package(types CONFIG REQUIRED)
find_package(logger CONFIG REQUIRED)
find_package(random CONFIG REQUIRED)
find_package(traitify CONFIG REQUIRED)
find_package(backtrace CONFIG REQUIRED)
find_package(fmt CONFIG REQUIRED)
find_package(absl CONFIG REQUIRED)
find_package(CLI11 CONFIG REQUIRED)
find_library(IOKIT_FRAMEWORK IOKit REQUIRED)
find_library(COREFOUNDATION_FRAMEWORK CoreFoundation REQUIRED)

add_library(bloody_a70_engine STATIC src/device/Status.cpp)
target_compile_features(bloody_a70_engine PUBLIC cxx_std_26)
target_include_directories(bloody_a70_engine PUBLIC "${SRC_DIR}")
target_precompile_headers(bloody_a70_engine PRIVATE "${PCH_HEADER}")
target_link_libraries(bloody_a70_engine
    PUBLIC
    tlr::types
    tlr::logger
    tlr::random
    tlr::traitify
    tlr::backtrace
    absl::flat_hash_map
    absl::flat_hash_set
    absl::strings
    fmt::fmt
    PRIVATE
    "${IOKIT_FRAMEWORK}"
    "${COREFOUNDATION_FRAMEWORK}"
)
apply_target_flags_for_stacktrace(bloody_a70_engine)
enable_clang_time_trace(bloody_a70_engine)

add_executable(bloody-a70 src/main.cpp src/App.cpp)
target_compile_features(bloody-a70 PRIVATE cxx_std_26)
target_precompile_headers(bloody-a70 PRIVATE "${PCH_HEADER}")
target_link_libraries(bloody-a70 PRIVATE bloody_a70_engine CLI11::CLI11)
apply_target_flags_for_stacktrace(bloody-a70)
generate_dSYM(bloody-a70)

include(CTest)
if(BUILD_TESTING)
  add_test(NAME cli-help COMMAND bloody-a70 --help)
  set_tests_properties(cli-help PROPERTIES PASS_REGULAR_EXPRESSION "bloody-a70.*SUBCOMMAND")
  add_test(NAME cli-status COMMAND bloody-a70 status)
  add_test(NAME cli-rejects-unknown-command
           COMMAND "${CMAKE_COMMAND}" -DCLI=$<TARGET_FILE:bloody-a70>
                   -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/UnknownCommand.cmake")
endif()
