# unlike CMakeLists.txt this file is include at cpack time, once per generator after CPack has set CPACK_GENERATOR
# to the actual generator being used. It allows per-generator setting of CPACK_* variables at cpack time.

# AI-generated (Claude Code). Start of AI-generated text.
# Mix Two: no package before the owner decides where Mix Two keeps its
# settings. Today a packaged Mix Two would open the settings folder and the
# library of an installed Mixxx.
if(NOT CPACK_MIXTWO_ALLOW_PACKAGE)
  message(
    FATAL_ERROR
    "Mix Two: making a package is blocked.\n"
    "Mix Two still uses the settings folder of Mixxx (%LOCALAPPDATA%\\Mixxx, "
    "~/.mixxx). A package must not be given to anybody before the owner decides "
    "where Mix Two keeps its settings.\n"
    "To make a package for a test on your own PC only, configure with "
    "-DMIXTWO_ALLOW_PACKAGE=ON, or run cpack -D CPACK_MIXTWO_ALLOW_PACKAGE=ON."
  )
endif()
# End of AI-generated text.
set(GIT_DESCRIBE "${CPACK_GIT_DESCRIBE}")
set(GIT_COMMIT_DATE ${CPACK_GIT_COMMIT_DATE})
set(CMAKE_CURRENT_SOURCE_DIR "${CPACK_SOURCE_DIR}")
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake/modules")
include(GitInfo)

if(NOT GIT_DESCRIBE)
  set(PACKAGE_VERSION "${CPACK_MIXXX_VERSION}-unknown")
else()
  set(PACKAGE_VERSION "${GIT_DESCRIBE}")
endif()
set(
  CPACK_PACKAGE_FILE_NAME
  # Mix Two: the file name of a package.
  "mix-two-${CPACK_PACKAGE_VERSION}-${CPACK_SYSTEM_PROCESSOR}"
)
set(CPACK_SOURCE_PACKAGE_FILE_NAME "${CPACK_PACKAGE_FILE_NAME}-source")

# The upstream version must not contain hyphen
# . for normal versioning + for advance and ~ for decline the version
# dpkg --compare-versions 2.3~alpha~1234~g8163 lt 2.3~beta~1234~g8163 && echo true
# dpkg --compare-versions 2.3~beta~1234~g8163 lt 2.3.0 && echo true
# dpkg --compare-versions 2.3.0 lt 2.3.0+2345+g163  && echo true
if(PACKAGE_VERSION MATCHES "^[0-9]+\\.[0-9]+[A-Za-z0-9.+~-]*$")
  if(PACKAGE_VERSION MATCHES "(alpha|beta)")
    string(REPLACE "-" "~" CPACK_DEBIAN_PACKAGE_VERSION "${PACKAGE_VERSION}")
  else()
    string(REPLACE "-g" "+g" CPACK_DEBIAN_PACKAGE_VERSION "${PACKAGE_VERSION}")
    string(
      REPLACE
      "-"
      "+r"
      CPACK_DEBIAN_PACKAGE_VERSION
      "${CPACK_DEBIAN_PACKAGE_VERSION}"
    )
  endif()
else()
  string(REPLACE "-" "~" CPACK_DEBIAN_PACKAGE_VERSION "${CPACK_MIXXX_VERSION}")
endif()
# Mix Two: the package version is <major>.<minor>.<commit count> (see
# CMakeLists.txt). It only grows, so an installer or .deb always upgrades the
# one before it. The internal version of the app stays 2.7.x.
if(CPACK_MIXTWO_BUILD_NUMBER)
  set(CPACK_DEBIAN_PACKAGE_VERSION "${CPACK_PACKAGE_VERSION}")
endif()
if(CPACK_MIXTWO_BUILD_NUMBER GREATER 65535)
  message(
    FATAL_ERROR
    "Mix Two: the commit count ${CPACK_MIXTWO_BUILD_NUMBER} is too large for an MSI version (65535)"
  )
endif()
if(NOT CPACK_MIXTWO_BUILD_NUMBER)
  message(
    FATAL_ERROR
    "Mix Two: no commit count (Git missing or a shallow clone); the package version would not grow"
  )
endif()

if(CPACK_GENERATOR STREQUAL "DEB")
  set(CPACK_INSTALL_SCRIPT ${CPACK_DEBIAN_INSTALL_SCRIPT})
endif()

if(CPACK_GENERATOR STREQUAL "External")
  if(DEB_SOURCEPKG OR DEB_UPLOAD_PPA OR DEB_BUILD)
    set(CPACK_EXTERNAL_ENABLE_STAGING true)
    set(CPACK_INSTALLED_DIRECTORIES "${CPACK_DEBIAN_SOURCE_DIR};/")
    set(CPACK_IGNORE_FILES "${CPACK_SOURCE_IGNORE_FILES}")
    set(CPACK_INSTALL_CMAKE_PROJECTS "")
    set(CPACK_EXTERNAL_PACKAGE_SCRIPT "${CPACK_DEBIAN_UPLOAD_PPA_SCRIPT}")
  endif()
endif()

if(CPACK_GENERATOR STREQUAL "AppImage")
  # The AppImage desktop file regenerates Exec= to "mixtwo" (it must refer to the
  # binary by basename only, as CPack matches it against an installed file).
  set(CPACK_APPIMAGE_DESKTOP_FILE "mixxx-appimage.desktop")
  # CPACK_PACKAGE_ICON must be the bare file name of an installed icon matching
  # the Icon= key in the desktop file (Mix Two: the app id).
  set(CPACK_PACKAGE_ICON "io.github.ips_ux.MixTwo.png")
endif()
