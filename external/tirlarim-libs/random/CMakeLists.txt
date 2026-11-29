cmake_minimum_required(VERSION 3.28)
project(random VERSION 1.0.4 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(BUILD_SHARED_LIBS OFF)

# Source files
file(GLOB_RECURSE SRC "src/*.c" "src/*.cpp" "src/*.h" "src/*.hpp" "include/*.h" "include/*.hpp")
add_library(${PROJECT_NAME} STATIC ${SRC})

# Include paths
target_include_directories(${PROJECT_NAME} PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

find_package(types CONFIG REQUIRED)
target_link_libraries(${PROJECT_NAME} PUBLIC tlr::types)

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
install(TARGETS ${PROJECT_NAME} EXPORT randomTargets
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
    RUNTIME DESTINATION bin
    INCLUDES DESTINATION include
)

install(DIRECTORY include/ DESTINATION include)

# Export target
install(EXPORT randomTargets
    FILE randomTargets.cmake
    NAMESPACE tlr::
    DESTINATION share/random
)

# Config and version files
include(CMakePackageConfigHelpers)

write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/randomConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)

configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/randomConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/randomConfig.cmake"
    INSTALL_DESTINATION share/random
)

install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/randomConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/randomConfigVersion.cmake"
    DESTINATION share/random
)
