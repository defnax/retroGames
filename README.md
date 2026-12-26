# RetroGames

A RetroShare plugin for multiplayer games over GXS tunnels. Each game sits in
its own folder and talks to the core through one small interface. The core
handles identities, tunnels, invitations, seats and the lobby. It doesn't know
which games exist.

## Games

| Game | Players | Rules |
|------|---------|-------|
| One Card (UNO-style) | 2–4 | [games/onecard/README.md](games/onecard/README.md) |
| Hearts | 4 | [games/hearts/README.md](games/hearts/README.md) |
| Rummy | 2–4 | [games/rummy/README.md](games/rummy/README.md) |
| Texas Hold'em Poker | 2–10 | [games/poker/README.md](games/poker/README.md) |
| Tile Rummy | 2–4 | [games/tilerummy/README.md](games/tilerummy/README.md) |

All games are written in plain Qt Widgets (no QML); cards and tiles are drawn
with QPainter, every dialog and page is a Designer `.ui` file, and sounds and
images are self-made (AGPL like the code). Bots fill empty seats.

## Layout

```
retroGames/
├── RetroGames.pro            qmake project; includes one .pri per game
├── CMakeLists.txt            CMake project; includes one .cmake per game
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
│   ├── tilerummy/            Tile Rummy: numbered tiles, drag-and-drop table and rack
│   └── onecard/              everything about One Card
│       ├── README.md         the rules of the game (every game has one)
│       ├── onecard.pri / onecard.cmake
│       ├── OneCardEngine.*   rules (plain C++, unit tested)
│       ├── OneCardBot.*      computer player (plain C++)
│       ├── OneCardProtocol.* per-seat state view + actions (JSON)
│       ├── OneCardGame.*     GameInstance: host runs engine/bots/timers, guest relays
│       ├── OneCardTable.*    table UI (.ui) – opponents, piles, hand, buttons
│       ├── OneCardWidgets.*  painted cards, hand fan, piles, opponent plates
│       ├── OneCardColorDialog.* wild colour chooser (.ui)
│       └── OneCardModule.cpp registration – the only link to the core
└── tests/                   one engine + bot test per game (no Qt)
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
`requestSecuredTunnel(peer, ownId, …)` by both sides, reference-counted, and closed after
their last packets have been acknowledged, the same way Connect Four does it in
RetroChess.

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
5. Describe the rules in `games/<name>/README.md` and add the game to the
   table at the top of this file.
6. For CMake, write the twin `games/<name>/<name>.cmake` (same files, in a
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

Engine tests (no Qt needed): each game's README has its g++ command, or
with CMake `-DRETROGAMES_BUILD_TESTS=ON` and `ctest` (see above) runs them
all.
