# Writes OUTPUT with the build number, the count of commits reachable from HEAD as in the
# macOS app, and the build date. Shallow clones and source archives report no number.
set(build_number "")
find_package(Git QUIET)
if(GIT_EXECUTABLE AND EXISTS "${SOURCE_DIR}/.git")
  execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${SOURCE_DIR}" rev-parse --is-shallow-repository
      OUTPUT_VARIABLE shallow OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
  if(shallow STREQUAL "false")
    execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${SOURCE_DIR}" rev-list --count HEAD
        OUTPUT_VARIABLE count OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    if(count MATCHES "^[1-9][0-9]*$")
      set(build_number "${count}")
    endif()
  endif()
endif()
string(TIMESTAMP build_date "%Y-%m-%d")
file(CONFIGURE OUTPUT "${OUTPUT}" CONTENT [[
#pragma once
#define OPEN_BLOOD_BUILD_NUMBER "@build_number@"
#define OPEN_BLOOD_BUILD_DATE "@build_date@"
]] @ONLY)
