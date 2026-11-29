# Static libraries with the static CRT, matching toolchains/windows-msvc.cmake.
# vcpkg selects the MSVC toolset for port builds.
set(VCPKG_CRT_LINKAGE static)
set(VCPKG_LIBRARY_LINKAGE static)

list(APPEND VCPKG_HASH_ADDITIONAL_FILES
    "${CMAKE_CURRENT_LIST_FILE}"
    "${CMAKE_CURRENT_LIST_DIR}/../toolchains/windows-msvc.cmake"
)
