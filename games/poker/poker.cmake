# games/poker/poker.cmake – the CMake twin of poker.pri (keep both in sync).
# Texas Hold'em (no limit, tournament) – 2 to 10 players, bots fill empty seats.
# Included by the top-level CMakeLists.txt; adds this folder's files to the
# RetroGames plugin.

target_sources(RetroGames PRIVATE
	${CMAKE_CURRENT_LIST_DIR}/PokerBot.cpp
	${CMAKE_CURRENT_LIST_DIR}/PokerEngine.cpp
	${CMAKE_CURRENT_LIST_DIR}/PokerGame.cpp
	${CMAKE_CURRENT_LIST_DIR}/PokerModule.cpp
	${CMAKE_CURRENT_LIST_DIR}/PokerProtocol.cpp
	${CMAKE_CURRENT_LIST_DIR}/PokerSound.cpp
	${CMAKE_CURRENT_LIST_DIR}/PokerStyle.cpp
	${CMAKE_CURRENT_LIST_DIR}/PokerStyleDialog.cpp
	${CMAKE_CURRENT_LIST_DIR}/PokerTable.cpp
	${CMAKE_CURRENT_LIST_DIR}/PokerWidgets.cpp
	${CMAKE_CURRENT_LIST_DIR}/PokerBot.h
	${CMAKE_CURRENT_LIST_DIR}/PokerEngine.h
	${CMAKE_CURRENT_LIST_DIR}/PokerGame.h
	${CMAKE_CURRENT_LIST_DIR}/PokerProtocol.h
	${CMAKE_CURRENT_LIST_DIR}/PokerSound.h
	${CMAKE_CURRENT_LIST_DIR}/PokerStyle.h
	${CMAKE_CURRENT_LIST_DIR}/PokerStyleDialog.h
	${CMAKE_CURRENT_LIST_DIR}/PokerTable.h
	${CMAKE_CURRENT_LIST_DIR}/PokerWidgets.h
	${CMAKE_CURRENT_LIST_DIR}/PokerStyleDialog.ui
	${CMAKE_CURRENT_LIST_DIR}/PokerTable.ui
	${CMAKE_CURRENT_LIST_DIR}/RetroGames_poker.qrc
)
