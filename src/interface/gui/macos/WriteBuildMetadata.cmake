set(build_number 0)
if(EXISTS "${BUILD_NUMBER_FILE}")
  file(READ "${BUILD_NUMBER_FILE}" build_number)
elseif(EXISTS "${APP_BUNDLE}/Contents/Resources/BuildDate.txt")
  set(build_number 1)
endif()
math(EXPR build_number "${build_number} + 1")

execute_process(
    COMMAND /usr/bin/plutil -replace CFBundleVersion -string "${build_number}" "${APP_BUNDLE}/Contents/Info.plist"
    COMMAND_ERROR_IS_FATAL ANY
)
string(TIMESTAMP build_date "%Y-%m-%dT%H:%M:%SZ" UTC)
file(WRITE "${APP_BUNDLE}/Contents/Resources/BuildDate.txt" "${build_date}")
file(WRITE "${BUILD_NUMBER_FILE}" "${build_number}")
