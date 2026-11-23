# games/hearts/hearts.cmake – the CMake twin of hearts.pri (keep both in sync).
# Hearts – exactly 4 players, bots fill empty seats.
# Included by the top-level CMakeLists.txt; adds this folder's files to the
# RetroGames plugin.

target_sources(RetroGames PRIVATE
	${CMAKE_CURRENT_LIST_DIR}/HeartsBot.cpp
	${CMAKE_CURRENT_LIST_DIR}/HeartsEngine.cpp
	${CMAKE_CURRENT_LIST_DIR}/HeartsGame.cpp
	${CMAKE_CURRENT_LIST_DIR}/HeartsModule.cpp
	${CMAKE_CURRENT_LIST_DIR}/HeartsProtocol.cpp
	${CMAKE_CURRENT_LIST_DIR}/HeartsSound.cpp
	${CMAKE_CURRENT_LIST_DIR}/HeartsTable.cpp
	${CMAKE_CURRENT_LIST_DIR}/HeartsWidgets.cpp
	${CMAKE_CURRENT_LIST_DIR}/HeartsBot.h
	${CMAKE_CURRENT_LIST_DIR}/HeartsEngine.h
	${CMAKE_CURRENT_LIST_DIR}/HeartsGame.h
	${CMAKE_CURRENT_LIST_DIR}/HeartsProtocol.h
	${CMAKE_CURRENT_LIST_DIR}/HeartsSound.h
	${CMAKE_CURRENT_LIST_DIR}/HeartsTable.h
	${CMAKE_CURRENT_LIST_DIR}/HeartsWidgets.h
	${CMAKE_CURRENT_LIST_DIR}/HeartsTable.ui
	${CMAKE_CURRENT_LIST_DIR}/RetroGames_hearts.qrc
)
