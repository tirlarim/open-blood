cmake_minimum_required(VERSION 4.2 FATAL_ERROR)

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/ConfigureImportStd.cmake")
clang22_prepare_import_std()

project(tlr VERSION 2.1.4 LANGUAGES CXX)

clang22_finish_import_std_setup()

if(WIN32)
  if(NOT MSVC)
    message(FATAL_ERROR "The tlr named module requires MSVC on Windows.")
  endif()
elseif(NOT (APPLE OR CMAKE_SYSTEM_NAME STREQUAL "Linux") OR NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
  message(FATAL_ERROR "The tlr named module requires macOS or Linux and LLVM Clang.")
endif()

# CMake knows no C++26 mode for MSVC; C++23 selects /std:c++latest.
if(MSVC)
  set(TLR_CXX_STANDARD_FEATURE cxx_std_23)
else()
  set(TLR_CXX_STANDARD_FEATURE cxx_std_26)
endif()

find_package(types CONFIG REQUIRED)
find_package(traitify CONFIG REQUIRED)
find_package(backtrace CONFIG REQUIRED)
find_package(logger CONFIG REQUIRED)
find_package(random CONFIG REQUIRED)
find_package(hello CONFIG REQUIRED)
find_package(Python3 COMPONENTS Interpreter REQUIRED)

add_library(tlr STATIC)
target_compile_features(tlr PUBLIC ${TLR_CXX_STANDARD_FEATURE})
set_property(TARGET tlr PROPERTY CXX_SCAN_FOR_MODULES ON)

option(
  TLR_ENABLE_UNQUALIFIED_API
  "Make namespace tlr available to unqualified lookup after import tlr"
  OFF
)
if(TLR_ENABLE_UNQUALIFIED_API)
  target_compile_definitions(tlr PRIVATE TLR_ENABLE_UNQUALIFIED_API=1)
endif()

target_sources(tlr PUBLIC
  FILE_SET cxxmods TYPE CXX_MODULES
  BASE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/modules"
  FILES "${CMAKE_CURRENT_SOURCE_DIR}/modules/tlr.ixx"
)

target_link_libraries(tlr PUBLIC
  tlr::types
  tlr::traitify
  tlr::backtrace
  tlr::logger
  tlr::random
  tlr::hello
)

if(NOT DEFINED VCPKG_INSTALLED_DIR OR NOT DEFINED VCPKG_TARGET_TRIPLET)
  message(FATAL_ERROR "tlr must be configured through the vcpkg toolchain.")
endif()

set(TLR_EXPORT_GENERATOR "${CMAKE_CURRENT_SOURCE_DIR}/tools/generate_module_exports.py")
set(TLR_VCPKG_INCLUDE_DIR "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/include")

add_custom_target(tlr_regenerate_module_exports
  COMMAND
    "${Python3_EXECUTABLE}" "${TLR_EXPORT_GENERATOR}"
    --clang "${CMAKE_CXX_COMPILER}"
    --include-root "${TLR_VCPKG_INCLUDE_DIR}"
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
  COMMENT "Regenerating the tlr named-module export list"
  VERBATIM
)

add_custom_target(tlr_check_module_exports
  COMMAND
    "${Python3_EXECUTABLE}" "${TLR_EXPORT_GENERATOR}"
    --clang "${CMAKE_CXX_COMPILER}"
    --include-root "${TLR_VCPKG_INCLUDE_DIR}"
    --check
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
  COMMENT "Checking the tlr named-module export list"
  VERBATIM
)

add_executable(tlr_module_smoke EXCLUDE_FROM_ALL "${CMAKE_CURRENT_SOURCE_DIR}/tests/ModuleSmoke.cpp")
target_compile_features(tlr_module_smoke PRIVATE ${TLR_CXX_STANDARD_FEATURE})
set_property(TARGET tlr_module_smoke PROPERTY CXX_SCAN_FOR_MODULES ON)
set_property(TARGET tlr_module_smoke PROPERTY CXX_MODULE_STD ON)
target_link_libraries(tlr_module_smoke PRIVATE tlr)

add_custom_target(tlr_test_modules
  COMMAND "$<TARGET_FILE:tlr_module_smoke>"
  DEPENDS tlr_module_smoke tlr_check_module_exports
  COMMENT "Running the tlr named-module smoke test"
  VERBATIM
)

include(CMakePackageConfigHelpers)
write_basic_package_version_file(
  "${CMAKE_CURRENT_BINARY_DIR}/tlrConfigVersion.cmake"
  VERSION "${PROJECT_VERSION}"
  COMPATIBILITY SameMajorVersion
)
configure_package_config_file(
  "${CMAKE_CURRENT_SOURCE_DIR}/cmake/tlrConfig.cmake.in"
  "${CMAKE_CURRENT_BINARY_DIR}/tlrConfig.cmake"
  INSTALL_DESTINATION share/tlr
)

install(TARGETS tlr EXPORT tlrTargets
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION bin
  FILE_SET cxxmods DESTINATION share/tlr/modules
  CXX_MODULES_BMI DESTINATION ""
)

install(EXPORT tlrTargets
  FILE tlrTargets.cmake
  NAMESPACE tlr::
  DESTINATION share/tlr
  CXX_MODULES_DIRECTORY cxx-modules
)

install(FILES
  "${CMAKE_CURRENT_BINARY_DIR}/tlrConfig.cmake"
  "${CMAKE_CURRENT_BINARY_DIR}/tlrConfigVersion.cmake"
  DESTINATION share/tlr
)

install(FILES
  "${CMAKE_CURRENT_SOURCE_DIR}/modules/generated/TlrExports.inc"
  DESTINATION share/tlr/modules/generated
)
