# plugins/retroGames/CMakeLists.txt
#
# CMake build of the RetroGames plugin (the twin of RetroGames.pro; keep the
# file lists of both in sync). Works from the RetroShare super-project
# (add_subdirectory(retroGames) next to RetroChess) and standalone:
#
#   cmake -S plugins/retroGames -B build-retroGames
#   cmake --build build-retroGames
#
# Each game lives in games/<name>/ with its own <name>.cmake next to its .pri;
# to add a game, add one include() line in the GAMES section below.

cmake_minimum_required(VERSION 3.18)
project(RetroGamesPlugin LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT DEFINED QT_VERSION_MAJOR)
    find_package(Qt6 QUIET COMPONENTS Core)
    if(Qt6_FOUND)
        set(QT_VERSION_MAJOR 6)
    else()
        find_package(Qt5 COMPONENTS Core REQUIRED)
        set(QT_VERSION_MAJOR 5)
    endif()
endif()
# Multimedia: the sound effects of the games (QSoundEffect).
find_package(Qt${QT_VERSION_MAJOR} COMPONENTS Core Gui Widgets Multimedia REQUIRED)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

################################### CORE ###########################################
# Plugin entry, GXS tunnel client, tables, lobby. Knows nothing about any game.

add_library(RetroGames MODULE
    RetroGamesPlugin.cpp
    core/GameAvatar.cpp
    core/GameDebug.cpp
    core/GameManager.cpp
    core/GamePlayers.cpp
    core/GameProtocol.cpp
    core/GameRegistry.cpp
    core/GameSettings.cpp
    core/GameSession.cpp
    core/GameTunnelService.cpp
    gui/GameDebugDialog.cpp
    gui/GameSettingsDialog.cpp
    gui/GameTableDebugDialog.cpp
    gui/GameWindow.cpp
    gui/IncomingInviteDialog.cpp
    gui/PlayerItemDelegate.cpp
    gui/RetroGamesPage.cpp
    gui/RetroGamesUserNotify.cpp

    RetroGamesPlugin.h
    core/GameAvatar.h
    core/GameDebug.h
    core/GameIdentity.h
    core/GameManager.h
    core/GamePlayers.h
    core/GameModule.h
    core/GameProtocol.h
    core/GameRegistry.h
    core/GameSettings.h
    core/GameSession.h
    core/GameTunnelService.h
    gui/GameDebugDialog.h
    gui/GameSettingsDialog.h
    gui/GameTableDebugDialog.h
    gui/GameWindow.h
    gui/IncomingInviteDialog.h
    gui/PlayerItemDelegate.h
    gui/RetroGamesPage.h
    gui/RetroGamesUserNotify.h

    gui/GameDebugDialog.ui
    gui/GameSettingsDialog.ui
    gui/GameTableDebugDialog.ui
    gui/GameWindow.ui
    gui/IncomingInviteDialog.ui
    gui/RetroGamesPage.ui

    gui/RetroGames_images.qrc
)

################################### GAMES ##########################################
# Games register themselves with RETROGAMES_REGISTER_GAME (static objects), which
# works because their files are compiled straight into the plugin module.

# Shared by the card games (painted deck, Appearance dialog, widgets).
include(games/common/common.cmake)

include(games/onecard/onecard.cmake)
include(games/hearts/hearts.cmake)
include(games/rummy/rummy.cmake)
include(games/poker/poker.cmake)
include(games/tilerummy/tilerummy.cmake)

################################### BUILD ##########################################

# --- RetroGames own version (numbers in retrogames_version.h.in) -------------
set(RETROGAMES_GIT_REV 0000000)
find_package(Git QUIET)
if(GIT_FOUND AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/.git/HEAD")
    execute_process(COMMAND "${GIT_EXECUTABLE}" rev-parse --short=7 HEAD
                    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
                    OUTPUT_VARIABLE RETROGAMES_GIT_REV OUTPUT_STRIP_TRAILING_WHITESPACE)
    # re-run CMake after a commit, pull or checkout
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
                 "${CMAKE_CURRENT_SOURCE_DIR}/.git/HEAD" "${CMAKE_CURRENT_SOURCE_DIR}/.git/logs/HEAD")
endif()
# The template uses qmake's $$RETROGAMES_GIT_REV syntax
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/retrogames_version.h.in" RETROGAMES_VERSION_H)
string(REPLACE "$$RETROGAMES_GIT_REV" "${RETROGAMES_GIT_REV}" RETROGAMES_VERSION_H "${RETROGAMES_VERSION_H}")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/retrogames_version.h.tmp" "${RETROGAMES_VERSION_H}")
configure_file("${CMAKE_CURRENT_BINARY_DIR}/retrogames_version.h.tmp"
               "${CMAKE_CURRENT_BINARY_DIR}/retrogames_version.h" COPYONLY)

set_target_properties(RetroGames PROPERTIES
    PREFIX "lib"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/plugins"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/plugins"
)

