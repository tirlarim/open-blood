set(xpc_source_dir "${PROJECT_SOURCE_DIR}/src/platform/macos/xpc")
set(catalog "${CMAKE_CURRENT_SOURCE_DIR}/Assets.xcassets")
set(asset_output "${CMAKE_CURRENT_BINARY_DIR}/app-assets")
set(asset_files "${asset_output}/Assets.car" "${asset_output}/AppIcon.icns")
file(GLOB_RECURSE icon_inputs CONFIGURE_DEPENDS "${catalog}/*.json" "${catalog}/*.png")
add_custom_command(OUTPUT ${asset_files}
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${asset_output}"
    COMMAND xcrun actool "${catalog}" --compile "${asset_output}" --platform macosx
            --minimum-deployment-target "${CMAKE_OSX_DEPLOYMENT_TARGET}" --app-icon AppIcon
            --output-partial-info-plist "${asset_output}/Info.plist"
    DEPENDS ${icon_inputs}
    VERBATIM
)
set_source_files_properties(${asset_files} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)

# Sparkle checks for and installs updates. The release archive holds the framework and the
# generate_keys, sign_update, and generate_appcast tools that the release scripts use.
include(FetchContent)
FetchContent_Declare(sparkle
    URL "https://github.com/sparkle-project/Sparkle/releases/download/2.10.1/Sparkle-2.10.1.tar.xz"
    URL_HASH SHA256=1a856d2a9edb8e628de88121d7be04cf0e2167f8641650b78fca00b14244cf27
    SOURCE_SUBDIR no-cmake-project
)
FetchContent_MakeAvailable(sparkle)
set(OPEN_BLOOD_SPARKLE_DIR "${sparkle_SOURCE_DIR}" CACHE INTERNAL "Sparkle release archive")
# The appcast is in the Update feeds release, tagged repodata, and names the disk image of
# the latest release.
set(OPEN_BLOOD_UPDATE_FEED "https://github.com/tirlarim/open-blood/releases/download/repodata/appcast.xml" CACHE STRING
    "Sparkle appcast URL; point it at a local server to test updates.")
# Public half of the Ed25519 key that signs updates. The private half is in the release
# machine's keychain under the account open-blood (generate_keys --account open-blood).
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/SparklePublicKey.txt" OPEN_BLOOD_UPDATE_PUBLIC_KEY LIMIT_COUNT 1)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/SparklePublicKey.txt")

add_executable(open_blood_gui MACOSX_BUNDLE
    Sources/AboutView.swift
    Sources/AutoCalibrationSheet.swift
    Sources/App.swift
    Sources/ButtonActions.swift
    Sources/ButtonAssignmentSheet.swift
    Sources/CoreClient.swift
    Sources/DeviceSettings.swift
    Sources/KeyboardAssignmentPane.swift
    Sources/KeyboardInput.swift
    Sources/LightingAnimation.swift
    Sources/LightingEditor.swift
    Sources/OnePageLayout.swift
    Sources/RecoveryPreview.swift
    Sources/ResolutionControls.swift
    Sources/ScreenRenderer.swift
    Sources/Updates.swift
    Sources/WheelColor.swift
    ${asset_files}
)
set_target_properties(open_blood_gui PROPERTIES
    OUTPUT_NAME OpenBlood
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
    Swift_LANGUAGE_VERSION 6
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}"
)
target_include_directories(open_blood_gui PRIVATE "${xpc_source_dir}")
target_compile_options(open_blood_gui PRIVATE "SHELL:-F \"${sparkle_SOURCE_DIR}\"")
target_link_options(open_blood_gui PRIVATE "SHELL:-F \"${sparkle_SOURCE_DIR}\"" "SHELL:-framework Sparkle"
    "SHELL:-Xlinker -rpath -Xlinker @executable_path/../Frameworks")
set(swift_arch "${CMAKE_SYSTEM_PROCESSOR}")
if(CMAKE_OSX_ARCHITECTURES)
  list(GET CMAKE_OSX_ARCHITECTURES 0 swift_arch)
endif()
set(swift_target "${swift_arch}-apple-macosx${CMAKE_OSX_DEPLOYMENT_TARGET}")
target_compile_options(open_blood_gui PRIVATE -target "${swift_target}")
target_link_options(open_blood_gui PRIVATE -target "${swift_target}")

