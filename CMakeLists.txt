cmake_minimum_required(VERSION 4.4)

set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

project(bloody_a70 LANGUAGES CXX)

if(NOT APPLE)
  message(FATAL_ERROR "The engine currently uses the macOS IOKit USB and HID APIs.")
endif()

find_library(IOKIT_FRAMEWORK IOKit REQUIRED)
find_library(COREFOUNDATION_FRAMEWORK CoreFoundation REQUIRED)
find_package(fmt CONFIG REQUIRED)

add_library(bloody_a70_engine STATIC src/status_macos.cpp)
target_compile_features(bloody_a70_engine PUBLIC cxx_std_26)
target_include_directories(bloody_a70_engine PUBLIC include)
target_link_libraries(bloody_a70_engine PRIVATE "${IOKIT_FRAMEWORK}" "${COREFOUNDATION_FRAMEWORK}")
target_compile_options(bloody_a70_engine PRIVATE -Wall -Wextra -Wpedantic)

add_executable(bloody-a70 src/main.cpp)
target_link_libraries(bloody-a70 PRIVATE bloody_a70_engine fmt::fmt)
target_compile_options(bloody-a70 PRIVATE -Wall -Wextra -Wpedantic)

include(CTest)
if(BUILD_TESTING)
  add_test(NAME cli-help COMMAND bloody-a70 --help)
  set_tests_properties(cli-help PROPERTIES PASS_REGULAR_EXPRESSION "Usage: bloody-a70")
  add_test(NAME cli-status COMMAND bloody-a70 status)
endif()
