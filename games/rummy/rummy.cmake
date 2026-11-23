# games/rummy/rummy.cmake – the CMake twin of rummy.pri (keep both in sync).
# Rummy – 2, 3 or 4 players, bots fill empty seats.
# Included by the top-level CMakeLists.txt; adds this folder's files to the
# RetroGames plugin.

target_sources(RetroGames PRIVATE
	${CMAKE_CURRENT_LIST_DIR}/RummyBot.cpp
	${CMAKE_CURRENT_LIST_DIR}/RummyEngine.cpp
	${CMAKE_CURRENT_LIST_DIR}/RummyGame.cpp
	${CMAKE_CURRENT_LIST_DIR}/RummyModule.cpp
	${CMAKE_CURRENT_LIST_DIR}/RummyProtocol.cpp
	${CMAKE_CURRENT_LIST_DIR}/RummySound.cpp
	${CMAKE_CURRENT_LIST_DIR}/RummyTable.cpp
	${CMAKE_CURRENT_LIST_DIR}/RummyWidgets.cpp
	${CMAKE_CURRENT_LIST_DIR}/RummyBot.h
	${CMAKE_CURRENT_LIST_DIR}/RummyEngine.h
	${CMAKE_CURRENT_LIST_DIR}/RummyGame.h
	${CMAKE_CURRENT_LIST_DIR}/RummyProtocol.h
	${CMAKE_CURRENT_LIST_DIR}/RummySound.h
	${CMAKE_CURRENT_LIST_DIR}/RummyTable.h
	${CMAKE_CURRENT_LIST_DIR}/RummyWidgets.h
	${CMAKE_CURRENT_LIST_DIR}/RummyTable.ui
	${CMAKE_CURRENT_LIST_DIR}/RetroGames_rummy.qrc
)
