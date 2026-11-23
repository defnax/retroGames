# games/onecard/onecard.cmake – the CMake twin of onecard.pri (keep both in sync).
# One Card – 2 to 4 players, bots fill empty seats.
# Included by the top-level CMakeLists.txt; adds this folder's files to the
# RetroGames plugin.

target_sources(RetroGames PRIVATE
	${CMAKE_CURRENT_LIST_DIR}/OneCardBot.cpp
	${CMAKE_CURRENT_LIST_DIR}/OneCardColorDialog.cpp
	${CMAKE_CURRENT_LIST_DIR}/OneCardEngine.cpp
	${CMAKE_CURRENT_LIST_DIR}/OneCardGame.cpp
	${CMAKE_CURRENT_LIST_DIR}/OneCardModule.cpp
	${CMAKE_CURRENT_LIST_DIR}/OneCardProtocol.cpp
	${CMAKE_CURRENT_LIST_DIR}/OneCardSound.cpp
	${CMAKE_CURRENT_LIST_DIR}/OneCardTable.cpp
	${CMAKE_CURRENT_LIST_DIR}/OneCardWidgets.cpp
	${CMAKE_CURRENT_LIST_DIR}/OneCardBot.h
	${CMAKE_CURRENT_LIST_DIR}/OneCardColorDialog.h
	${CMAKE_CURRENT_LIST_DIR}/OneCardEngine.h
	${CMAKE_CURRENT_LIST_DIR}/OneCardGame.h
	${CMAKE_CURRENT_LIST_DIR}/OneCardProtocol.h
	${CMAKE_CURRENT_LIST_DIR}/OneCardSound.h
	${CMAKE_CURRENT_LIST_DIR}/OneCardTable.h
	${CMAKE_CURRENT_LIST_DIR}/OneCardWidgets.h
	${CMAKE_CURRENT_LIST_DIR}/OneCardColorDialog.ui
	${CMAKE_CURRENT_LIST_DIR}/OneCardTable.ui
	${CMAKE_CURRENT_LIST_DIR}/RetroGames_onecard.qrc
)
