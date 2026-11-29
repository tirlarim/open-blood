# Native presets inherit a default triplet. Resolve its architecture before
# vcpkg installs the manifest, without changing explicit targets or port builds.
function(select_native_vcpkg_triplet host_processor)
  get_property(_in_try_compile GLOBAL PROPERTY IN_TRY_COMPILE)
  if(NOT CPU_MODE STREQUAL "native"
      OR CMAKE_OSX_ARCHITECTURES
      OR DEFINED VCPKG_TARGET_ARCHITECTURE
      OR _in_try_compile)
    return()
  endif()
  if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin"
      AND VCPKG_TARGET_TRIPLET MATCHES "^(arm64|x64)-(osx)-(llvm(-trunk)?|apple)$")
  elseif(CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux"
      AND VCPKG_TARGET_TRIPLET MATCHES "^(arm64|x64)-(linux)-(llvm)$")
  elseif(CMAKE_HOST_SYSTEM_NAME STREQUAL "Windows"
      AND VCPKG_TARGET_TRIPLET MATCHES "^(arm64|x64)-(windows)-(msvc)$")
  else()
    return()
  endif()
  set(_platform "${CMAKE_MATCH_2}")
  set(_toolchain_suffix "${CMAKE_MATCH_3}")

  string(TOLOWER "${host_processor}" host_processor)
  if(host_processor MATCHES "^(arm64|aarch64)$")
    set(_native_arch arm64)
  elseif(host_processor MATCHES "^(x86_64|amd64|x64)$")
    set(_native_arch x64)
  else()
    message(FATAL_ERROR "Unsupported native ${CMAKE_HOST_SYSTEM_NAME} processor: ${host_processor}")
  endif()

  set(_native_triplet "${_native_arch}-${_platform}-${_toolchain_suffix}")
  if(NOT VCPKG_TARGET_TRIPLET STREQUAL _native_triplet)
    message(STATUS "Native vcpkg triplet: ${_native_triplet} (${host_processor})")
  endif()
  set(VCPKG_TARGET_TRIPLET "${_native_triplet}" CACHE STRING
      "vcpkg target triplet selected for the native host" FORCE)
endfunction()