set(app_bundle "$<TARGET_BUNDLE_DIR:open_blood_gui>")
set(embedded_xpc "${app_bundle}/Contents/XPCServices/OpenBloodCore.xpc")
set(embedded_sparkle "${app_bundle}/Contents/Frameworks/Sparkle.framework")
set(package_stamp "${CMAKE_CURRENT_BINARY_DIR}/app-package.stamp")
set(build_number_file "${CMAKE_CURRENT_BINARY_DIR}/app-git-build-number.txt")
find_package(Git QUIET)
add_custom_target(open_blood_build_number
    COMMAND "${CMAKE_COMMAND}" "-DGIT_EXECUTABLE=${GIT_EXECUTABLE}" "-DSOURCE_DIR=${PROJECT_SOURCE_DIR}"
            "-DBUILD_NUMBER_FILE=${build_number_file}" -P "${CMAKE_CURRENT_SOURCE_DIR}/ReadBuildNumber.cmake"
    BYPRODUCTS "${build_number_file}"
    VERBATIM
)
# Every build type uses an Apple Development identity when one is installed, such as the
# free Personal Team certificate from Xcode. Its stable designated requirement keeps the
# Input Monitoring permission across rebuilds and between Debug and release builds; an ad
# hoc signature changes with every build, so macOS would ask again each time.
set(OPEN_BLOOD_CODESIGN_IDENTITY "" CACHE STRING
    "Identity for signing OpenBlood.app. Empty selects the first Apple Development identity, or ad hoc without one.")
set(sign_identity "${OPEN_BLOOD_CODESIGN_IDENTITY}")
if(sign_identity STREQUAL "")
  execute_process(COMMAND security find-identity -v -p codesigning
      OUTPUT_VARIABLE codesigning_identities ERROR_QUIET)
  # Use the certificate hash so that the name and email stay out of build logs.
  if(codesigning_identities MATCHES "\\) ([0-9A-F]+) \"Apple Development: ")
    set(sign_identity "${CMAKE_MATCH_1}")
  endif()
endif()
if(sign_identity STREQUAL "")
  set(sign_identity "-")
  message(WARNING "No Apple Development identity: OpenBlood.app is signed ad hoc and asks for Input Monitoring again after each build.")
else()
  string(SUBSTRING "${sign_identity}" 0 8 sign_identity_label)
  message(STATUS "OpenBlood.app signing: identity ${sign_identity_label}")
endif()
set(sign_identity_file "${CMAKE_CURRENT_BINARY_DIR}/app-sign-identity.txt")
file(CONFIGURE OUTPUT "${sign_identity_file}" CONTENT "${sign_identity}\n")

add_custom_command(OUTPUT "${package_stamp}"
    COMMAND "${CMAKE_COMMAND}" -E rm -rf "${embedded_xpc}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${app_bundle}/Contents/XPCServices"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different "$<TARGET_BUNDLE_DIR:open_blood_xpc>" "${embedded_xpc}"
    COMMAND "${CMAKE_COMMAND}" -E rm -rf "${embedded_sparkle}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${app_bundle}/Contents/Frameworks"
    COMMAND ditto "${sparkle_SOURCE_DIR}/Sparkle.framework" "${embedded_sparkle}"
    # The XPC services are for sandboxed apps; OpenBlood is not sandboxed.
    COMMAND "${CMAKE_COMMAND}" -E rm -rf "${embedded_sparkle}/Versions/B/XPCServices" "${embedded_sparkle}/XPCServices"
    COMMAND "${CMAKE_COMMAND}" "-DAPP_BUNDLE=${app_bundle}" "-DBUILD_NUMBER_FILE=${build_number_file}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/WriteBuildMetadata.cmake"
    COMMAND codesign --force --timestamp=none --sign "${sign_identity}" "${embedded_sparkle}/Versions/B/Autoupdate"
    COMMAND codesign --force --timestamp=none --sign "${sign_identity}" "${embedded_sparkle}/Versions/B/Updater.app"
    COMMAND codesign --force --timestamp=none --sign "${sign_identity}" "${embedded_sparkle}"
    COMMAND codesign --force --timestamp=none --sign "${sign_identity}" "${embedded_xpc}"
    COMMAND codesign --force --timestamp=none --sign "${sign_identity}" "${app_bundle}"
    COMMAND "${CMAKE_COMMAND}" -E touch "${package_stamp}"
    DEPENDS open_blood_gui open_blood_xpc "${build_number_file}" ${asset_files}
            "${app_bundle}/Contents/Info.plist" WriteBuildMetadata.cmake "${xpc_source_dir}/Info.plist"
            "${sign_identity_file}"
    VERBATIM
)
add_custom_target(open_blood_app ALL DEPENDS "${package_stamp}")

# Not part of ALL: requires create-dmg and rsvg-convert and talks to Finder.
add_custom_target(open_blood_dmg
    COMMAND "${PROJECT_SOURCE_DIR}/scripts/package-dmg.sh" "${app_bundle}" "${PROJECT_BINARY_DIR}"
    DEPENDS open_blood_app
    USES_TERMINAL
    VERBATIM
)
