#!/bin/sh
# Updates lang/*.ts from the sources (C++ and .ui files).
# Run from anywhere: sh lang/update-ts.sh
# Uses lupdate-qt5 (MSYS2) or lupdate. The sources are passed directly
# instead of RetroGames.pro: MSYS2's lupdate cannot read .pro files (it
# looks for lupdate-pro.exe, which is installed as lupdate-pro-qt5.exe).
cd "$(dirname "$0")/.." || exit 1
LUPDATE=$(command -v lupdate-qt5 || command -v lupdate)
if [ -z "$LUPDATE" ]; then
	echo "lupdate not found (MSYS2: pacman -S mingw-w64-x86_64-qt5-tools)" >&2
	exit 1
fi
exec "$LUPDATE" -no-obsolete -locations relative \
	RetroGamesPlugin.cpp core gui games \
	-ts lang/RetroGames_*.ts
