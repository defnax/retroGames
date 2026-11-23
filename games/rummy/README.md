# Rummy

Classic Rummy with cards for 2, 3 or 4 players.

Part of [RetroGames](../../README.md): bots fill empty seats, and friends can
join a running table by taking over a reserved bot seat.

## Rules

* 2, 3 or 4 players (bots fill empty seats). 10 cards each with 2 players,
  7 with 3 or 4.
* Your turn: draw from the deck or the discard pile, put down melds and lay
  off cards on any meld on the table, then discard one card. The card you
  took from the discard pile cannot be discarded in the same turn.
* Melds: sets of 3–4 cards of the same rank, or runs of 3+ cards of one suit
  (ace low A-2-3 or high Q-K-A, no wrap-around).
* Empty your hand to win the round and score the cards left in the other
  hands (ace 1, 2–10 face value, J/Q/K 10). Going out in one turn without
  having melded before is a "Rummy!" and scores double. First to 100 wins.
* The deck is reshuffled from the discard pile at most twice per round;
  after that the round ends without a winner.
* On the table: click the deck or the pile to draw, click cards to select
  them, **Meld** puts a valid selection down, with one card selected the
  melds it fits on glow (click to lay off), **Discard** / double-click / a
  click on the pile ends the turn. 45 s per turn.

## Files

* `RummyEngine` – the rules, no Qt
* `RummyBot` – the computer player, no Qt
* `RummyProtocol` – messages between host and seats (each seat only sees its own cards)
* `RummyGame` – host / guest controller: turns, timers, bots
* `RummyTable (.ui)` – the table window
* `RummyWidgets` – painted widgets of the table
* `RummySound` – sound effects
* `RummyModule` – registers the game with the core
* `rummy.pri` / `rummy.cmake` – the files of this game for qmake and CMake
* `RetroGames_rummy.qrc` – icon and sounds (self-made, AGPL like the code)

## Test

The rules and the bot are plain C++ and tested without Qt:

```
cd tests
g++ -std=c++17 -O2 -I../games/rummy rummy_engine_test.cpp ../games/rummy/RummyEngine.cpp ../games/rummy/RummyBot.cpp -o rummy_test && ./rummy_test
```
