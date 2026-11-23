# games/tilerummy/tilerummy.cmake – the CMake twin of tilerummy.pri (keep both in sync).
# Tile Rummy (the rummy game with numbered tiles) – 2 to 4 players, bots fill empty seats.
# Included by the top-level CMakeLists.txt; adds this folder's files to the
# RetroGames plugin.

target_sources(RetroGames PRIVATE
	${CMAKE_CURRENT_LIST_DIR}/TileBot.cpp
	${CMAKE_CURRENT_LIST_DIR}/TileEngine.cpp
	${CMAKE_CURRENT_LIST_DIR}/TileGame.cpp
	${CMAKE_CURRENT_LIST_DIR}/TileModule.cpp
	${CMAKE_CURRENT_LIST_DIR}/TileProtocol.cpp
	${CMAKE_CURRENT_LIST_DIR}/TileSound.cpp
	${CMAKE_CURRENT_LIST_DIR}/TileTable.cpp
	${CMAKE_CURRENT_LIST_DIR}/TileWidgets.cpp
	${CMAKE_CURRENT_LIST_DIR}/TileBot.h
	${CMAKE_CURRENT_LIST_DIR}/TileEngine.h
	${CMAKE_CURRENT_LIST_DIR}/TileGame.h
	${CMAKE_CURRENT_LIST_DIR}/TileProtocol.h
	${CMAKE_CURRENT_LIST_DIR}/TileSound.h
	${CMAKE_CURRENT_LIST_DIR}/TileTable.h
	${CMAKE_CURRENT_LIST_DIR}/TileWidgets.h
	${CMAKE_CURRENT_LIST_DIR}/TileTable.ui
	${CMAKE_CURRENT_LIST_DIR}/RetroGames_tilerummy.qrc
)
