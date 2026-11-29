set(VCPKG_POLICY_SKIP_COPYRIGHT_CHECK enabled)
set(VCPKG_POLICY_EMPTY_INCLUDE_FOLDER enabled)

# The library sources are copied into external/tirlarim-libs by
# scripts/sync-external.sh.
get_filename_component(SOURCE_PATH "${CURRENT_PORT_DIR}/../.." ABSOLUTE)

set(_tlr_options "")
if(VCPKG_TARGET_IS_OSX)
  find_program(BREW_EXECUTABLE brew REQUIRED)
  execute_process(
      COMMAND "${BREW_EXECUTABLE}" --prefix llvm
      OUTPUT_VARIABLE LLVM_PREFIX
      OUTPUT_STRIP_TRAILING_WHITESPACE
      COMMAND_ERROR_IS_FATAL ANY
  )
  list(APPEND _tlr_options
      "-DCMAKE_CXX_COMPILER=${LLVM_PREFIX}/bin/clang++"
      "-DCMAKE_CXX_COMPILER_CLANG_SCAN_DEPS=${LLVM_PREFIX}/bin/clang-scan-deps"
      "-DCMAKE_CXX_STDLIB_MODULES_JSON=${LLVM_PREFIX}/lib/c++/libc++.modules.json"
  )
endif()
# On Linux the triplet's chainload toolchain selects Clang and libc++, and the
# tlr build locates clang-scan-deps and libc++.modules.json from that compiler.

# The build runs a Python script that generates the module exports. vcpkg provides a
# host interpreter, which FindPython would otherwise reject when it was built for another
# architecture than the target, as an ARM64 Python is for an x64 target.
vcpkg_find_acquire_program(PYTHON3)
list(APPEND _tlr_options "-DPython3_EXECUTABLE=${PYTHON3}")

vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}/tlr"
    OPTIONS ${_tlr_options}
)

vcpkg_cmake_install()
vcpkg_cmake_config_fixup()
file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/include")
file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/share")
