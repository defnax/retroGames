// Stand-alone test of the Tile Rummy engine and bot (no Qt needed).
//   g++ -std=c++17 -O2 -I../games/tilerummy tilerummy_engine_test.cpp
//       ../games/tilerummy/TileEngine.cpp ../games/tilerummy/TileBot.cpp -o tilerummy_test
//   (one command line)

#include "TileEngine.h"
#include "TileBot.h"

#include <cstdio>

using namespace tilerummy;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

static int T(int color, int number, int copy = 0) { return copy * 52 + color * 13 + number - 1; }
static const int J1 = 104, J2 = 105;

static void testSets()
{
	int pts = 0;
	bool run = false;
	CHECK(validSet({T(Red, 7), T(Blue, 7), T(Black, 7)}, &pts) && pts == 21);
	CHECK(validSet({T(Red, 7), T(Blue, 7), T(Black, 7), T(Orange, 7)}));
	CHECK(!validSet({T(Red, 7), T(Red, 7, 1), T(Black, 7)}));                 // same colour twice
	CHECK(!validSet({T(Red, 7), T(Blue, 7), T(Black, 7), T(Orange, 7), J1}));  // 5 in a group
	CHECK(validSet({T(Blue, 3), T(Blue, 4), T(Blue, 5)}, &pts, &run) && run && pts == 12);
	CHECK(!validSet({T(Blue, 5), T(Blue, 4), T(Blue, 3)}));                   // descending
	CHECK(!validSet({T(Blue, 12), T(Blue, 13), T(Blue, 1)}));                 // no wrap
	CHECK(validSet({T(Blue, 3), J1, T(Blue, 5)}, &pts) && pts == 12);
	CHECK(validSet({J1, T(Blue, 2), T(Blue, 3)}, &pts) && pts == 6);
	CHECK(!validSet({J1, T(Blue, 1), T(Blue, 2)}));                           // joker would be 0
	CHECK(validSet({T(Red, 13), J1, J2}, &pts) && pts == 39);                 // group of 13s
	CHECK(!validSet({T(Red, 3), T(Red, 4)}));
	std::vector<int> o;
	CHECK(arrangeSet({T(Red, 9), T(Red, 7), J1}, o) && o == std::vector<int>({T(Red, 7), J1, T(Red, 9)}));
	CHECK(arrangeSet({T(Red, 12), T(Red, 13), J1}, o) && o.front() == J1);
	CHECK(arrangeSet({T(Red, 5), T(Blue, 5), J1}, o));
	CHECK(!arrangeSet({T(Red, 5), T(Blue, 6), J1}, o));
}

static void testRules()
{
	Engine e;
	CHECK(!e.newGame(1, 1) && !e.newGame(5, 1));
	CHECK(e.newGame(2, 3));
	CHECK(e.rack(0).size() == kStartTiles && e.rack(1).size() == kStartTiles);
	CHECK(e.poolSize() == kTiles - 2 * kStartTiles);
	const int seat = e.turn();
	CHECK(e.checkMove(1 - seat, e.cells()) == NotYourTurn);
	CHECK(e.checkMove(seat, e.cells()) == NothingPlayed);
	std::vector<int> cells(kCells, -1);
	cells[0] = e.rack(1 - seat)[0];
	CHECK(e.checkMove(seat, cells) == BadTiles);            // somebody else's tile
	cells[0] = e.rack(seat)[0];
	CHECK(e.checkMove(seat, cells) == InvalidSets);          // one tile is no set
	CHECK(e.draw(seat) && e.turn() == 1 - seat && e.rack(seat).size() == kStartTiles + 1);

	// Play until somebody has melded, then a player who has not may not
	// touch the table.
	std::mt19937 rng(1);
	for (int guard = 0; guard < 200 && e.phase() == Engine::Playing; ++guard) {
		const int s = e.turn();
		bool tableHasTiles = false;
		for (int t : e.cells()) if (t >= 0) tableHasTiles = true;
		if (tableHasTiles && !e.melded(s)) {
			std::vector<int> moved = e.cells();
			int from = -1;
			for (int c = 0; c < kCells; ++c) if (moved[c] >= 0) { from = c; break; }
			moved[kCells - 1] = moved[from];
			moved[from] = -1;
			moved[kCells - 3] = e.rack(s)[0];
			CHECK(e.checkMove(s, moved) == InitialTouchesTable);
			// Taking a table tile back to the rack is never allowed.
			std::vector<int> taken = e.cells();
			taken[from] = -1;
			taken[kCells - 3] = e.rack(s)[0];
			CHECK(e.checkMove(s, taken) == BadTiles);
			return;
		}
		const BotMove m = Bot::decide(e, s, rng);
		if (m.play) CHECK(e.play(s, m.cells) == Engine::Ok);
		else e.draw(s);
	}
	CHECK(!"no situation to test the initial meld rule");
}

static long tilesInGame(const Engine &e)
{
	long n = e.poolSize();
	for (int s = 0; s < e.players(); ++s) n += long(e.rack(s).size());
	for (int t : e.cells()) if (t >= 0) ++n;
	return n;
}

static void testGames(int rounds)
{
	std::mt19937 rng(5);
	long turns = 0, plays = 0, blocked = 0, jokerTurns = 0;
	for (int g = 0; g < rounds; ++g) {
		Engine e;
		const int players = 2 + g % 3;
		CHECK(e.newGame(players, 900 + g));
		int guard = 0;
		while (e.phase() == Engine::Playing && ++guard < 3000) {
			const int s = e.turn();
			const BotMove m = Bot::decide(e, s, rng);
			if (m.play) {
				CHECK(e.play(s, m.cells) == Engine::Ok);
				++plays;
				for (int t : m.cells) if (t == J1 || t == J2) { ++jokerTurns; break; }
			} else {
				CHECK(e.draw(s));
			}
			++turns;
			for (const Event &ev : e.takeEvents())
				if (ev.type == Event::InitialMeld) CHECK(ev.value >= kInitialMeld);
			CHECK(tilesInGame(e) == kTiles);
			for (const Set &set : findSets(e.cells())) CHECK(set.valid);
		}
		CHECK(e.phase() == Engine::RoundOver);
		if (e.blocked()) ++blocked;
		int sum = 0;
		for (int s = 0; s < players; ++s) sum += e.roundScore(s);
		CHECK(sum == 0);
		CHECK(e.roundScore(e.winner()) >= 0);
	}
	std::printf("played %d rounds, %ld turns, %ld plays (%ld with a joker on the table), %ld blocked rounds\n",
	            rounds, turns, plays, jokerTurns, blocked);
}

int main()
{
	testSets();
	testRules();
	testGames(150);
	if (failures) { std::printf("%d failure(s)\n", failures); return 1; }
	std::printf("all tests passed\n");
	return 0;
}
