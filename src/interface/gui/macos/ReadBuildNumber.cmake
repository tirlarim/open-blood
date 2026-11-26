set(build_number 0)
if(GIT_EXECUTABLE AND EXISTS "${SOURCE_DIR}/.git")
  execute_process(
      COMMAND "${GIT_EXECUTABLE}" -C "${SOURCE_DIR}" rev-parse --is-shallow-repository
      OUTPUT_VARIABLE shallow
      OUTPUT_STRIP_TRAILING_WHITESPACE
      ERROR_QUIET
  )
  if(shallow STREQUAL "false")
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" -C "${SOURCE_DIR}" rev-list --count HEAD
        RESULT_VARIABLE count_status
        OUTPUT_VARIABLE count
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
    )
    if(count_status EQUAL 0 AND count MATCHES "^[1-9][0-9]*$")
      set(build_number "${count}")
    endif()
  endif()
endif()

file(CONFIGURE OUTPUT "${BUILD_NUMBER_FILE}" CONTENT "@build_number@" @ONLY)
