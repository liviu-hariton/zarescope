# SPDX-License-Identifier: GPL-3.0-or-later
#
# Zarescope.app: the macOS application bundle.
#
#   Contents/MacOS/Zarescope                 the executable
#   Contents/Resources/zarescope.tokens.json the design tokens
#   Contents/Resources/presets.json          presets (resources/presets.json)
#   Contents/Resources/sat_catalog.json      satellites (resources/sat_catalog.json)
#   Contents/Resources/bandplan.json         the scanner's band plan (resources/bandplan.json)
#   Contents/Resources/channels.json         the scanner's channel lists (resources/channels.json)
#   Contents/Resources/antenna_types.json    the antenna profile's types (resources/antenna_types.json)
#   Contents/Resources/fonts/                Inter, JetBrains Mono and their licences
#   Contents/Resources/help/                 the user guide (guide.en.md, guide.ro.md)
#   Contents/Resources/Zarescope.icns        built from design/brand/app-icon
#
# The bundle lands at build/Zarescope.app.

# The app icon, built from the iconset with macOS's iconutil at build time.
set(ZARESCOPE_ICONSET "${PROJECT_SOURCE_DIR}/design/brand/app-icon/Zarescope.iconset")
set(ZARESCOPE_ICNS "${CMAKE_CURRENT_BINARY_DIR}/Zarescope.icns")
file(GLOB ZARESCOPE_ICONSET_PNGS CONFIGURE_DEPENDS "${ZARESCOPE_ICONSET}/*.png")
add_custom_command(
    OUTPUT "${ZARESCOPE_ICNS}"
    COMMAND iconutil -c icns -o "${ZARESCOPE_ICNS}" "${ZARESCOPE_ICONSET}"
    DEPENDS ${ZARESCOPE_ICONSET_PNGS}
    COMMENT "Building Zarescope.icns from the iconset"
    VERBATIM)
set_source_files_properties("${ZARESCOPE_ICNS}" PROPERTIES MACOSX_PACKAGE_LOCATION "Resources")

set(ZARESCOPE_PRESETS_FILE "${PROJECT_SOURCE_DIR}/resources/presets.json")
set(ZARESCOPE_CATALOG_FILE "${PROJECT_SOURCE_DIR}/resources/sat_catalog.json")
set(ZARESCOPE_BANDPLAN_FILE "${PROJECT_SOURCE_DIR}/resources/bandplan.json")
set(ZARESCOPE_CHANNELS_FILE "${PROJECT_SOURCE_DIR}/resources/channels.json")
set(ZARESCOPE_ANTENNA_TYPES_FILE "${PROJECT_SOURCE_DIR}/resources/antenna_types.json")
set_source_files_properties("${ZARESCOPE_TOKENS_FILE}" "${ZARESCOPE_PRESETS_FILE}" "${ZARESCOPE_CATALOG_FILE}"
    "${ZARESCOPE_BANDPLAN_FILE}" "${ZARESCOPE_CHANNELS_FILE}" "${ZARESCOPE_ANTENNA_TYPES_FILE}"
    PROPERTIES MACOSX_PACKAGE_LOCATION "Resources")

# The user guide, in each language (the Help tab reads it).
file(GLOB ZARESCOPE_HELP_FILES CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/resources/help/*.md")
set_source_files_properties(${ZARESCOPE_HELP_FILES} PROPERTIES MACOSX_PACKAGE_LOCATION "Resources/help")

file(GLOB ZARESCOPE_FONT_FILES CONFIGURE_DEPENDS
    "${ZARESCOPE_FONTS_DIR}/*.ttf"
    "${ZARESCOPE_FONTS_DIR}/*-OFL.txt")
set_source_files_properties(${ZARESCOPE_FONT_FILES} PROPERTIES MACOSX_PACKAGE_LOCATION "Resources/fonts")

add_executable(Zarescope MACOSX_BUNDLE
    main.cpp
    App.h App.cpp
    "${ZARESCOPE_ICNS}"
    "${ZARESCOPE_TOKENS_FILE}"
    "${ZARESCOPE_PRESETS_FILE}"
    "${ZARESCOPE_CATALOG_FILE}"
    "${ZARESCOPE_BANDPLAN_FILE}"
    "${ZARESCOPE_CHANNELS_FILE}"
    "${ZARESCOPE_ANTENNA_TYPES_FILE}"
    ${ZARESCOPE_FONT_FILES}
    ${ZARESCOPE_HELP_FILES})

# The year of the build, for the copyright line. CMake honours
# SOURCE_DATE_EPOCH here, so reproducible builds stay reproducible.
string(TIMESTAMP ZARESCOPE_BUILD_YEAR "%Y" UTC)

set_target_properties(Zarescope PROPERTIES
    OUTPUT_NAME "Zarescope"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    MACOSX_BUNDLE_INFO_PLIST "${PROJECT_SOURCE_DIR}/cmake/Info.plist.in"
    MACOSX_BUNDLE_GUI_IDENTIFIER "eu.zarescope.Zarescope"
    MACOSX_BUNDLE_BUNDLE_NAME "Zarescope"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    MACOSX_BUNDLE_ICON_FILE "Zarescope.icns"
    MACOSX_BUNDLE_COPYRIGHT "© ${ZARESCOPE_BUILD_YEAR} Liviu Hariton. GPL-3.0-or-later.")

target_compile_definitions(Zarescope PRIVATE ZARESCOPE_VERSION="${PROJECT_VERSION}"
    ZARESCOPE_BUILD_YEAR=${ZARESCOPE_BUILD_YEAR})
target_link_libraries(Zarescope PRIVATE zarescope_ui zarescope_appcore zarescope_store zarescope_net
    zarescope_os zarescope_platform)
zarescope_set_warnings(Zarescope)
