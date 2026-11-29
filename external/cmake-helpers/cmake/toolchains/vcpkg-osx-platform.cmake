include("${CMAKE_CURRENT_LIST_DIR}/../NativeVcpkg.cmake")
cmake_host_system_information(RESULT _native_processor QUERY OS_PLATFORM)
select_native_vcpkg_triplet("${_native_processor}")
unset(_native_processor)

# vcpkg runs in a separate process. Forward an explicit application minimum to
# the triplets through the standard deployment environment variable.
if(CMAKE_OSX_DEPLOYMENT_TARGET AND NOT DEFINED VCPKG_TARGET_ARCHITECTURE)
  set(ENV{MACOSX_DEPLOYMENT_TARGET} "${CMAKE_OSX_DEPLOYMENT_TARGET}")
endif()

# A custom VCPKG_CHAINLOAD_TOOLCHAIN_FILE replaces vcpkg's normal Darwin
# platform toolchain. Reapply it for port builds before selecting the compiler.
if(DEFINED VCPKG_TARGET_ARCHITECTURE
    AND DEFINED CMAKE_TOOLCHAIN_FILE
    AND CMAKE_TOOLCHAIN_FILE MATCHES "vcpkg\\.cmake$")
  get_filename_component(_vcpkg_buildsystems_dir "${CMAKE_TOOLCHAIN_FILE}" DIRECTORY)
  get_filename_component(_vcpkg_scripts_dir "${_vcpkg_buildsystems_dir}" DIRECTORY)
  set(_vcpkg_osx_toolchain "${_vcpkg_scripts_dir}/toolchains/osx.cmake")
  if(NOT EXISTS "${_vcpkg_osx_toolchain}")
    message(FATAL_ERROR "vcpkg Darwin toolchain not found: ${_vcpkg_osx_toolchain}")
  endif()
  include("${_vcpkg_osx_toolchain}")
  unset(_vcpkg_osx_toolchain)
  unset(_vcpkg_scripts_dir)
  unset(_vcpkg_buildsystems_dir)
endif()
