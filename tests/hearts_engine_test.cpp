// Stand-alone test of the Hearts rules engine and bot (no Qt needed).
//   g++ -std=c++17 -O2 -I../games/hearts hearts_engine_test.cpp
//       ../games/hearts/HeartsEngine.cpp ../games/hearts/HeartsBot.cpp -o hearts_test
//   (one command line)

#include "HeartsEngine.h"
#include "HeartsBot.h"

#include <cstdio>
#include <set>

using namespace hearts;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

static void checkCards(const Engine &e)
{
	std::set<int> seen;
	int total = 0;
	for (int s = 0; s < kPlayers; ++s)
		for (int c : e.hand(s)) { seen.insert(c); ++total; }
	for (const auto &sc : e.trick()) { seen.insert(sc.second); ++total; }
	CHECK(int(seen.size()) == total);           // no duplicates
	// Cards in hands + trick = 52 minus 4 per collected trick
	CHECK(total == kDeckSize - 4 * e.trickNumber());
}

static void testRules()
{
	Engine e;
	e.newGame(5);
	CHECK(e.phase() == Engine::Passing && e.passDirection() == PassLeft);
	for (int s = 0; s < kPlayers; ++s) CHECK(e.hand(s).size() == size_t(kHandSize));
	// Invalid passes
	CHECK(!e.submitPass(0, {e.hand(0)[0], e.hand(0)[1]}));
	CHECK(!e.submitPass(0, {e.hand(0)[0], e.hand(0)[0], e.hand(0)[1]}));
	CHECK(!e.submitPass(0, {e.hand(1)[0], e.hand(0)[1], e.hand(0)[2]}));
	std::vector<int> passed0 = {e.hand(0)[0], e.hand(0)[1], e.hand(0)[2]};
	for (int s = 0; s < kPlayers; ++s)
		CHECK(e.submitPass(s, {e.hand(s)[0], e.hand(s)[1], e.hand(s)[2]}));
	CHECK(e.phase() == Engine::Playing);
	CHECK(e.received(1) == passed0); // left of 0 is 1
	// 2 of clubs must lead
	const int lead = e.turn();
	for (int c : e.hand(lead)) CHECK(e.isPlayable(lead, c) == (c == kTwoOfClubs));
	CHECK(!e.play(e.nextSeat(lead), e.hand(e.nextSeat(lead))[0]));
	checkCards(e);
}

static void testBotGames(int games)
{
	std::mt19937 rng(11);
	int hands = 0, moons = 0;
	for (int g = 0; g < games; ++g) {
		Engine e;
		e.newGame(1000 + g);
		int guard = 0;
		while (e.phase() != Engine::GameOver && ++guard < 100000) {
			switch (e.phase()) {
			case Engine::Passing:
				for (int s = 0; s < kPlayers; ++s)
					if (!e.hasPassed(s)) CHECK(e.submitPass(s, Bot::choosePass(e.hand(s), rng)));
				break;
			case Engine::Playing: {
				const int s = e.turn();
				const int c = Bot::choosePlay(e, s, rng);
				CHECK(e.play(s, c));
				break;
			}
			case Engine::TrickDone:
				CHECK(e.trickWinner() >= 0);
				CHECK(e.collectTrick());
				break;
			case Engine::HandOver: {
				++hands;
				int sum = 0;
				for (int s = 0; s < kPlayers; ++s) { sum += e.lastHandPoints(s); }
				CHECK(sum == 26 || sum == 78);
				if (sum == 78) ++moons;
				CHECK(e.nextHand());
				break;
			}
			default: CHECK(false); break;
			}
			for (const Event &ev : e.takeEvents()) (void)ev;
			if (e.phase() == Engine::Playing || e.phase() == Engine::TrickDone) checkCards(e);
		}
		CHECK(e.phase() == Engine::GameOver);
		int best = e.score(0);
		for (int s = 1; s < kPlayers; ++s) best = std::min(best, e.score(s));
		CHECK(e.score(e.winner()) == best);
	}
	std::printf("played %d games, %d hands, %d moon shots\n", games, hands, moons);
}

int main()
{
	testRules();
	testBotGames(400);
	if (failures) { std::printf("%d failure(s)\n", failures); return 1; }
	std::printf("all tests passed\n");
	return 0;
}
