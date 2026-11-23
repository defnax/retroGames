// Stand-alone test of the Rummy rules engine and bot (no Qt needed).
//   g++ -std=c++17 -O2 -I../games/rummy rummy_engine_test.cpp
//       ../games/rummy/RummyEngine.cpp ../games/rummy/RummyBot.cpp -o rummy_test
//   (one command line)

#include "RummyEngine.h"
#include "RummyBot.h"

#include <cstdio>
#include <set>

using namespace rummy;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

static int card(int suit, const char *rank)
{
	static const char *const ranks[13] = { "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K", "A" };
	for (int r = 0; r < 13; ++r)
		if (std::string(ranks[r]) == rank) return suit * 13 + r;
	return -1;
}

static void testMelds()
{
	CHECK(makeMeld({card(Hearts, "7"), card(Spades, "7"), card(Clubs, "7")}, nullptr));
	CHECK(makeMeld({card(Hearts, "7"), card(Spades, "7"), card(Clubs, "7"), card(Diamonds, "7")}, nullptr));
	CHECK(!makeMeld({card(Hearts, "7"), card(Spades, "7")}, nullptr));
	CHECK(makeMeld({card(Hearts, "5"), card(Hearts, "3"), card(Hearts, "4")}, nullptr));
	CHECK(makeMeld({card(Hearts, "A"), card(Hearts, "2"), card(Hearts, "3")}, nullptr));     // ace low
	CHECK(makeMeld({card(Hearts, "Q"), card(Hearts, "K"), card(Hearts, "A")}, nullptr));     // ace high
	CHECK(!makeMeld({card(Hearts, "K"), card(Hearts, "A"), card(Hearts, "2")}, nullptr));    // no wrap
	CHECK(!makeMeld({card(Hearts, "5"), card(Spades, "6"), card(Hearts, "7")}, nullptr));    // mixed suits
	CHECK(!makeMeld({card(Hearts, "5"), card(Hearts, "7"), card(Hearts, "8")}, nullptr));    // gap
	Meld m;
	CHECK(makeMeld({card(Clubs, "9"), card(Clubs, "J"), card(Clubs, "10")}, &m) && m.run);
	CHECK(m.cards[0] == card(Clubs, "9") && m.cards[2] == card(Clubs, "J"));
	CHECK(cardPoints(card(Spades, "A")) == 1 && cardPoints(card(Spades, "K")) == 10 && cardPoints(card(Spades, "7")) == 7);
}

static void testTurnRules()
{
	Engine e;
	CHECK(!e.newGame(1, 1) && !e.newGame(5, 1));
	CHECK(e.newGame(2, 3));
	CHECK(e.hand(0).size() == 10 && e.hand(1).size() == 10);
	CHECK(e.stockSize() == 52 - 20 - 1 && e.discardSize() == 1);
	const int s = e.turn();
	CHECK(!e.discard(s, e.hand(s)[0]));         // must draw first
	const int top = e.discardTop();
	CHECK(e.drawDiscard(s));
	CHECK(!e.drawStock(s));                      // only one draw
	CHECK(!e.canDiscard(s, top));                // not the card just taken
	CHECK(e.discard(s, e.hand(s)[0] == top ? e.hand(s)[1] : e.hand(s)[0]));
	CHECK(e.turn() == e.nextSeat(s) && e.phase() == Engine::Drawing);

	Engine e4;
	CHECK(e4.newGame(4, 9));
	for (int i = 0; i < 4; ++i) CHECK(e4.hand(i).size() == 7);
}

static void testBotGames(int games)
{
	std::mt19937 rng(5);
	int rounds = 0, rummies = 0, blocked = 0;
	for (int g = 0; g < games; ++g) {
		Engine e;
		const int players = 2 + g % 3;
		CHECK(e.newGame(players, 777 + g));
		int guard = 0;
		while (e.phase() != Engine::GameOver && ++guard < 200000) {
			if (e.phase() == Engine::RoundOver) {
				++rounds;
				if (e.roundWinner() < 0) ++blocked;
				CHECK(e.nextRound());
				continue;
			}
			const int s = e.turn();
			const BotStep st = Bot::next(e, s, rng);
			switch (st.action) {
			case BotStep::DrawStock: CHECK(e.drawStock(s)); break;
			case BotStep::DrawDiscard: CHECK(e.drawDiscard(s)); break;
			case BotStep::Meld: CHECK(e.meld(s, st.cards)); break;
			case BotStep::LayOff: CHECK(e.layOff(s, st.card, st.meld)); break;
			case BotStep::Discard: CHECK(e.discard(s, st.card)); break;
			case BotStep::None: CHECK(false); break;
			}
			for (const Event &ev : e.takeEvents()) if (ev.type == Event::WentOut && ev.card) ++rummies;
			// Every card is somewhere exactly once.
			std::multiset<int> all;
			for (int p = 0; p < players; ++p) for (int c : e.hand(p)) all.insert(c);
			for (const Meld &m : e.melds()) {
				CHECK(makeMeld(m.cards, nullptr));
				for (int c : m.cards) all.insert(c);
			}
			const int counted = int(all.size()) + e.stockSize() + e.discardSize();
			CHECK(counted == kDeckSize);
			CHECK(std::set<int>(all.begin(), all.end()).size() == all.size());
		}
		CHECK(e.phase() == Engine::GameOver && e.score(e.winner()) >= kTargetScore);
	}
	std::printf("played %d games, %d rounds, %d \"Rummy!\", %d blocked\n", games, rounds, rummies, blocked);
}

int main()
{
	testMelds();
	testTurnRules();
	testBotGames(300);
	if (failures) { std::printf("%d failure(s)\n", failures); return 1; }
	std::printf("all tests passed\n");
	return 0;
}
