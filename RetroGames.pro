!include("../Common/retroshare_plugin.pri"): error("Could not include file ../Common/retroshare_plugin.pri")

# Generated files must never be shared between Qt major versions or build modes.
CONFIG(debug, debug|release) {
    RETROGAMES_BUILD_MODE = debug
} else {
    RETROGAMES_BUILD_MODE = release
}
RETROGAMES_GENERATED_DIR = $$OUT_PWD/temp/qt$${QT_MAJOR_VERSION}/$${RETROGAMES_BUILD_MODE}
OBJECTS_DIR = $$RETROGAMES_GENERATED_DIR/obj
MOC_DIR = $$RETROGAMES_GENERATED_DIR/moc
RCC_DIR = $$RETROGAMES_GENERATED_DIR/qrc
UI_DIR = $$RETROGAMES_GENERATED_DIR/ui

greaterThan(QT_MAJOR_VERSION, 4) {
	# Qt 5 and Qt 6
	QT += widgets
}

############################ RetroGames own version ##############################
# Version numbers are in retrogames_version.h.in; the git commit is read here.
RETROGAMES_GIT_REV = 0000000
exists($$PWD/.git/HEAD) {
	RETROGAMES_GIT_SHA = $$cat($$PWD/.git/HEAD)
	contains(RETROGAMES_GIT_SHA, "ref:"): RETROGAMES_GIT_SHA = $$cat($$PWD/.git/$$last(RETROGAMES_GIT_SHA))
	!isEmpty(RETROGAMES_GIT_SHA): RETROGAMES_GIT_REV = $$str_member($$RETROGAMES_GIT_SHA, 0, 6)
	# re-run qmake on the next "make" after a commit, pull or checkout
	QMAKE_INTERNAL_INCLUDED_FILES += $$PWD/.git/HEAD $$PWD/.git/logs/HEAD
}
QMAKE_SUBSTITUTES += retrogames_version.h.in
INCLUDEPATH += $$OUT_PWD

CONFIG += qt uic qrc resources c++17
DESTDIR = lib
TARGET = RetroGames

DEPENDPATH  += ../../retroshare-gui/src/temp/ui ../../libretroshare/src
INCLUDEPATH += ../../retroshare-gui/src/temp/ui ../../libretroshare/src
INCLUDEPATH += ../../retroshare-gui/src/retroshare-gui
INCLUDEPATH += $$PWD

QMAKE_CXXFLAGS *= -Wall

# RapidJSON 1.1.0 contains an assignment operator that modifies const members.
# GCC 15 checks this eagerly in template bodies, even when it is never used.
greaterThan(QMAKE_GCC_MAJOR_VERSION, 14) {
	QMAKE_CXXFLAGS += -Wno-template-body
}

################################### CORE ###########################################
# Plugin entry, GXS tunnel client, tables, lobby. Knows nothing about any game.

SOURCES += \
	RetroGamesPlugin.cpp \
	core/GameAvatar.cpp \
	core/GameDebug.cpp \
	core/GameManager.cpp \
	core/GamePlayers.cpp \
	core/GameProtocol.cpp \
	core/GameRegistry.cpp \
	core/GameSettings.cpp \
	core/GameSession.cpp \
	core/GameTunnelService.cpp \
	gui/GameDebugDialog.cpp \
	gui/GameSettingsDialog.cpp \
	gui/GameTableDebugDialog.cpp \
	gui/GameWindow.cpp \
	gui/IncomingInviteDialog.cpp \
	gui/PlayerItemDelegate.cpp \
	gui/RetroGamesPage.cpp \
	gui/RetroGamesUserNotify.cpp