# Resolve the RetroShare super-project root so this file works both from the
# super-project (add_subdirectory) and standalone (cmake run in this dir),
# as long as the plugin lives in <root>/plugins/retroGames.
get_filename_component(RS_SUPERPROJECT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(WIN32)
    target_compile_definitions(RetroGames PRIVATE WINDOWS_SYS)

    # A Windows DLL has to resolve every symbol at link time, so it links
    # against RetroShare itself: the CMake targets in the super-project, or the
    # import libraries of a RetroShare build tree when standalone (MinGW writes
    # libretroshare.dll.a and libretroshare-gui.dll.a).
    if(TARGET retroshare AND TARGET retroshare-gui)
        target_link_libraries(RetroGames PRIVATE retroshare retroshare-gui)
    else()
        set(RS_BUILD_DIR "${RS_SUPERPROJECT_ROOT}/Build-cmake" CACHE PATH
            "RetroShare build directory to link against when building standalone")

        find_library(RS_LIBRETROSHARE_IMPLIB NAMES retroshare
                     HINTS "${RS_BUILD_DIR}/libretroshare" NO_DEFAULT_PATH)
        find_library(RS_GUI_IMPLIB NAMES retroshare-gui
                     HINTS "${RS_BUILD_DIR}/retroshare-gui" NO_DEFAULT_PATH)

        if(NOT RS_LIBRETROSHARE_IMPLIB OR NOT RS_GUI_IMPLIB)
            message(FATAL_ERROR
                "Standalone Windows build needs the import libraries of a built "
                "RetroShare. Looked in ${RS_BUILD_DIR} for libretroshare.dll.a and "
                "libretroshare-gui.dll.a. Build RetroShare first, or point "
                "-DRS_BUILD_DIR=<its build directory> at it.")
        endif()

        message(STATUS "RetroGames: standalone Windows link against ${RS_BUILD_DIR}")
        target_link_libraries(RetroGames PRIVATE
            "${RS_LIBRETROSHARE_IMPLIB}" "${RS_GUI_IMPLIB}")
    endif()
endif()

target_link_libraries(RetroGames PRIVATE
    Qt${QT_VERSION_MAJOR}::Core
    Qt${QT_VERSION_MAJOR}::Gui
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::Multimedia
)
# dladdr/dlopen pin the plugin in memory (RetroGamesPlugin.cpp); empty on Windows.
target_link_libraries(RetroGames PRIVATE ${CMAKE_DL_LIBS})

# --- Translations (lang/*.ts, as TRANSLATIONS in RetroGames.pro) -------------
# lrelease compiles them at build time; the .qm files go into the plugin under
# :/lang/ (RetroGamesPlugin::qt_translator). "retrogames_lupdate" updates the
# .ts files from the sources. Without Qt's LinguistTools the plugin builds in
# English only.
set(RETROGAMES_TS
    lang/RetroGames_ca_ES.ts
    lang/RetroGames_cs.ts
    lang/RetroGames_da.ts
    lang/RetroGames_de.ts
    lang/RetroGames_el.ts
    lang/RetroGames_es.ts
    lang/RetroGames_fi.ts
    lang/RetroGames_fr.ts
    lang/RetroGames_hu.ts
    lang/RetroGames_it.ts
    lang/RetroGames_ja_JP.ts
    lang/RetroGames_ko.ts
    lang/RetroGames_nl.ts
    lang/RetroGames_pl.ts
    lang/RetroGames_ru.ts
    lang/RetroGames_sv.ts
    lang/RetroGames_tr.ts
    lang/RetroGames_zh_CN.ts
    lang/RetroGames_bg.ts
    lang/RetroGames_cy.ts
    lang/RetroGames_et.ts
    lang/RetroGames_ga.ts
    lang/RetroGames_hr.ts
    lang/RetroGames_lt.ts
    lang/RetroGames_lv.ts
    lang/RetroGames_mt.ts
    lang/RetroGames_nb.ts
    lang/RetroGames_pt.ts
    lang/RetroGames_ro.ts
    lang/RetroGames_sk.ts
    lang/RetroGames_sl.ts
    lang/RetroGames_sr.ts
    lang/RetroGames_zh_TW.ts
)
find_package(Qt${QT_VERSION_MAJOR} QUIET COMPONENTS LinguistTools)
if(Qt${QT_VERSION_MAJOR}LinguistTools_FOUND)
    set_source_files_properties(${RETROGAMES_TS} PROPERTIES OUTPUT_LOCATION "${CMAKE_CURRENT_BINARY_DIR}/lang")
    if(QT_VERSION_MAJOR EQUAL 6)
        qt6_add_translation(RETROGAMES_QM ${RETROGAMES_TS})
    else()
        qt5_add_translation(RETROGAMES_QM ${RETROGAMES_TS})
    endif()
    set(RETROGAMES_LANG_QRC "${CMAKE_CURRENT_BINARY_DIR}/lang/RetroGames_lang.qrc")
    set(_qrc "<RCC>\n  <qresource prefix=\"/lang\">\n")
    foreach(_qm IN LISTS RETROGAMES_QM)
        get_filename_component(_name "${_qm}" NAME)
        string(APPEND _qrc "    <file alias=\"${_name}\">${_qm}</file>\n")
    endforeach()
    string(APPEND _qrc "  </qresource>\n</RCC>\n")
    file(WRITE "${RETROGAMES_LANG_QRC}.tmp" "${_qrc}")
    configure_file("${RETROGAMES_LANG_QRC}.tmp" "${RETROGAMES_LANG_QRC}" COPYONLY)
    # Not through AUTORCC: add_resources makes rcc wait for the .qm files.
    if(QT_VERSION_MAJOR EQUAL 6)
        qt6_add_resources(RETROGAMES_LANG_SRC "${RETROGAMES_LANG_QRC}")
    else()
        qt5_add_resources(RETROGAMES_LANG_SRC "${RETROGAMES_LANG_QRC}")
    endif()
    set_source_files_properties("${RETROGAMES_LANG_QRC}" PROPERTIES SKIP_AUTORCC ON)
    target_sources(RetroGames PRIVATE ${RETROGAMES_LANG_SRC} ${RETROGAMES_QM})

    get_target_property(_lupdate Qt${QT_VERSION_MAJOR}::lupdate IMPORTED_LOCATION)
    if(_lupdate)
        add_custom_target(retrogames_lupdate
            COMMAND "${_lupdate}" -no-obsolete -locations relative
                    RetroGamesPlugin.cpp core gui games -ts ${RETROGAMES_TS}
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
            COMMENT "Updating lang/*.ts from the sources")
    endif()
else()
    message(STATUS "RetroGames: Qt LinguistTools not found, building without translations")
endif()

target_compile_definitions(RetroGames PRIVATE RS_NO_WARN_DEPRECATED)

# Must match the host build: RS_USE_CALENDAR adds a member to RsPlugInInterfaces
# (retroshare/rsplugin.h) before mGxsTunnels, so a plugin built without it reads
# the wrong pointer and crashes at startup. ON by default, like libretroshare.
option(RS_USE_CALENDAR "Build against a RetroShare with the GXS Calendar service (default in CMake builds)" ON)
if(RS_USE_CALENDAR)
    target_compile_definitions(RetroGames PRIVATE RS_USE_CALENDAR)
endif()

target_compile_options(RetroGames PRIVATE
    $<$<CXX_COMPILER_ID:GNU>:-Wall;-Wextra;-Wno-deprecated-declarations>
    $<$<AND:$<CXX_COMPILER_ID:GNU>,$<VERSION_GREATER_EQUAL:$<CXX_COMPILER_VERSION>,15>>:-Wno-template-body>
)

if(RS_DEVELOPMENT_BUILD)
    target_compile_options(RetroGames PRIVATE $<$<CXX_COMPILER_ID:GNU>:-g;-O0>)
endif()

# The plugin root first: sources include "core/…", "gui/…" and "games/…/…",
# and the promoted widgets in the .ui files use those paths too.
target_include_directories(RetroGames PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_BINARY_DIR}   # generated retrogames_version.h
    ${RS_SUPERPROJECT_ROOT}/libretroshare/src
    ${RS_SUPERPROJECT_ROOT}/retroshare-gui/src
    ${RS_SUPERPROJECT_ROOT}/retroshare-gui/src/gui
    ${RS_SUPERPROJECT_ROOT}/supportlibs/rapidjson/include
)

