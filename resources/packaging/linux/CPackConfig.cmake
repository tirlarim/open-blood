# CPack settings for the Linux packages: one open-blood package with the engine, the
# D-Bus service, the udev rule, and the Qt app. scripts/package-linux.sh installs both
# projects for /usr into one directory and sets the OPEN_BLOOD_* variables before this file.
#
#   OPEN_BLOOD_PACKAGE_ROOT      the installed files, with usr/ at the top
#   OPEN_BLOOD_VERSION           app version, 1.0.0
#   OPEN_BLOOD_RELEASE           build number, the commit count as in the macOS app
#   OPEN_BLOOD_QT_VERSION        Qt version of the app build, 6.10.2
#   OPEN_BLOOD_DEB_LIBRARIES     .deb dependencies on the shared libraries
#   OPEN_BLOOD_MAINTAINER        "Name <email>" of the packager
#   OPEN_BLOOD_RPM_CHANGELOG     RPM changelog entry for this build

set(CPACK_PACKAGE_NAME open-blood)
set(CPACK_PACKAGE_VENDOR tirlarim)
set(CPACK_PACKAGE_VERSION "${OPEN_BLOOD_VERSION}")
# DEB-DEFAULT and RPM-DEFAULT below name the packages; CPack still needs a base name.
set(CPACK_PACKAGE_FILE_NAME "open-blood-${OPEN_BLOOD_VERSION}-${OPEN_BLOOD_RELEASE}")
set(CPACK_PACKAGE_CONTACT "${OPEN_BLOOD_MAINTAINER}")
set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/tirlarim/open-blood")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Settings for A4Tech Bloody mice")
set(CPACK_PACKAGE_DESCRIPTION
    "OpenBlood configures A4Tech Bloody gaming mice without the vendor software: CPI \
presets, reporting rate, button assignments, lighting, sensor calibration, and the \
firmware mode. It installs the OpenBlood app, the bloody command-line tool, the \
session D-Bus service that both use, and a udev rule that lets the local user open \
the mouse.")

set(CPACK_INSTALLED_DIRECTORIES "${OPEN_BLOOD_PACKAGE_ROOT};/")
set(CPACK_PACKAGING_INSTALL_PREFIX /)
set(CPACK_THREADS 0)

set(scripts "${CMAKE_CURRENT_LIST_DIR}")
string(REGEX MATCH "^[0-9]+\\.[0-9]+" qt_minor "${OPEN_BLOOD_QT_VERSION}")

# Debian and Ubuntu. scripts/package-linux.sh finds the shared libraries, Qt SVG among
# them, which draws the icons without the SVG image plugin; the QML modules load at run
# time, so they are listed here.
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_DEBIAN_PACKAGE_RELEASE "${OPEN_BLOOD_RELEASE}")
set(CPACK_DEBIAN_PACKAGE_SECTION utils)
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS OFF)
set(CPACK_DEBIAN_PACKAGE_DEPENDS
    "${OPEN_BLOOD_DEB_LIBRARIES}, qml6-module-qtquick (>= ${qt_minor}), qml6-module-qtquick-controls, \
qml6-module-qtquick-layouts, qml6-module-qtquick-templates, qml6-module-qtquick-window, \
qml6-module-qtqml-workerscript")
set(CPACK_DEBIAN_PACKAGE_CONTROL_EXTRA "${scripts}/postinst" "${scripts}/postrm" "${scripts}/conffiles")
set(CPACK_DEBIAN_PACKAGE_CONTROL_STRICT_PERMISSION ON)

# Fedora. Automatic requirements cover the shared libraries, Qt SVG among them.
set(CPACK_RPM_FILE_NAME RPM-DEFAULT)
set(CPACK_RPM_PACKAGE_RELEASE "${OPEN_BLOOD_RELEASE}")
set(CPACK_RPM_PACKAGE_RELEASE_DIST ON)
set(CPACK_RPM_PACKAGE_GROUP "Applications/System")
set(CPACK_RPM_CHANGELOG_FILE "${OPEN_BLOOD_RPM_CHANGELOG}")
set(CPACK_RPM_PACKAGE_REQUIRES "qt6-qtdeclarative >= ${qt_minor}")
set(CPACK_RPM_POST_INSTALL_SCRIPT_FILE "${scripts}/postinst")
set(CPACK_RPM_POST_UNINSTALL_SCRIPT_FILE "${scripts}/postrm")
set(CPACK_RPM_USER_FILELIST "%config(noreplace) /etc/yum.repos.d/open-blood.repo")
# rpmbuild would strip the binaries; bloody keeps its DWARF for stack traces.
set(CPACK_RPM_SPEC_INSTALL_POST /bin/true)
# The filesystem, systemd, dbus, and hicolor packages own these directories.
set(CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION
    /etc/yum.repos.d
    /etc/pki
    /etc/pki/rpm-gpg
    /usr/lib/debug
    /usr/lib/debug/usr
    /usr/libexec
    /usr/lib/udev
    /usr/lib/udev/rules.d
    /usr/share/applications
    /usr/share/dbus-1
    /usr/share/dbus-1/services
    /usr/share/icons
    /usr/share/icons/hicolor
    /usr/share/icons/hicolor/scalable
    /usr/share/icons/hicolor/scalable/apps)
