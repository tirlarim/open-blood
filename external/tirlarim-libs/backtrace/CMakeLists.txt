cmake_minimum_required(VERSION 3.28)
project(backtrace VERSION 2.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(BUILD_SHARED_LIBS OFF)

file(GLOB_RECURSE SRC CONFIGURE_DEPENDS "src/*.cpp")
add_library(${PROJECT_NAME} STATIC ${SRC})
set_target_properties(${PROJECT_NAME} PROPERTIES OUTPUT_NAME tlr_backtrace)

target_include_directories(${PROJECT_NAME} PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

find_package(types CONFIG REQUIRED)
find_package(traitify CONFIG REQUIRED)
find_package(fmt CONFIG REQUIRED)

if(WIN32)
  set(stacktrace_backend windbg)
else()
  set(stacktrace_backend backtrace)
endif()
find_package(boost_stacktrace_${stacktrace_backend} CONFIG REQUIRED)

target_link_libraries(${PROJECT_NAME} PUBLIC
    tlr::types
    tlr::traitify
    fmt::fmt
    Boost::stacktrace_${stacktrace_backend}
)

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

install(TARGETS ${PROJECT_NAME} EXPORT backtraceTargets
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
    RUNTIME DESTINATION bin
    INCLUDES DESTINATION include
)

install(DIRECTORY include/ DESTINATION include)

install(EXPORT backtraceTargets
    FILE backtraceTargets.cmake
    NAMESPACE tlr::
    DESTINATION share/backtrace
)

include(CMakePackageConfigHelpers)

write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/backtraceConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMinorVersion
)

configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/backtraceConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/backtraceConfig.cmake"
    INSTALL_DESTINATION share/backtrace
)

install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/backtraceConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/backtraceConfigVersion.cmake"
    DESTINATION share/backtrace
)