install(TARGETS RetroGames DESTINATION lib/retroshare/plugins)

################################### TESTS ##########################################
# Engine and bot tests, plain C++ without Qt or RetroShare:
#   cmake -B build -DRETROGAMES_BUILD_TESTS=ON && cmake --build build && ctest --test-dir build

option(RETROGAMES_BUILD_TESTS "Build the engine tests of the games (no Qt needed)" OFF)
if(RETROGAMES_BUILD_TESTS)
    enable_testing()
    foreach(game onecard hearts rummy poker tilerummy)
        if(game STREQUAL "onecard")
            set(prefix OneCard)
        elseif(game STREQUAL "tilerummy")
            set(prefix Tile)
        else()
            string(SUBSTRING "${game}" 0 1 first)
            string(TOUPPER "${first}" first)
            string(SUBSTRING "${game}" 1 -1 rest)
            set(prefix "${first}${rest}")
        endif()
        add_executable(${game}_engine_test
            tests/${game}_engine_test.cpp
            games/${game}/${prefix}Engine.cpp
            games/${game}/${prefix}Bot.cpp
        )
        set_target_properties(${game}_engine_test PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
        target_include_directories(${game}_engine_test PRIVATE games/${game})
        add_test(NAME ${game}_engine COMMAND ${game}_engine_test)
    endforeach()
endif()
