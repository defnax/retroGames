# One Card

UNO-style card game for 2 to 4 players, in the style of the Felgo "One Card" demo, written in plain Qt Widgets with cards drawn by QPainter.

Part of [RetroGames](../../README.md): bots fill empty seats, and friends can
join a running table by taking over a reserved bot seat.

## Rules

* 108 cards: in each colour one 0, two each of 1–9, Skip, Reverse and Draw Two.
  Plus 4 Wild and 4 Wild Draw Four.
* 7 cards each. The first card turned up is always a number.
* Play a card that matches the colour or the number/symbol, or play a Wild.
  You may only play Wild Draw Four if you hold no card of the current colour.
* If you can't (or don't want to) play, draw one card. If that card fits, you
  may play it right away or keep it.
* Skip, Reverse (works like Skip with 2 players), Draw Two and Draw Four. There
  is no stacking.
* Press **ONE!** before or right after you play your second-to-last card. Until
  the next player acts, anyone can click your plate to catch you, and you then
  draw 2. Bots catch forgetful players too.
* Whoever empties their hand first scores the cards left in the other hands:
  number = face value, action = 20, wild = 50. First to 500 wins. The next
  round starts by itself after 20 s, or when the host clicks **Next round**.
* You have 30 s per turn. After that the host draws (and keeps) a card for you.
* Sound effects (play, action, wild, draw, penalty, your turn, ONE!, caught,
  shuffle, win/lose) are short WAVs in `games/onecard/sounds/`, played with
  `QSoundEffect` (`QT += multimedia`). The **Sound** button on the table turns
  them off; the choice is remembered.

## Files

* `OneCardEngine` – the rules, no Qt
* `OneCardBot` – the computer player, no Qt
* `OneCardProtocol` – messages between host and seats (each seat only sees its own cards)
* `OneCardGame` – host / guest controller: turns, timers, bots
* `OneCardTable (.ui)` – the table window
* `OneCardColorDialog (.ui)` – colour choice for wild cards
* `OneCardWidgets` – painted widgets of the table
* `OneCardSound` – sound effects
* `OneCardModule` – registers the game with the core
* `onecard.pri` / `onecard.cmake` – the files of this game for qmake and CMake
* `RetroGames_onecard.qrc` – icon and sounds (self-made, AGPL like the code)

## Test

The rules and the bot are plain C++ and tested without Qt:

```
cd tests
g++ -std=c++17 -O2 -I../games/onecard onecard_engine_test.cpp ../games/onecard/OneCardEngine.cpp ../games/onecard/OneCardBot.cpp -o onecard_test && ./onecard_test
```
