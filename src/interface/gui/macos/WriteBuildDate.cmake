string(TIMESTAMP build_date "%Y-%m-%dT%H:%M:%SZ" UTC)
file(WRITE "${BUILD_DATE_FILE}" "${build_date}")
