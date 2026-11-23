# Hearts – exactly 4 players, bots fill empty seats.
# Everything of the game lives in this folder; the core only sees
# HeartsModule (registered in HeartsModule.cpp).

# Sound effects use QSoundEffect.
QT += multimedia

SOURCES += \
	$$PWD/HeartsBot.cpp \
	$$PWD/HeartsEngine.cpp \
	$$PWD/HeartsGame.cpp \
	$$PWD/HeartsModule.cpp \
	$$PWD/HeartsProtocol.cpp \
	$$PWD/HeartsSound.cpp \
	$$PWD/HeartsTable.cpp \
	$$PWD/HeartsWidgets.cpp

HEADERS += \
	$$PWD/HeartsBot.h \
	$$PWD/HeartsEngine.h \
	$$PWD/HeartsGame.h \
	$$PWD/HeartsProtocol.h \
	$$PWD/HeartsSound.h \
	$$PWD/HeartsTable.h \
	$$PWD/HeartsWidgets.h

FORMS += \
	$$PWD/HeartsTable.ui

RESOURCES += $$PWD/RetroGames_hearts.qrc
