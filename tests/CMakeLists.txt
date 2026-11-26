find_package(GTest CONFIG REQUIRED)
include(GoogleTest)

add_executable(open_blood_tests
    app.cpp
    button-assignments.cpp
    click-programming.cpp
    cpi-profile.cpp
    device-catalog.cpp
    key-response.cpp
    lighting.cpp
    "${SRC_DIR}/interface/cli/App.cpp"
    "${SRC_DIR}/interface/cli/CommandLine.cpp"
    "${SRC_DIR}/interface/cli/CpiProfileOutput.cpp"
)
target_link_libraries(open_blood_tests PRIVATE open_blood_engine CLI11::CLI11 GTest::gtest_main absl::cleanup)
target_precompile_headers(open_blood_tests PRIVATE "${PCH_HEADER}")
apply_target_flags_for_stacktrace(open_blood_tests)
foreach(catalog IN ITEMS devices.json firmware.json)
  configure_file("${PROJECT_SOURCE_DIR}/resources/${catalog}" "resources/${catalog}" COPYONLY)
endforeach()
configure_file(fixtures/devices.json fixtures/devices.json COPYONLY)
target_compile_definitions(open_blood_tests PRIVATE OPEN_BLOOD_DEVICE_FIXTURE="${CMAKE_CURRENT_BINARY_DIR}/fixtures/devices.json")

gtest_discover_tests(open_blood_tests PROPERTIES TIMEOUT 30)
