# Rummy – 2, 3 or 4 players, bots fill empty seats.
# Everything of the game lives in this folder (cards come from games/common);
# the core only sees RummyModule (registered in RummyModule.cpp).

# Sound effects use QSoundEffect.
QT += multimedia

SOURCES += \
	$$PWD/RummyBot.cpp \
	$$PWD/RummyEngine.cpp \
	$$PWD/RummyGame.cpp \
	$$PWD/RummyModule.cpp \
	$$PWD/RummyProtocol.cpp \
	$$PWD/RummySound.cpp \
	$$PWD/RummyTable.cpp \
	$$PWD/RummyWidgets.cpp

HEADERS += \
	$$PWD/RummyBot.h \
	$$PWD/RummyEngine.h \
	$$PWD/RummyGame.h \
	$$PWD/RummyProtocol.h \
	$$PWD/RummySound.h \
	$$PWD/RummyTable.h \
	$$PWD/RummyWidgets.h

FORMS += \
	$$PWD/RummyTable.ui

RESOURCES += $$PWD/RetroGames_rummy.qrc
