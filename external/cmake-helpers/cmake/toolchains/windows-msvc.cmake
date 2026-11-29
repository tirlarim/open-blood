# MSVC toolchain for Windows with Ninja. Run CMake from a Visual Studio
# developer environment (Developer PowerShell, vcvarsall.bat, or an IDE that
# applies the preset's external toolset and architecture).
#
# The executables link the static CRT, so they need no Visual C++
# redistributable. The windows-msvc triplets build dependencies the same way.

include("${CMAKE_CURRENT_LIST_DIR}/../NativeVcpkg.cmake")
# The developer environment chooses the compiler's target architecture.
if(DEFINED ENV{VSCMD_ARG_TGT_ARCH})
  set(_native_processor "$ENV{VSCMD_ARG_TGT_ARCH}")
else()
  cmake_host_system_information(RESULT _native_processor QUERY OS_PLATFORM)
endif()
select_native_vcpkg_triplet("${_native_processor}")
unset(_native_processor)

set(CMAKE_C_COMPILER cl CACHE STRING "" FORCE)
set(CMAKE_CXX_COMPILER cl CACHE STRING "" FORCE)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>" CACHE STRING "" FORCE)
