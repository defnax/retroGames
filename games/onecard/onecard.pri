# One Card – 2 to 4 players, bots fill empty seats.
# Everything of the game lives in this folder; the core only sees
# OneCardModule (registered in OneCardModule.cpp).

# Sound effects use QSoundEffect.
QT += multimedia

SOURCES += \
	$$PWD/OneCardBot.cpp \
	$$PWD/OneCardColorDialog.cpp \
	$$PWD/OneCardEngine.cpp \
	$$PWD/OneCardGame.cpp \
	$$PWD/OneCardModule.cpp \
	$$PWD/OneCardProtocol.cpp \
	$$PWD/OneCardSound.cpp \
	$$PWD/OneCardTable.cpp \
	$$PWD/OneCardWidgets.cpp

HEADERS += \
	$$PWD/OneCardBot.h \
	$$PWD/OneCardColorDialog.h \
	$$PWD/OneCardEngine.h \
	$$PWD/OneCardGame.h \
	$$PWD/OneCardProtocol.h \
	$$PWD/OneCardSound.h \
	$$PWD/OneCardTable.h \
	$$PWD/OneCardWidgets.h

FORMS += \
	$$PWD/OneCardColorDialog.ui \
	$$PWD/OneCardTable.ui

RESOURCES += $$PWD/RetroGames_onecard.qrc
