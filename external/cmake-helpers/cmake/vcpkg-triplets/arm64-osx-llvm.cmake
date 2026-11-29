include("${CMAKE_CURRENT_LIST_DIR}/arm64-osx-toolchain-common.cmake")
# Backward-compatible alias for the stable LLVM triplet.
set(VCPKG_CHAINLOAD_TOOLCHAIN_FILE
    "${CMAKE_CURRENT_LIST_DIR}/../toolchains/brew-llvm-stable.cmake")
