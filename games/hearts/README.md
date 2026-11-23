# Hearts

The classic trick-taking game for exactly 4 players, in the style of Microsoft Hearts.

Part of [RetroGames](../../README.md): bots fill empty seats, and friends can
join a running table by taking over a reserved bot seat.

## Rules

* Exactly 4 players (bots fill empty seats). 13 cards each.
* Before each hand pass 3 cards: left, right, across, then no passing.
* The 2 of clubs leads the first trick. Follow suit if you can. No hearts
  or queen of spades on the first trick unless you hold nothing else.
* Hearts cannot be led until a heart has been played (or you hold only hearts).
* Each heart is 1 point, the queen of spades 13. Taking all 26 "shoots the
  moon": everyone else gets 26. At 100 points the game ends; lowest score wins.
* 60 s to choose the pass and 30 s per card, then the host plays for you.
* **Appearance…** on the table: 5 card backs, 3 card face styles (classic,
  large index, four colours) and 4 table colours; remembered per profile.
  All cards are drawn in code (`games/common/PlayingCards.cpp`), no image
  files. The choice is shared by all card games.

## Files

* `HeartsEngine` – the rules, no Qt
* `HeartsBot` – the computer player, no Qt
* `HeartsProtocol` – messages between host and seats (each seat only sees its own cards)
* `HeartsGame` – host / guest controller: turns, timers, bots
* `HeartsTable (.ui)` – the table window
* `HeartsWidgets` – painted widgets of the table
* `HeartsSound` – sound effects
* `HeartsModule` – registers the game with the core
* `hearts.pri` / `hearts.cmake` – the files of this game for qmake and CMake
* `RetroGames_hearts.qrc` – icon and sounds (self-made, AGPL like the code)

## Test

The rules and the bot are plain C++ and tested without Qt:

```
cd tests
g++ -std=c++17 -O2 -I../games/hearts hearts_engine_test.cpp ../games/hearts/HeartsEngine.cpp ../games/hearts/HeartsBot.cpp -o hearts_test && ./hearts_test
```
