# Tile Rummy

The rummy game with numbered tiles for 2 to 4 players, played like the original ("Rummikub" is a registered trademark, so the game is called Tile Rummy).

Part of [RetroGames](../../README.md): bots fill empty seats, and friends can
join a running table by taking over a reserved bot seat.

## Rules

* The rummy game with numbered tiles, for 2 to 4 players (bots fill empty
  seats). 106 tiles: 1 to 13 in black, red, blue and orange, twice each,
  plus two jokers. Everybody gets 14 tiles.
* On your turn, put tiles from your rack on the table, or draw one tile.
  Sets are tiles side by side on the table: a **group** is 3 or 4 tiles of the
  same number in different colours, a **run** is 3 or more consecutive numbers
  of one colour (left to right, 13 is never followed by 1). Jokers stand for
  any tile.
* Your first play must be worth **30 points** or more, with your own tiles
  only. After that you may rearrange the whole table (split runs, move tiles,
  win jokers back by replacing them) as long as every set is valid at the end,
  no table tile goes to your rack, and you played at least one tile.
* 90 s per turn. When time runs out, a valid arrangement is played; otherwise
  everything goes back and you get 3 penalty tiles (just 1 draw if you did not
  move anything).
* The first with an empty rack wins the round and scores the tiles left in
  the other racks (joker 30); the others lose theirs. When the pool is empty
  and nobody can play, the lowest rack wins the differences.
* The table: drag tiles between your two-row rack and the board, drop on a
  tile to push the row aside, Shift + drag moves a whole set, *Sort 7 7 7* /
  *Sort 7 8 9* sort your rack, *Undo* puts the turn back. Red frame: a set
  that is not valid yet; the others watch your arrangement live.

## Files

* `TileEngine` – the rules, no Qt
* `TileBot` – the computer player, no Qt
* `TileProtocol` – messages between host and seats (each seat only sees its own rack)
* `TileGame` – host / guest controller: turns, timers, bots
* `TileTable (.ui)` – the table window
* `TileWidgets` – painted widgets of the table
* `TileSound` – sound effects
* `TileModule` – registers the game with the core
* `tilerummy.pri` / `tilerummy.cmake` – the files of this game for qmake and CMake
* `RetroGames_tilerummy.qrc` – icon and sounds (self-made, AGPL like the code)

## Test

The rules and the bot are plain C++ and tested without Qt:

```
cd tests
g++ -std=c++17 -O2 -I../games/tilerummy tilerummy_engine_test.cpp ../games/tilerummy/TileEngine.cpp ../games/tilerummy/TileBot.cpp -o tilerummy_test && ./tilerummy_test
```
