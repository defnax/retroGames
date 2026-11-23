# RetroGames

A RetroShare plugin for multiplayer games over GXS tunnels. Each game sits in
its own folder and talks to the core through one small interface. The core
handles identities, tunnels, invitations, seats and the lobby. It doesn't know
which games exist.

Games: **One Card**, **Hearts**, **Rummy** and **Texas Hold'em Poker**.

The first game is **One Card**, a card game for 2 to 4 players in the style of
the Felgo "One Card" demo. It is written in plain Qt Widgets (no QML), and the
cards are drawn with QPainter.

## Layout

```
retroGames/
├── RetroGames.pro            plugin project; includes one .pri per game
├── RetroGamesPlugin.*        RsPlugin entry point
├── core/                     no game code in here
│   ├── GameModule.h          the interface a game implements (read this first)
│   ├── GameRegistry.*        games register themselves with RETROGAMES_REGISTER_GAME
│   ├── GameTunnelService.*   the one GXS tunnel client (service id "RGAM")
│   ├── GameProtocol.*        wire format: "RGM1" + JSON {v, sid, t, ...}
│   ├── GameSession.*         one table: seats, invites, waiting room, routing
│   ├── GameManager.*         all tables and pending invitations
│   └── GameIdentity.h        nickname / own-id helpers
├── gui/                      lobby page, table window, invitation popup (.ui files)
├── games/
│   ├── common/               shared French deck, table cloths, Appearance dialog
│   ├── hearts/               Hearts (same file pattern as below)
│   ├── rummy/                Rummy
│   ├── poker/                Texas Hold'em: engine, Monte Carlo bot, PokerTH-style table
│   └── onecard/              everything about One Card
│       ├── onecard.pri
│       ├── OneCardEngine.*   rules (plain C++, unit tested)
│       ├── OneCardBot.*      computer player (plain C++)
│       ├── OneCardProtocol.* per-seat state view + actions (JSON)
│       ├── OneCardGame.*     GameInstance: host runs engine/bots/timers, guest relays
│       ├── OneCardTable.*    table UI (.ui) – opponents, piles, hand, buttons
│       ├── OneCardWidgets.*  painted cards, hand fan, piles, opponent plates
│       ├── OneCardColorDialog.* wild colour chooser (.ui)
│       └── OneCardModule.cpp registration – the only link to the core
└── tests/onecard_engine_test.cpp
```

## How a table works

1. In the **RetroGames** page you pick a game, one of your identities and up to
   three contacts. Then click **Create table and invite**. You can also click
   **Play against the computer** to play alone with bots.
2. Ticking a contact already starts digging the GXS tunnel to them; the
   *Connection* column shows "Connecting…" until it is "Ready". The first
   tunnel to someone can take from seconds to a few minutes.
3. Each invited contact gets a popup (and an entry under *Invitations*). The
   invitation is sent again every 10 s until they answer or 5 minutes pass.
   The host's waiting room shows "Connecting to X…", "Invitation sent…" and
   "Invitation received, deciding…" so it is clear what is being waited for.
4. **Start game** turns every seat that hasn't joined into a bot. Invitations
   that haven't been answered stay open for 15 minutes: if that player joins
   later, they take their seat back from the bot.
5. The host is authoritative. Guests send actions such as `play`, `draw`,
   `pass`, `one` and `catch`. The host checks them against the engine and
   sends each seat a view that contains only that seat's own hand.
6. If a guest leaves, or loses its connection for more than 60 s, a bot takes
   over their seat and the game goes on. If the host leaves, the table closes
   for everyone.

All players need the plugin installed. Tunnels are opened with
`requestSecuredTunnel(peer, ownId, …)`, reference-counted, and closed after
their last packets have been acknowledged, the same way Connect Four does it in
RetroChess.

## One Card rules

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

## Hearts rules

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

## Rummy rules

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

## Poker rules (Texas Hold'em)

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

## Shared card code (games/common)

`PlayingCards` paints the 52-card deck, card backs and table cloths, keeps
the look chosen in the **Appearance…** dialog (`CardAppearanceDialog`), and
offers `CardFan` (a hand) and `PlayerPlate` (an opponent). Card games
include it; each game still has its own folder and rules.

## Adding a game

1. Create `games/<name>/`.
2. Implement `GameModule` and `GameInstance` (see `core/GameModule.h`):
   * host: `start()` sets up the game, `receive(seat, msg)` handles guest
     actions, and `session()->sendToSeat(seat, msg)` sends each seat its
     state. Run bots for seats whose `kind == GameSeat::Bot`, and react to
     `seatsChanged()`.
   * guest: forward actions with `session()->sendToHost(msg)` and show what
     `receive(0, msg)` delivers.
3. Register it in one .cpp: `RETROGAMES_REGISTER_GAME(MyModule)`.
4. Write a `games/<name>/<name>.pri` and add one line to `RetroGames.pro`:
   `include(games/<name>/<name>.pri)`.
5. For CMake, write the twin `games/<name>/<name>.cmake` (same files, in a
   `target_sources(RetroGames PRIVATE …)`) and add one line to
   `CMakeLists.txt`: `include(games/<name>/<name>.cmake)`.

Use a new, stable `id()` for the game. Bump `protocolVersion()` whenever its
messages change, because hosts and guests with different versions refuse each
other cleanly.

## Building

Place the folder in `plugins/retroGames` next to RetroChess and build it the
same way (it uses `../Common/retroshare_plugin.pri`):

```
qmake RetroGames.pro && make
```

Or with CMake, like RetroChess. In the RetroShare super-project add
`add_subdirectory(retroGames)` next to RetroChess; standalone:

```
cmake -S plugins/retroGames -B build-retroGames
cmake --build build-retroGames
```

The plugin ends up in `<build>/plugins/libRetroGames.dll` (`.so` on Linux).
On Windows a standalone build links against a built RetroShare; it looks in
`<RetroShare>/Build-cmake`, or pass `-DRS_BUILD_DIR=<build directory>`.
`RS_USE_CALENDAR` (ON by default) must match the RetroShare build, as for
RetroChess. Engine tests without Qt: add `-DRETROGAMES_BUILD_TESTS=ON`, then
run `ctest --test-dir build-retroGames`.

Engine test (no Qt needed):

```
cd tests
g++ -std=c++17 -I../games/onecard onecard_engine_test.cpp ../games/onecard/OneCardEngine.cpp ../games/onecard/OneCardBot.cpp -o onecard_test && ./onecard_test
g++ -std=c++17 -O2 -I../games/poker poker_engine_test.cpp ../games/poker/PokerEngine.cpp ../games/poker/PokerBot.cpp -o poker_test && ./poker_test
```
