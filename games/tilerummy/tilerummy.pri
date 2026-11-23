# Tile Rummy (the rummy game with numbered tiles) – 2 to 4 players, bots
# fill empty seats. Everything of the game lives in this folder; the core
# only sees TileRummyModule (registered in TileModule.cpp).

# Sound effects use QSoundEffect.
QT += multimedia

SOURCES += \
	$$PWD/TileBot.cpp \
	$$PWD/TileEngine.cpp \
	$$PWD/TileGame.cpp \
	$$PWD/TileModule.cpp \
	$$PWD/TileProtocol.cpp \
	$$PWD/TileSound.cpp \
	$$PWD/TileTable.cpp \
	$$PWD/TileWidgets.cpp

HEADERS += \
	$$PWD/TileBot.h \
	$$PWD/TileEngine.h \
	$$PWD/TileGame.h \
	$$PWD/TileProtocol.h \
	$$PWD/TileSound.h \
	$$PWD/TileTable.h \
	$$PWD/TileWidgets.h

FORMS += \
	$$PWD/TileTable.ui

RESOURCES += $$PWD/RetroGames_tilerummy.qrc
