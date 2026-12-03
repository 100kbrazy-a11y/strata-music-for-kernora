cmake_minimum_required(VERSION 3.21)

# the version comes from the top entry of release.json (CI passes it; local builds read it)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/release.json" RELEASE_JSON)
string(JSON STRATA_VERSION_DEFAULT GET "${RELEASE_JSON}" releases 0 version)
set(STRATA_VERSION "${STRATA_VERSION_DEFAULT}")   # always the top entry of release.json

project(strata-music VERSION ${STRATA_VERSION} LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets Qml Quick QuickControls2 Multimedia Network DBus Svg Concurrent WebEngineCore WebChannel)
find_package(PkgConfig REQUIRED)
pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET libavformat libavcodec libavutil libswresample)
pkg_check_modules(SOUNDTOUCH REQUIRED IMPORTED_TARGET soundtouch)
pkg_check_modules(QRENCODE REQUIRED IMPORTED_TARGET libqrencode)

set(SOURCES
  src/main.cpp
  src/Decoder.cpp src/Decoder.h
  src/AudioEngine.cpp src/AudioEngine.h
  src/Library.cpp src/Library.h
  src/Models.cpp src/Models.h
  src/Prefs.cpp src/Prefs.h
  src/Theme.cpp src/Theme.h
  src/Player.cpp src/Player.h
  src/ShapeItem.cpp src/ShapeItem.h
  src/Lyrics.cpp src/Lyrics.h
  src/Online.cpp src/Online.h
  src/Integrations.cpp src/Integrations.h
  src/Tools.cpp src/Tools.h
  src/YouTube.cpp src/YtDlp.cpp src/SpectrumView.cpp src/SpectrumView.h src/YouTube.h
  src/Sphere.cpp src/Sphere.h
  src/Frames.cpp src/Frames.h
  src/Icons.h src/Common.h
)

add_executable(strata-music ${SOURCES})
target_compile_definitions(strata-music PRIVATE STRATA_VERSION="${STRATA_VERSION}")
target_link_libraries(strata-music PRIVATE
  Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Multimedia Qt6::Network Qt6::DBus Qt6::Svg
  Qt6::Concurrent Qt6::WebEngineCore Qt6::WebChannel
  PkgConfig::FFMPEG PkgConfig::SOUNDTOUCH PkgConfig::QRENCODE)

# QML, icons, the font, release notes and the YouTube engine are built into the program
file(GLOB_RECURSE QML_FILES RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} qml/*.qml qml/*.js qml/qmldir)
file(GLOB ICON_FILES RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} resources/icons/*.svg)
set(EXTRA_RES resources/fonts/GoogleSansFlex-latin.ttf resources/strata.png release.json)
qt_add_resources(strata-music "qml" PREFIX "/" FILES ${QML_FILES})
qt_add_resources(strata-music "icons" PREFIX "/icons" BASE resources/icons FILES ${ICON_FILES})
qt_add_resources(strata-music "misc" PREFIX "/" FILES resources/strata.png release.json)
qt_add_resources(strata-music "fonts" PREFIX "/fonts" BASE resources/fonts FILES resources/fonts/GoogleSansFlex-latin.ttf)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/engine/dist/engine.js")
  qt_add_resources(strata-music "engine" PREFIX "/" BASE engine/dist FILES engine/dist/engine.js)
else()
  message(WARNING "engine/dist/engine.js is missing: YouTube search and downloads won't work (run: cd engine && npm ci && npx vite build)")
endif()

include(GNUInstallDirs)
install(TARGETS strata-music RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES packaging/strata-music.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES packaging/io.github.strata_music.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
foreach(size 48 64 128 256 512)
  install(FILES packaging/icons/${size}/strata-music.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${size}x${size}/apps)
endforeach()

# ---- .deb packages (cpack -G DEB): the libraries are found by dpkg-shlibdeps, the QML modules and tools are listed here
# Kernora: the icon is painted into every Kernora colour theme on install (and again when Kernora's palettes change)
install(FILES packaging/kernora/strata-music.svg.in DESTINATION ${CMAKE_INSTALL_DATADIR}/strata-music/kernora)
install(PROGRAMS packaging/kernora/strata-kernora-icons packaging/kernora/strata-sphere-firewall DESTINATION ${CMAKE_INSTALL_DATADIR}/strata-music/kernora)

set(CPACK_PACKAGE_NAME "strata-music")
set(CPACK_PACKAGE_VERSION "${STRATA_VERSION}")
set(CPACK_PACKAGE_CONTACT "Strata Music <noreply@github.com>")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Music player in Material 3 Expressive for Kernora OS and Debian")
set(CPACK_DEBIAN_PACKAGE_DESCRIPTION "Music player in Material 3 Expressive for Kernora OS and Debian\n Synced word-by-word lyrics, gapless playback, crossfade, equalizer,\n visualizer, YouTube Music search and downloads, music packs, Discord\n status and media keys, with shapes that morph and drift. Strata Sphere\n pairs it with Strata on Android by QR code: play this computer from your\n phone, move songs between them and sync music both ways.")
set(CPACK_DEBIAN_PACKAGE_SECTION "sound")
set(CPACK_DEBIAN_PACKAGE_HOMEPAGE "https://github.com/100kbrazy-a11y/strata-music-for-kernora")

set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(STRATA_EXTRA_DEPENDS "qml6-module-qtquick, qml6-module-qtquick-controls, qml6-module-qtquick-templates, qml6-module-qtquick-window, qml6-module-qtquick-layouts, qml6-module-qtquick-dialogs, qml6-module-qtqml-workerscript, qml6-module-qtcore, libqt6webenginecore6-bin, ffmpeg, libarchive-tools" CACHE STRING "Packages the app needs at run time that dpkg-shlibdeps can't see")
set(CPACK_DEBIAN_PACKAGE_DEPENDS "${STRATA_EXTRA_DEPENDS}")
set(CPACK_DEBIAN_PACKAGE_CONTROL_EXTRA "${CMAKE_CURRENT_SOURCE_DIR}/packaging/kernora/postinst;${CMAKE_CURRENT_SOURCE_DIR}/packaging/kernora/prerm;${CMAKE_CURRENT_SOURCE_DIR}/packaging/kernora/triggers")
set(CPACK_DEBIAN_PACKAGE_CONTROL_STRICT_PERMISSION TRUE)
set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "pkexec, fonts-noto-core, xdg-desktop-portal")
include(CPack)
