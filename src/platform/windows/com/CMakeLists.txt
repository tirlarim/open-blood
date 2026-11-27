# The out-of-process COM server that carries the service protocol for the Windows app.
enable_language(RC)

set(idl "${CMAKE_CURRENT_SOURCE_DIR}/OpenBloodService.idl")
set(generated "${CMAKE_CURRENT_BINARY_DIR}/generated")
if(CMAKE_SYSTEM_PROCESSOR MATCHES "ARM64|arm64|aarch64")
  set(midl_environment arm64)
else()
  set(midl_environment x64)
endif()
add_custom_command(
    OUTPUT "${generated}/OpenBloodService.tlb" "${generated}/OpenBloodService_h.h" "${generated}/OpenBloodService_i.c"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${generated}"
    COMMAND midl /nologo /target NT100 /env ${midl_environment} /out "${generated}"
            /h OpenBloodService_h.h /tlb OpenBloodService.tlb /iid OpenBloodService_i.c "${idl}"
    DEPENDS "${idl}"
    COMMENT "Compiling the OpenBlood COM interface"
    VERBATIM)
set_source_files_properties("${generated}/OpenBloodService_i.c" PROPERTIES LANGUAGE CXX)
# The type library is embedded in the executable, which registers it for the user.
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/OpenBloodService.rc" "1 TYPELIB \"${generated}/OpenBloodService.tlb\"\n")
set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/OpenBloodService.rc" PROPERTIES OBJECT_DEPENDS "${generated}/OpenBloodService.tlb")

add_executable(open_blood_service WIN32
    main.cpp
    "${generated}/OpenBloodService_i.c"
    "${CMAKE_CURRENT_BINARY_DIR}/OpenBloodService.rc")
set_target_properties(open_blood_service PROPERTIES
    OUTPUT_NAME open-blood-service
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}"
)
configure_clang_target(open_blood_service)
target_include_directories(open_blood_service PRIVATE "${generated}")
# COM starts the server without a console, but it keeps a standard main for --register.
target_link_options(open_blood_service PRIVATE /ENTRY:mainCRTStartup)
target_link_libraries(open_blood_service PRIVATE open_blood_core CLI11::CLI11 ole32 oleaut32 advapi32)
apply_target_flags_for_stacktrace(open_blood_service)
