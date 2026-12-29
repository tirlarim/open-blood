find_package(GTest CONFIG REQUIRED)
include(GoogleTest)

file(GLOB test_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")
add_executable(open_blood_tests ${test_sources})
configure_clang_target(open_blood_tests)
target_link_libraries(open_blood_tests PRIVATE open_blood_cli GTest::gtest_main nlohmann_json::nlohmann_json)
apply_target_flags_for_stacktrace(open_blood_tests)
configure_file(fixtures/devices.json fixtures/devices.json COPYONLY)
configure_file(fixtures/a70-factory-records.json fixtures/a70-factory-records.json COPYONLY)
configure_file(fixtures/a70-click-uploads.json fixtures/a70-click-uploads.json COPYONLY)
configure_file(fixtures/external-flash-key-record.bin fixtures/external-flash-key-record.bin COPYONLY)
configure_file(fixtures/external-flash-click-record.bin fixtures/external-flash-click-record.bin COPYONLY)
target_compile_definitions(open_blood_tests PRIVATE
    OPEN_BLOOD_EXTERNAL_FLASH_RECORDS="${CMAKE_CURRENT_BINARY_DIR}/fixtures"
    OPEN_BLOOD_DEVICE_FIXTURE="${CMAKE_CURRENT_BINARY_DIR}/fixtures/devices.json"
    OPEN_BLOOD_A70_RECORDS_FIXTURE="${CMAKE_CURRENT_BINARY_DIR}/fixtures/a70-factory-records.json"
    OPEN_BLOOD_A70_CLICK_UPLOADS_FIXTURE="${CMAKE_CURRENT_BINARY_DIR}/fixtures/a70-click-uploads.json"
    OPEN_BLOOD_FIRMWARE_DIRECTORY="${PROJECT_SOURCE_DIR}/resources/bin")

gtest_discover_tests(open_blood_tests PROPERTIES TIMEOUT 30)
