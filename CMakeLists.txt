cmake_minimum_required(VERSION 4.4 FATAL_ERROR)

# CLion 2026.3 cannot read the File API model of CMake 4.5 import std and
# fails with "CMake File API: Index: 0". Load the project with CMake 4.4.
if(DEFINED ENV{CLION_IDE} AND CMAKE_VERSION VERSION_GREATER_EQUAL 4.5)
  message(WARNING
      "CLion 2026.3 cannot load CMake ${CMAKE_VERSION} projects that import std. "
      "Select the bundled CMake 4.4 in the CLion toolchain; see docs/compiler-notes/clion.md.")
endif()

include("${CMAKE_CURRENT_SOURCE_DIR}/external/cmake-helpers/cmake/ConfigureImportStd.cmake")
if(PROJECT_CXX_TOOLCHAIN MATCHES "^llvm-")
  clang_prepare_import_std()
elseif(PROJECT_CXX_TOOLCHAIN STREQUAL "msvc")
  msvc_prepare_import_std()
endif()

set(CMAKE_CXX_EXTENSIONS ON)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
# CMake knows no C++26 mode for MSVC; C++23 selects /std:c++latest.
if(PROJECT_CXX_TOOLCHAIN STREQUAL "msvc")
  set(CMAKE_CXX_STANDARD 23 CACHE STRING "" FORCE)
else()
  set(CMAKE_CXX_STANDARD 26 CACHE STRING "" FORCE)
endif()
set(CMAKE_CXX_STANDARD_REQUIRED ON)

list(APPEND CMAKE_MODULE_PATH
    "${CMAKE_CURRENT_SOURCE_DIR}/external/cmake-helpers/cmake"
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake"
)

# Homebrew builds the statically linked libc++ for the current macOS, and its
# code may call any system API of that release.
if(CMAKE_HOST_APPLE AND NOT CMAKE_OSX_DEPLOYMENT_TARGET)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "27.0")
endif()

