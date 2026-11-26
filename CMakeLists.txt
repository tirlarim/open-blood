cmake_minimum_required(VERSION 4.4 FATAL_ERROR)

set(CMAKE_CXX_EXTENSIONS ON)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

list(APPEND CMAKE_MODULE_PATH
    "${CMAKE_CURRENT_SOURCE_DIR}/external/cmake-helpers/cmake"
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake"
)

if(CMAKE_HOST_APPLE AND NOT CMAKE_OSX_DEPLOYMENT_TARGET)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "14.0")
endif()

project(open_blood LANGUAGES CXX)

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC" AND NOT "cxx_std_26" IN_LIST CMAKE_CXX_COMPILE_FEATURES)
  set(CMAKE_CXX_STANDARD 23)
else()
  set(CMAKE_CXX_STANDARD 26)
endif()
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
option(VERBOSE_LINKAGE_WARNINGS "Show noisy Homebrew LLVM linkage warnings during local builds." OFF)

include(TargetFlags)
include(StacktraceHelpers)
include(ClangTimeTrace)
include(ClangProjectSetup)

if(APPLE AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
  clang_enforce_homebrew_llvm()
  clang_configure_linker()
endif()
if(APPLE AND VERBOSE_LINKAGE_WARNINGS)
  foreach(_rpath IN LISTS CMAKE_BUILD_RPATH)
    add_link_options("-Wl,-rpath,${_rpath}")
  endforeach()
endif()

if(APPLE)
  apply_global_cxx_cpu_tuning_flags()
endif()

set(SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src")
set(PCH_HEADER "${SRC_DIR}/pch.h")
find_package(types CONFIG REQUIRED)
find_package(logger CONFIG REQUIRED)
find_package(random CONFIG REQUIRED)
find_package(traitify CONFIG REQUIRED)
find_package(backtrace CONFIG REQUIRED)
find_package(fmt CONFIG REQUIRED)
find_package(absl CONFIG REQUIRED)
find_package(hidapi 0.15 CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)

add_library(open_blood_core STATIC
    src/core/device/ButtonAssignments.cpp
    src/core/device/ClickProgramming.cpp
    src/core/device/CpiProfile.cpp
    src/core/device/DeviceCatalog.cpp
    src/core/device/HidDevice.cpp
    src/core/device/KeyResponse.cpp
    src/core/device/Lighting.cpp
    src/core/device/ProfileRecord.cpp
    src/core/device/ReportingRate.cpp
    src/core/device/SensorCalibration.cpp
    src/platform/hidapi/HidConnection.cpp
    src/platform/LogLocation.cpp
)
target_compile_features(open_blood_core PUBLIC cxx_std_${CMAKE_CXX_STANDARD})
target_include_directories(open_blood_core PUBLIC "${SRC_DIR}")
target_precompile_headers(open_blood_core PRIVATE "${PCH_HEADER}")
target_link_libraries(open_blood_core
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
    absl::cleanup
    nlohmann_json::nlohmann_json
    "$<IF:$<PLATFORM_ID:Linux>,hidapi::hidraw,hidapi::hidapi>"
)
if(APPLE)
  apply_target_flags_for_stacktrace(open_blood_core)
endif()
if(WIN32)
  target_compile_definitions(open_blood_core PRIVATE NOMINMAX)
endif()
enable_clang_time_trace(open_blood_core)

if(NOT APPLE)
  message(STATUS "Building open_blood_core. Device discovery, recovery image loading, and the CLI currently require macOS.")
  return()
endif()

find_package(CLI11 CONFIG REQUIRED)
find_library(IOKIT_FRAMEWORK IOKit REQUIRED)
find_library(COREFOUNDATION_FRAMEWORK CoreFoundation REQUIRED)

# Compile the catalogs and the firmware images they reference into the engine,
# so the CLI and the XPC service do not depend on files beside them.
include(EmbedAssets)
include(BundledResources)
set(RESOURCES_DIR "${CMAKE_CURRENT_SOURCE_DIR}/resources")
open_blood_bundled_resources(bundled_resources "${RESOURCES_DIR}")
embed_binary_assets(embedded_resource_sources "${RESOURCES_DIR}" ${bundled_resources})
generate_embedded_asset_index(embedded_resource_header embedded_resource_index "${RESOURCES_DIR}")
get_filename_component(embedded_resource_include "${embedded_resource_header}" DIRECTORY)

add_library(open_blood_engine STATIC
    src/core/application/Status.cpp
    src/core/device/FirmwareRecovery.cpp
    src/platform/macos/DeviceCatalogResources.cpp
    src/platform/macos/DeviceLock.cpp
    ${embedded_resource_sources}
    "${embedded_resource_index}"
)
target_include_directories(open_blood_engine PRIVATE "${embedded_resource_include}")
target_precompile_headers(open_blood_engine PRIVATE "${PCH_HEADER}")
target_link_libraries(open_blood_engine
    PUBLIC
    open_blood_core
    PRIVATE
    hidapi::hidapi
    "${IOKIT_FRAMEWORK}"
    "${COREFOUNDATION_FRAMEWORK}"
)
apply_target_flags_for_stacktrace(open_blood_engine)
enable_clang_time_trace(open_blood_engine)

add_executable(bloody
    src/interface/cli/App.cpp
    src/interface/cli/CommandLine.cpp
    src/interface/cli/CpiProfileOutput.cpp
    src/interface/cli/main.cpp
)
target_compile_features(bloody PRIVATE cxx_std_26)
target_precompile_headers(bloody PRIVATE "${PCH_HEADER}")
target_link_libraries(bloody PRIVATE open_blood_engine CLI11::CLI11 absl::cleanup)
apply_target_flags_for_stacktrace(bloody)
generate_dSYM(bloody)


enable_language(OBJCXX)
add_subdirectory(src/platform/macos/xpc)
enable_language(Swift)
add_subdirectory(src/interface/gui/macos)

include(CTest)
if(BUILD_TESTING)
  add_subdirectory(tests)
endif()
