# Texas Hold'em Poker

No-limit Texas Hold'em tournament for 2 to 10 players, with a table in the style of PokerTH.

Part of [RetroGames](../../README.md): bots fill empty seats, and friends can
join a running table by taking over a reserved bot seat.

## Rules

* No-limit Texas Hold'em tournament for 2 to 10 players (bots fill empty
  seats). Everybody starts with 5,000 chips; blinds start at 10/20 and go up
  every 10 hands. Players without chips are out; the last one left wins.
* Two hole cards each, betting before the flop, after the flop (3 cards),
  the turn and the river. Fold, check, call, bet/raise (at least the last
  raise) or go all-in. Heads-up the dealer posts the small blind.
* Short all-ins create side pots. At the showdown the best five of the seven
  cards wins; split pots share the chips.
* The table follows PokerTH: seat boxes around a full table cloth (you at
  the bottom) with avatar, cards, name, chips and the last action, SB/BB/D
  pucks, a top bar with total, bets, street and hand, the board and the pot
  in the middle, and the action bar with Fold / Check-Call / Raise / All-In,
  quick bets (Min, ½ Pot, Pot), a raise slider and a *Check/Fold* pre-action.
* The cloth is the green of PokerTH's default table, drawn in code. **Table…**
  switches to the classic oval table with a wooden rail and shows bets inside
  or next to the player boxes; **Cards…** changes cards and cloth. 30 s per decision,
  after that the table checks or folds for you. The next hand is dealt
  automatically after the showdown.
* Bots estimate their chance to win with a Monte Carlo simulation and
  compare it with the pot odds (with a bit of randomness, and the odd bluff).

## Files

* `PokerEngine` – the rules, no Qt
* `PokerBot` – the computer player, no Qt
* `PokerProtocol` – messages between host and seats (each seat only sees its own cards)
* `PokerGame` – host / guest controller: turns, timers, bots
* `PokerTable (.ui)` – the table window
* `PokerStyleDialog (.ui)` – the "Table…" dialog
* `PokerStyle` – table layout settings
* `PokerWidgets` – painted widgets of the table
* `PokerSound` – sound effects
* `PokerModule` – registers the game with the core
* `poker.pri` / `poker.cmake` – the files of this game for qmake and CMake
* `RetroGames_poker.qrc` – icon and sounds (self-made, AGPL like the code)

## Test

The rules and the bot are plain C++ and tested without Qt:

```
cd tests
g++ -std=c++17 -O2 -I../games/poker poker_engine_test.cpp ../games/poker/PokerEngine.cpp ../games/poker/PokerBot.cpp -o poker_test && ./poker_test
```
