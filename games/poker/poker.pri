# Texas Hold'em (no limit, tournament) – 2 to 10 players, bots fill empty seats.
# Table design inspired by PokerTH (drawn in code). Everything of the game
# lives in this folder (cards come from games/common); the core only sees
# PokerModule (registered in PokerModule.cpp).

# Sound effects use QSoundEffect.
QT += multimedia

SOURCES += \
	$$PWD/PokerBot.cpp \
	$$PWD/PokerEngine.cpp \
	$$PWD/PokerGame.cpp \
	$$PWD/PokerModule.cpp \
	$$PWD/PokerProtocol.cpp \
	$$PWD/PokerSound.cpp \
	$$PWD/PokerStyle.cpp \
	$$PWD/PokerStyleDialog.cpp \
	$$PWD/PokerTable.cpp \
	$$PWD/PokerWidgets.cpp

HEADERS += \
	$$PWD/PokerBot.h \
	$$PWD/PokerEngine.h \
	$$PWD/PokerGame.h \
	$$PWD/PokerProtocol.h \
	$$PWD/PokerSound.h \
	$$PWD/PokerStyle.h \
	$$PWD/PokerStyleDialog.h \
	$$PWD/PokerTable.h \
	$$PWD/PokerWidgets.h

FORMS += \
	$$PWD/PokerStyleDialog.ui \
	$$PWD/PokerTable.ui

RESOURCES += $$PWD/RetroGames_poker.qrc
