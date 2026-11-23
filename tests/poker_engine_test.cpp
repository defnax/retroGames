// Stand-alone test of the Hold'em engine, hand evaluator and bot (no Qt needed).
//   g++ -std=c++17 -O2 -I../games/poker poker_engine_test.cpp
//       ../games/poker/PokerEngine.cpp ../games/poker/PokerBot.cpp -o poker_test
//   (one command line)

#include "PokerEngine.h"
#include "PokerBot.h"

#include <cstdio>
#include <string>

using namespace poker;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

// "As" = ace of spades; suits c d s h as in the card ids.
static int C(const char *s)
{
	const std::string ranks = "23456789TJQKA", suits = "cdsh";
	return int(suits.find(s[1])) * 13 + int(ranks.find(s[0]));
}
static int V(std::initializer_list<const char *> cards)
{
	std::vector<int> v;
	for (const char *c : cards) v.push_back(C(c));
	return evaluateBest(v);
}

static void testEvaluator()
{
	CHECK(handName(V({"Ah", "Kh", "Qh", "Jh", "Th"})) == "Royal Flush");
	CHECK(handCategory(V({"9s", "8s", "7s", "6s", "5s"})) == 8);
	CHECK(handCategory(V({"9s", "9h", "9d", "9c", "5s"})) == 7);
	CHECK(handCategory(V({"9s", "9h", "9d", "5c", "5s"})) == 6);
	CHECK(handCategory(V({"2s", "9s", "Js", "5s", "Ks"})) == 5);
	CHECK(handCategory(V({"As", "2h", "3d", "4c", "5s"})) == 4);           // wheel
	CHECK(V({"As", "2h", "3d", "4c", "5s"}) < V({"2s", "3h", "4d", "5c", "6s"}));
	CHECK(handCategory(V({"Ks", "Kh", "Kd", "5c", "2s"})) == 3);
	CHECK(handCategory(V({"Ks", "Kh", "5d", "5c", "2s"})) == 2);
	CHECK(handCategory(V({"Ks", "Kh", "7d", "5c", "2s"})) == 1);
	CHECK(handCategory(V({"Ks", "Qh", "7d", "5c", "2s"})) == 0);
	CHECK(V({"Ks", "Kh", "Ad", "5c", "2s"}) > V({"Ks", "Kh", "Qd", "5c", "2s"}));  // kicker
	CHECK(V({"Ah", "Ad", "Kc", "Ks", "Qd", "Qh", "2c"}) == V({"Ah", "Ad", "Kc", "Ks", "Qd"})); // best 5 of 7
}

static long totalChips(const Engine &e)
{
	long t = e.pot();
	for (int s = 0; s < e.players(); ++s) t += e.chips(s);
	return t;
}

static void testGames(int games)
{
	std::mt19937 rng(21);
	long hands = 0, showdowns = 0, sidePots = 0;
	for (int g = 0; g < games; ++g) {
		Engine e;
		const int players = 2 + g % 9;            // 2..10
		CHECK(e.newGame(players, 4000 + g, 1500));
		const long total = long(players) * 1500;
		int guard = 0;
		while (e.phase() != Engine::GameOver && ++guard < 200000) {
			if (e.phase() == Engine::HandOver) {
				++hands;
				if (e.pots().size() > 1) ++sidePots;
				CHECK(e.nextHand());
				continue;
			}
			const int s = e.turn();
			CHECK(s >= 0 && e.betting());
			const BotAction a = Bot::decide(e, s, rng, 25);
			bool ok = false;
			switch (a.type) {
			case BotAction::Fold: ok = e.fold(s); break;
			case BotAction::Check: ok = e.check(s) || e.call(s); break;
			case BotAction::Call: ok = e.call(s) || e.check(s); break;
			case BotAction::Raise: ok = e.raiseTo(s, a.amount); break;
			case BotAction::AllIn: ok = e.allIn(s); break;
			}
			CHECK(ok);
			for (const Event &ev : e.takeEvents()) if (ev.type == Event::Showdown) ++showdowns;
			CHECK(totalChips(e) == total);
			for (int p = 0; p < players; ++p) CHECK(e.chips(p) >= 0);
		}
		CHECK(e.phase() == Engine::GameOver);
		CHECK(e.chips(e.winner()) == total);
	}
	std::printf("played %d tournaments, %ld hands, %ld shown hands, %ld hands with side pots\n",
	            games, hands, showdowns, sidePots);
}

static void testIllegal()
{
	Engine e;
	CHECK(!e.newGame(1, 1) && !e.newGame(11, 1));
	CHECK(e.newGame(3, 7));
	const int s = e.turn();
	CHECK(!e.check(s));                                   // big blind to call
	CHECK(!e.raiseTo(s, e.bigBlind() + 1));               // raise too small
	CHECK(!e.fold((s + 1) % 3) || (s + 1) % 3 == s);      // not your turn
	CHECK(e.raiseTo(s, e.minRaiseTo()));
}

int main()
{
	testEvaluator();
	testIllegal();
	testGames(180);
	if (failures) { std::printf("%d failure(s)\n", failures); return 1; }
	std::printf("all tests passed\n");
	return 0;
}
