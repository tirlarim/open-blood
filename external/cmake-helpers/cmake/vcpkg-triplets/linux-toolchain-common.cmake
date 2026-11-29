set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)
set(VCPKG_CMAKE_SYSTEM_NAME Linux)
set(VCPKG_CHAINLOAD_TOOLCHAIN_FILE
    "${CMAKE_CURRENT_LIST_DIR}/../toolchains/linux-llvm.cmake")

# Ports inherit an explicit LLVM selection from the consuming configure.
list(APPEND VCPKG_ENV_PASSTHROUGH LINUX_LLVM_VERSION)

# Transitive includes also affect the compiler/runtime policy and package ABI.
list(APPEND VCPKG_HASH_ADDITIONAL_FILES
    "${CMAKE_CURRENT_LIST_FILE}"
    "${CMAKE_CURRENT_LIST_DIR}/../LinuxLlvm.cmake"
    "${CMAKE_CURRENT_LIST_DIR}/../NativeVcpkg.cmake"
    "${CMAKE_CURRENT_LIST_DIR}/../toolchains/linux-llvm.cmake"
    "${CMAKE_CURRENT_LIST_DIR}/../toolchains/vcpkg-linux-platform.cmake"
)
