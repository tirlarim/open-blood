cmake_minimum_required(VERSION 3.28)
project(types VERSION 1.2.3 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(BUILD_SHARED_LIBS OFF)

# Header-only library
add_library(types INTERFACE)

# Include paths
target_include_directories(types INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

# Install headers only
install(TARGETS types EXPORT typesTargets)

install(DIRECTORY include/ DESTINATION include)

# Export target
install(EXPORT typesTargets
    FILE typesTargets.cmake
    NAMESPACE tlr::
    DESTINATION share/types
)

# Config and version files
include(CMakePackageConfigHelpers)

write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/typesConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMinorVersion
)

configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/typesConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/typesConfig.cmake"
    INSTALL_DESTINATION share/types
)

install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/typesConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/typesConfigVersion.cmake"
    DESTINATION share/types
)
