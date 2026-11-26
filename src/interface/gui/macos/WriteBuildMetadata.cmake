file(READ "${BUILD_NUMBER_FILE}" build_number)
execute_process(
    COMMAND /usr/bin/plutil -replace CFBundleVersion -string "${build_number}" "${APP_BUNDLE}/Contents/Info.plist"
    COMMAND_ERROR_IS_FATAL ANY
)
string(TIMESTAMP build_date "%Y-%m-%dT%H:%M:%SZ" UTC)
file(WRITE "${APP_BUNDLE}/Contents/Resources/BuildDate.txt" "${build_date}")
