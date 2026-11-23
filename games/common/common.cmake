# games/common/common.cmake – the CMake twin of common.pri (keep both in sync).
# Shared by the card games: painted French deck, table cloths, the
# Appearance dialog (card back / faces / table) and reusable widgets.
# Included by the top-level CMakeLists.txt; adds this folder's files to the
# RetroGames plugin.

target_sources(RetroGames PRIVATE
	${CMAKE_CURRENT_LIST_DIR}/CardAppearanceDialog.cpp
	${CMAKE_CURRENT_LIST_DIR}/PlayingCards.cpp
	${CMAKE_CURRENT_LIST_DIR}/CardAppearanceDialog.h
	${CMAKE_CURRENT_LIST_DIR}/PlayingCards.h
	${CMAKE_CURRENT_LIST_DIR}/CardAppearanceDialog.ui
)
