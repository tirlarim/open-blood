include("${CMAKE_CURRENT_LIST_DIR}/../NativeVcpkg.cmake")
cmake_host_system_information(RESULT _native_processor QUERY OS_PLATFORM)
select_native_vcpkg_triplet("${_native_processor}")
unset(_native_processor)

# vcpkg runs ports in a separate process. Keep an explicit LLVM selection.
if(LINUX_LLVM_VERSION AND NOT DEFINED VCPKG_TARGET_ARCHITECTURE)
  set(ENV{LINUX_LLVM_VERSION} "${LINUX_LLVM_VERSION}")
endif()

# A custom VCPKG_CHAINLOAD_TOOLCHAIN_FILE replaces vcpkg's normal Linux
# platform toolchain. Reapply it for port builds before selecting the compiler.
if(DEFINED VCPKG_TARGET_ARCHITECTURE
    AND DEFINED CMAKE_TOOLCHAIN_FILE
    AND CMAKE_TOOLCHAIN_FILE MATCHES "vcpkg\\.cmake$")
  get_filename_component(_vcpkg_buildsystems_dir "${CMAKE_TOOLCHAIN_FILE}" DIRECTORY)
  get_filename_component(_vcpkg_scripts_dir "${_vcpkg_buildsystems_dir}" DIRECTORY)
  set(_vcpkg_linux_toolchain "${_vcpkg_scripts_dir}/toolchains/linux.cmake")
  if(NOT EXISTS "${_vcpkg_linux_toolchain}")
    message(FATAL_ERROR "vcpkg Linux toolchain not found: ${_vcpkg_linux_toolchain}")
  endif()
  include("${_vcpkg_linux_toolchain}")
  unset(_vcpkg_linux_toolchain)
  unset(_vcpkg_scripts_dir)
  unset(_vcpkg_buildsystems_dir)
endif()
