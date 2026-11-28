find_library(OPEN_BLOOD_FOUNDATION Foundation REQUIRED)
find_library(OPEN_BLOOD_COREGRAPHICS CoreGraphics REQUIRED)

add_executable(open_blood_xpc MACOSX_BUNDLE Service.mm Requests.cpp)
set_target_properties(open_blood_xpc PROPERTIES
    BUNDLE_EXTENSION xpc
    OUTPUT_NAME OpenBloodCore
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist"
    OBJCXX_STANDARD 23
    OBJCXX_STANDARD_REQUIRED YES
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}"
)
target_compile_options(open_blood_xpc PRIVATE "$<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>")
configure_clang_target(open_blood_xpc)
target_link_libraries(open_blood_xpc PRIVATE
    open_blood_core "${OPEN_BLOOD_FOUNDATION}" "${OPEN_BLOOD_COREGRAPHICS}")
apply_target_flags_for_stacktrace(open_blood_xpc)

# The dSYM sits next to the binary inside the bundle, where libbacktrace looks for it to
# give the stack traces in the service's logs source files and lines. The app embeds the
# bundle with it.
if(CMAKE_BUILD_TYPE MATCHES "^(Debug|RelWithDebInfo)$")
  set(xpc_dsym "${PROJECT_BINARY_DIR}/OpenBloodCore.xpc/Contents/MacOS/OpenBloodCore.dSYM")
  add_custom_command(TARGET open_blood_xpc POST_BUILD
      COMMAND xcrun dsymutil "$<TARGET_FILE:open_blood_xpc>" -o "${xpc_dsym}"
      BYPRODUCTS "${xpc_dsym}/Contents/Resources/DWARF/OpenBloodCore"
      VERBATIM
  )
endif()