HEADERS += \
	RetroGamesPlugin.h \
	core/GameAvatar.h \
	core/GameDebug.h \
	core/GameIdentity.h \
	core/GameManager.h \
	core/GamePlayers.h \
	core/GameModule.h \
	core/GameProtocol.h \
	core/GameRegistry.h \
	core/GameSettings.h \
	core/GameSession.h \
	core/GameTunnelService.h \
	gui/GameDebugDialog.h \
	gui/GameSettingsDialog.h \
	gui/GameTableDebugDialog.h \
	gui/GameWindow.h \
	gui/IncomingInviteDialog.h \
	gui/PlayerItemDelegate.h \
	gui/RetroGamesPage.h \
	gui/RetroGamesUserNotify.h

FORMS += \
	gui/GameDebugDialog.ui \
	gui/GameSettingsDialog.ui \
	gui/GameTableDebugDialog.ui \
	gui/GameWindow.ui \
	gui/IncomingInviteDialog.ui \
	gui/RetroGamesPage.ui

RESOURCES += gui/RetroGames_images.qrc

# Translations: "lupdate RetroGames.pro" updates lang/*.ts from the sources;
# the build compiles them (lrelease) and embeds the .qm files under :/lang/.
TRANSLATIONS += \
	lang/RetroGames_ca_ES.ts \
	lang/RetroGames_cs.ts \
	lang/RetroGames_da.ts \
	lang/RetroGames_de.ts \
	lang/RetroGames_el.ts \
	lang/RetroGames_es.ts \
	lang/RetroGames_fi.ts \
	lang/RetroGames_fr.ts \
	lang/RetroGames_hu.ts \
	lang/RetroGames_it.ts \
	lang/RetroGames_ja_JP.ts \
	lang/RetroGames_ko.ts \
	lang/RetroGames_nl.ts \
	lang/RetroGames_pl.ts \
	lang/RetroGames_ru.ts \
	lang/RetroGames_sv.ts \
	lang/RetroGames_tr.ts \
	lang/RetroGames_zh_CN.ts \
	lang/RetroGames_bg.ts \
	lang/RetroGames_cy.ts \
	lang/RetroGames_et.ts \
	lang/RetroGames_ga.ts \
	lang/RetroGames_hr.ts \
	lang/RetroGames_lt.ts \
	lang/RetroGames_lv.ts \
	lang/RetroGames_mt.ts \
	lang/RetroGames_nb.ts \
	lang/RetroGames_pt.ts \
	lang/RetroGames_ro.ts \
	lang/RetroGames_sk.ts \
	lang/RetroGames_sl.ts \
	lang/RetroGames_sr.ts \
	lang/RetroGames_zh_TW.ts
# Only with Qt's Linguist tools (MSYS2: mingw-w64-x86_64-qt5-tools); without
# them the plugin builds in English only.
# MSYS2 names the tools lrelease-qt5.exe / lupdate-qt5.exe.
exists($$[QT_HOST_BINS]/lrelease-qt5.exe)|exists($$[QT_HOST_BINS]/lrelease-qt5) {
	QT_TOOL.lrelease.binary = $$[QT_HOST_BINS]/lrelease-qt5
	win32: QT_TOOL.lrelease.binary = $${QT_TOOL.lrelease.binary}.exe
}
!isEmpty(QT_TOOL.lrelease.binary)|exists($$[QT_HOST_BINS]/lrelease)|exists($$[QT_HOST_BINS]/lrelease.exe) {
	CONFIG += lrelease embed_translations
	QM_FILES_RESOURCE_PREFIX = /lang
} else {
	message("RetroGames: lrelease not found in $$[QT_HOST_BINS], building without translations")
}

# dladdr/dlopen pin the plugin in memory (RetroGamesPlugin.cpp)
unix:LIBS += $$QMAKE_LIBS_DYNLOAD

################################### GAMES ##########################################
# Each game lives in games/<name>/ with its own .pri. To add a game, add one
# line here (see README.md).

# Shared by the card games (painted deck, Appearance dialog, widgets).
include(games/common/common.pri)

include(games/onecard/onecard.pri)
include(games/hearts/hearts.pri)
include(games/rummy/rummy.pri)
include(games/poker/poker.pri)
include(games/tilerummy/tilerummy.pri)
