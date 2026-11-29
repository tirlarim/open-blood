cmake_minimum_required(VERSION 3.28)
project(logger VERSION 3.0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Source files
add_library(${PROJECT_NAME} STATIC src/Logger.cpp)

# Include paths
target_include_directories(${PROJECT_NAME} PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
# find_package
find_package(spdlog CONFIG REQUIRED)
find_package(types CONFIG REQUIRED)
find_package(traitify CONFIG REQUIRED)
target_link_libraries(${PROJECT_NAME}
    PUBLIC
        spdlog::spdlog
        tlr::traitify
    PRIVATE
        tlr::types
)

# Compiler warnings and flags
if(NOT MSVC)
  set(ERROR_FLAGS
      -Werror=vla
      -Werror
      -Wall
      -Wno-unused-function
      -Wno-deprecated-declarations
  )

  set(RELEASE_FLAGS
      -O3
      -ffast-math
      -Wextra
      -Wshadow
      -Wconversion
      -pedantic
      -Wno-unused-parameter
  )

  set(DEBUG_FLAGS
      -g
      -Wno-unused-function
      -Wno-unused-but-set-variable
      -Wno-unused-variable
      -Wno-unused-parameter
      -Wno-unused-private-field
  )

  target_compile_options(${PROJECT_NAME} PRIVATE
      "$<$<CONFIG:Release>:${ERROR_FLAGS}>"
      "$<$<CONFIG:Release>:${OPTIMIZATION_FLAGS}>"
      "$<$<CONFIG:Release>:${RELEASE_FLAGS}>"
      "$<$<CONFIG:Debug>:${ERROR_FLAGS}>"
      "$<$<CONFIG:Debug>:${OPTIMIZATION_FLAGS}>"
      "$<$<CONFIG:Debug>:${DEBUG_FLAGS}>"
  )

  target_compile_definitions(${PROJECT_NAME} PRIVATE
      "$<$<CONFIG:Release>:NDEBUG>"
      "$<$<CONFIG:Debug>:DEBUG=1>"
  )

endif()

# Install library and headers
install(TARGETS ${PROJECT_NAME} EXPORT loggerTargets
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
    RUNTIME DESTINATION bin
    INCLUDES DESTINATION include
)

install(DIRECTORY include/ DESTINATION include)

# Export target
install(EXPORT loggerTargets
    FILE loggerTargets.cmake
    NAMESPACE tlr::
    DESTINATION share/logger
)

# Config and version files
include(CMakePackageConfigHelpers)

write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/loggerConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMinorVersion
)

configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/loggerConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/loggerConfig.cmake"
    INSTALL_DESTINATION share/logger
)

install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/loggerConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/loggerConfigVersion.cmake"
    DESTINATION share/logger
)
