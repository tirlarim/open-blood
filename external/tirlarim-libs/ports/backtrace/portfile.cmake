set(VCPKG_POLICY_SKIP_COPYRIGHT_CHECK enabled)

# The library sources are copied into external/tirlarim-libs by
# scripts/sync-external.sh.
get_filename_component(SOURCE_PATH "${CURRENT_PORT_DIR}/../.." ABSOLUTE)

vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}/backtrace"
)

vcpkg_cmake_install()
vcpkg_cmake_config_fixup()
file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/include")
