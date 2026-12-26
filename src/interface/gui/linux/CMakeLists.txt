# The Linux Qt Quick app. It builds against the system Qt and C++ library and talks to
# open-blood-service over D-Bus, so it is a project of its own rather than part of the
# engine's libc++ module build.
cmake_minimum_required(VERSION 3.28)
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/../../../../VERSION" open_blood_version LIMIT_COUNT 1)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../../../../VERSION")
project(open_blood_gui VERSION ${open_blood_version} LANGUAGES CXX)

find_package(Qt6 6.4 REQUIRED COMPONENTS Concurrent DBus Gui Qml Quick QuickControls2 Svg Test)
# Ubuntu 24.04 has Qt 6.4, which takes no version here and has no Qt policies.
qt_standard_project_setup(REQUIRES 6.5 SUPPORTS_UP_TO 6.8)
# scripts/package-linux.sh reads the Qt version for the package dependencies.
set(OPEN_BLOOD_QT_VERSION "${Qt6_VERSION}" CACHE INTERNAL "Qt version of the build")
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
include(GNUInstallDirs)

set(repository_dir "${CMAKE_CURRENT_SOURCE_DIR}/../../../..")
set(app_id com.tirlarim.OpenBlood)

set(warnings -Wall -Wextra -Wpedantic
    # Designated initializers leave the other fields at their defaults on purpose.
    -Wno-missing-field-initializers)
set(app_icon "${repository_dir}/src/interface/gui/macos/Design/AppIcon.svg")
set(udev_rule "${repository_dir}/resources/packaging/linux/70-open-blood.rules")
set_source_files_properties("${app_icon}" PROPERTIES QT_RESOURCE_ALIAS AppIcon.svg)
set_source_files_properties("${udev_rule}" PROPERTIES QT_RESOURCE_ALIAS 70-open-blood.rules)
set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
file(GLOB qml_files RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" CONFIGURE_DEPENDS qml/*.qml)

qt_add_executable(open_blood_gui main.cpp)
set_target_properties(open_blood_gui PROPERTIES OUTPUT_NAME open-blood)
# The system Qt is shared, so the import scan that links static QML plugins is not needed.
qt_add_qml_module(open_blood_gui
    URI OpenBlood
    # Both are the defaults of later versions; Qt 6.4 needs them spelled out.
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    NO_IMPORT_SCAN
    SOURCES
      AccessRule.cpp AccessRule.h
      ButtonCatalog.cpp ButtonCatalog.h
      Catalog.cpp Catalog.h
      DeviceController.cpp DeviceController.h
      DeviceSettings.cpp DeviceSettings.h
      LightingAnimation.cpp LightingAnimation.h
      LightingEditor.cpp LightingEditor.h
      ScreenRenderer.cpp ScreenRenderer.h
      ServiceClient.cpp ServiceClient.h
      SvgImageProvider.cpp SvgImageProvider.h
    QML_FILES ${qml_files}
    RESOURCES "${app_icon}" "${udev_rule}"
)
# Compiled bindings call private Qt API, which ties the binary to the exact Qt release.
# Byte code only keeps the app working when the distribution updates Qt.
set_target_properties(open_blood_gui PROPERTIES QT_QMLCACHEGEN_ARGUMENTS --only-bytecode)
target_compile_options(open_blood_gui PRIVATE ${warnings})
target_compile_definitions(open_blood_gui PRIVATE OPEN_BLOOD_VERSION="${PROJECT_VERSION}" OPEN_BLOOD_APP_ID="${app_id}")
target_link_libraries(open_blood_gui PRIVATE Qt6::Concurrent Qt6::DBus Qt6::Gui Qt6::Quick Qt6::QuickControls2 Qt6::Svg)

# Build number and date for About, refreshed on every build.
set(build_info "${CMAKE_CURRENT_BINARY_DIR}/generated/BuildInfo.h")
add_custom_target(open_blood_gui_build_info
    COMMAND "${CMAKE_COMMAND}" "-DSOURCE_DIR=${repository_dir}" "-DOUTPUT=${build_info}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/BuildInfo.cmake"
    BYPRODUCTS "${build_info}"
    VERBATIM
)
add_dependencies(open_blood_gui open_blood_gui_build_info)
target_include_directories(open_blood_gui PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")

include(CTest)
if(BUILD_TESTING)
  qt_add_executable(open_blood_gui_tests tests/DeviceSettingsTest.cpp ButtonCatalog.cpp DeviceSettings.cpp LightingAnimation.cpp)
  target_include_directories(open_blood_gui_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
  target_compile_options(open_blood_gui_tests PRIVATE ${warnings})
  target_link_libraries(open_blood_gui_tests PRIVATE Qt6::Qml Qt6::Test)
  set_target_properties(open_blood_gui_tests PROPERTIES QT_QML_MODULE_NO_IMPORT_SCAN TRUE)
  add_test(NAME open_blood_gui_tests COMMAND open_blood_gui_tests)

  qt_add_executable(open_blood_gui_svg_tests tests/SvgImageProviderTest.cpp SvgImageProvider.cpp)
  target_include_directories(open_blood_gui_svg_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
  target_compile_options(open_blood_gui_svg_tests PRIVATE ${warnings})
  target_link_libraries(open_blood_gui_svg_tests PRIVATE Qt6::Quick Qt6::Svg Qt6::Test)
  add_test(NAME open_blood_gui_svg_tests COMMAND open_blood_gui_svg_tests)
endif()

install(TARGETS open_blood_gui RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
configure_file("${app_id}.desktop.in" "${app_id}.desktop" @ONLY)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/${app_id}.desktop" DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
install(FILES "${app_icon}" DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps" RENAME "${app_id}.svg")
