find_package(PkgConfig REQUIRED)
pkg_check_modules(SYSTEMD REQUIRED IMPORTED_TARGET libsystemd)
include(GNUInstallDirs)

add_executable(open_blood_service main.cpp)
set_target_properties(open_blood_service PROPERTIES
    OUTPUT_NAME open-blood-service
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}"
)
configure_clang_target(open_blood_service)
target_link_libraries(open_blood_service PRIVATE open_blood_core PkgConfig::SYSTEMD)
apply_target_flags_for_stacktrace(open_blood_service)

# The session bus starts the service when a client first calls it. The build tree gets
# its own activation file for development; see the README.
set(bus_name com.tirlarim.OpenBlood)
set(activation "[D-BUS Service]\nName=${bus_name}\nExec=@exec@\n")
string(REPLACE "@exec@" "$<TARGET_FILE:open_blood_service>" build_activation "${activation}")
file(GENERATE OUTPUT "${PROJECT_BINARY_DIR}/dbus-1/services/${bus_name}.service" CONTENT "${build_activation}")

set(service_dir "${CMAKE_INSTALL_LIBEXECDIR}/open-blood")
string(REPLACE "@exec@" "${CMAKE_INSTALL_FULL_LIBEXECDIR}/open-blood/open-blood-service" install_activation "${activation}")
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/install/${bus_name}.service" CONTENT "${install_activation}")

install(TARGETS bloody RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
install(TARGETS open_blood_service RUNTIME DESTINATION "${service_dir}")
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/install/${bus_name}.service"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/dbus-1/services")
# The app can add the rule as /etc/udev/rules.d/70-open-blood.rules, and udev ignores a packaged rule
# of the same name. The packaged rule has its own name so that such a copy never hides an update.
install(FILES "${PROJECT_SOURCE_DIR}/resources/packaging/linux/70-open-blood.rules"
    DESTINATION "lib/udev/rules.d" RENAME 70-open-blood-mouse.rules)