# VERSION holds the app version for every platform; vcpkg.json repeats it by hand.
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" open_blood_version LIMIT_COUNT 1)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION")
project(open_blood VERSION ${open_blood_version} LANGUAGES CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
option(VERBOSE_LINKAGE_WARNINGS "Show noisy Homebrew LLVM linkage warnings during local builds." OFF)
option(TLR_ENABLE_UNQUALIFIED_API "Use the tlr module without namespace qualification." ON)

include(TargetFlags)
include(StacktraceHelpers)
include(ClangTimeTrace)
include(ClangProjectSetup)

if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
  clang_finish_import_std_setup()
  clang_enforce_homebrew_llvm()
  clang_assert_import_std_available()
  clang_configure_linker()
  include(StaticLlvmRuntime)
  open_blood_link_llvm_runtime_statically()
elseif(MSVC)
  # The windows-msvc toolchain links the static CRT, so bloody.exe needs no
  # Visual C++ redistributable.
else()
  message(FATAL_ERROR
      "Apple Clang does not provide the matching dependency scanner required "
      "by this CMake/Ninja module graph. Select an LLVM or MSVC preset.")
endif()
# The Homebrew libc++ archives are built for the exact macOS of the build host,
# so every C++ link warns that they target a newer version.
if(APPLE AND NOT VERBOSE_LINKAGE_WARNINGS)
  add_link_options("$<$<LINK_LANGUAGE:CXX,OBJCXX>:LINKER:-w>")
endif()

apply_global_cxx_cpu_tuning_flags()

set(SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src")
find_package(tlr CONFIG REQUIRED)
find_package(fmt CONFIG REQUIRED)
find_package(absl CONFIG REQUIRED)
find_package(hidapi 0.15 CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(CLI11 CONFIG REQUIRED)
find_package(MbedTLS CONFIG REQUIRED)
if(APPLE)
  find_library(IOKIT_FRAMEWORK IOKit REQUIRED)
  find_library(COREFOUNDATION_FRAMEWORK CoreFoundation REQUIRED)
  set(platform_libraries "${IOKIT_FRAMEWORK}" "${COREFOUNDATION_FRAMEWORK}")
  set(other_platform_sources platform/linux platform/windows)
elseif(WIN32)
  set(platform_libraries cfgmgr32)
  # Every target that includes windows.h gets the lean headers without the min and max macros.
  add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN)
  set(other_platform_sources platform/linux platform/macos platform/posix)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  set(platform_libraries "")
  set(other_platform_sources platform/macos platform/windows)
  # GNU mode predefines `linux` as 1, which breaks partition names such as
  # ob:platform.linux.UsbSysfs. Code tests the standard __linux__ instead.
  add_compile_options(-Ulinux)
else()
  message(FATAL_ERROR "OpenBlood supports macOS, Linux, and Windows builds; ${CMAKE_SYSTEM_NAME} is not implemented yet.")
endif()

# Compile the catalogs and the firmware images they reference into the engine,
# so the CLI and the XPC service do not depend on files beside them.
include(EmbedAssets)
include(BundledResources)
set(RESOURCES_DIR "${CMAKE_CURRENT_SOURCE_DIR}/resources")
open_blood_bundled_resources(bundled_resources "${RESOURCES_DIR}")
embed_binary_assets(embedded_resource_sources "${RESOURCES_DIR}" ${bundled_resources})
generate_embedded_asset_index(embedded_resource_header embedded_resource_index "${RESOURCES_DIR}")
get_filename_component(embedded_resource_include "${embedded_resource_header}" DIRECTORY)

include(ModuleSources)

# The `ob` module: device protocol, platform access, and the operations on the connected mouse.
collect_module_sources("${SRC_DIR}" core_interfaces core_sources
    EXCLUDE interface platform/macos/xpc platform/linux/dbus platform/windows/com ${other_platform_sources})
add_library(open_blood_core STATIC)
configure_clang_target(open_blood_core)
target_sources(open_blood_core
    PUBLIC FILE_SET cxx_modules TYPE CXX_MODULES BASE_DIRS "${SRC_DIR}" FILES ${core_interfaces}
    PRIVATE ${core_sources} ${embedded_resource_sources} "${embedded_resource_index}"
)
target_include_directories(open_blood_core PRIVATE "${embedded_resource_include}")
target_link_libraries(open_blood_core
    PUBLIC
    tlr::tlr
    absl::cleanup
    absl::flat_hash_map
    absl::flat_hash_set
    absl::strings
    fmt::fmt
    hidapi::hidapi
    ${platform_libraries}
    PRIVATE
    MbedTLS::mbedcrypto
    nlohmann_json::nlohmann_json
)
apply_target_flags_for_stacktrace(open_blood_core)
enable_clang_time_trace(open_blood_core)

# The `ob.cli` module, shared by the bloody executable and the tests.
collect_module_sources("${SRC_DIR}/interface/cli" cli_interfaces cli_sources)
add_library(open_blood_cli STATIC)
configure_clang_target(open_blood_cli)
target_sources(open_blood_cli
    PUBLIC FILE_SET cxx_modules TYPE CXX_MODULES BASE_DIRS "${SRC_DIR}" FILES ${cli_interfaces}
    PRIVATE ${cli_sources}
)
target_link_libraries(open_blood_cli PUBLIC open_blood_core PRIVATE CLI11::CLI11)
target_compile_definitions(open_blood_cli PRIVATE OPEN_BLOOD_VERSION="${PROJECT_VERSION}")
apply_target_flags_for_stacktrace(open_blood_cli)
enable_clang_time_trace(open_blood_cli)

add_executable(bloody src/interface/cli/main.cpp)
configure_clang_target(bloody)
target_link_libraries(bloody PRIVATE open_blood_cli)
apply_target_flags_for_stacktrace(bloody)
generate_dSYM(bloody)

if(APPLE)
  enable_language(OBJCXX)
  open_blood_drop_llvm_runtime_implicit_libraries(OBJCXX)
  add_subdirectory(src/platform/macos/xpc)
  # The LLVM toolchain links its libc++ through global linker flags that swiftc
  # rejects. The Swift app links no C++ code, so its directory drops them.
  set(cxx_exe_linker_flags "${CMAKE_EXE_LINKER_FLAGS}")
  set(CMAKE_EXE_LINKER_FLAGS "")
  enable_language(Swift)
  add_subdirectory(src/interface/gui/macos)
  set(CMAKE_EXE_LINKER_FLAGS "${cxx_exe_linker_flags}")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  add_subdirectory(src/platform/linux/dbus)
elseif(WIN32)
  add_subdirectory(src/platform/windows/com)
endif()

include(CTest)
if(BUILD_TESTING)
  add_subdirectory(tests)
endif()
