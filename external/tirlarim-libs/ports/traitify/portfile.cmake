# The library sources are copied into external/tirlarim-libs by
# scripts/sync-external.sh.
get_filename_component(SOURCE_PATH "${CURRENT_PORT_DIR}/../.." ABSOLUTE)

vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}/traitify"
)

vcpkg_cmake_install()
vcpkg_cmake_config_fixup()
