execute_process(
    COMMAND xcrun --sdk macosx --show-sdk-path
    OUTPUT_VARIABLE _vcpkg_active_macos_sdk
    OUTPUT_STRIP_TRAILING_WHITESPACE
    COMMAND_ERROR_IS_FATAL ANY
)
if(NOT IS_DIRECTORY "${_vcpkg_active_macos_sdk}")
  message(FATAL_ERROR "Could not resolve the active macOS SDK through xcrun")
endif()

set(VCPKG_OSX_SYSROOT "${_vcpkg_active_macos_sdk}")
string(SHA256 _vcpkg_active_macos_sdk_key "${_vcpkg_active_macos_sdk}")
set(_vcpkg_active_macos_sdk_stamp
    "${BUILDTREES_DIR}/active-macos-sdk-${_vcpkg_active_macos_sdk_key}.txt")
file(WRITE "${_vcpkg_active_macos_sdk_stamp}" "${_vcpkg_active_macos_sdk}\n")
list(APPEND VCPKG_HASH_ADDITIONAL_FILES
    "${CMAKE_CURRENT_LIST_FILE}"
    "${_vcpkg_active_macos_sdk_stamp}"
)

# Transitive includes also affect the compiler/runtime policy and package ABI.
file(GLOB _vcpkg_macos_toolchain_files "${CMAKE_CURRENT_LIST_DIR}/../toolchains/*.cmake")
list(SORT _vcpkg_macos_toolchain_files)
list(APPEND VCPKG_HASH_ADDITIONAL_FILES
    "${CMAKE_CURRENT_LIST_DIR}/../NativeVcpkg.cmake"
    ${_vcpkg_macos_toolchain_files}
)

# Keep the project's explicit deployment target in both port builds and ABI
# hashes; an unset minimum retains vcpkg's existing default behavior.
list(APPEND VCPKG_ENV_PASSTHROUGH MACOSX_DEPLOYMENT_TARGET)
if(DEFINED ENV{MACOSX_DEPLOYMENT_TARGET} AND NOT "$ENV{MACOSX_DEPLOYMENT_TARGET}" STREQUAL "")
  set(VCPKG_OSX_DEPLOYMENT_TARGET "$ENV{MACOSX_DEPLOYMENT_TARGET}")
endif()
