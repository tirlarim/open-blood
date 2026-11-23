cmake_minimum_required(VERSION 4.4 FATAL_ERROR)

set(CMAKE_CXX_EXTENSIONS ON)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_CXX_STANDARD 26 CACHE STRING "" FORCE)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

list(APPEND CMAKE_MODULE_PATH
    "${CMAKE_CURRENT_SOURCE_DIR}/external/cmake-helpers/cmake"
)

project(bloody_a70 LANGUAGES CXX)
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
set(MAIN_SOURCE "${SRC_DIR}/main.cpp")

file(GLOB_RECURSE PROJECT_CORE_SOURCES CONFIGURE_DEPENDS
    "${SRC_DIR}/*.cpp"
    "${SRC_DIR}/*.h"
    "${SRC_DIR}/*.hpp"
)
list(REMOVE_ITEM PROJECT_CORE_SOURCES "${MAIN_SOURCE}")

find_package(types CONFIG REQUIRED)
find_package(logger CONFIG REQUIRED)
find_package(random CONFIG REQUIRED)
find_package(traitify CONFIG REQUIRED)
find_package(backtrace CONFIG REQUIRED)
find_package(fmt CONFIG REQUIRED)
find_package(absl CONFIG REQUIRED)

add_library(project_core STATIC)
target_compile_features(project_core PUBLIC cxx_std_26)
target_sources(project_core PRIVATE ${PROJECT_CORE_SOURCES})
target_include_directories(project_core PUBLIC "${SRC_DIR}")
target_precompile_headers(project_core PRIVATE "${PCH_HEADER}")
target_link_libraries(project_core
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
)
apply_target_flags_for_stacktrace(project_core)
enable_clang_time_trace(project_core)

add_executable(${PROJECT_NAME} "${MAIN_SOURCE}")
target_compile_features(${PROJECT_NAME} PRIVATE cxx_std_26)
target_precompile_headers(${PROJECT_NAME} PRIVATE "${PCH_HEADER}")
target_link_libraries(${PROJECT_NAME} PRIVATE project_core)
apply_target_flags_for_stacktrace(${PROJECT_NAME})

include(CTest)
if(BUILD_TESTING)
  add_test(NAME app-startup COMMAND ${PROJECT_NAME})
  set_tests_properties(app-startup PROPERTIES TIMEOUT 30)
endif()
