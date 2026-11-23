execute_process(
  COMMAND "${CLI}" unknown
  RESULT_VARIABLE result
  ERROR_VARIABLE diagnostic
)
if(NOT result STREQUAL "2" OR NOT diagnostic MATCHES "unknown")
  message(FATAL_ERROR "Expected CLI11 to reject the unknown command with exit code 2. Got ${result}: ${diagnostic}")
endif()
