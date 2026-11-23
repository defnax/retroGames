// Stand-alone test of the One Card rules engine and bot (no Qt needed).
//   g++ -std=c++17 -O2 -I../games/onecard onecard_engine_test.cpp
//       ../games/onecard/OneCardEngine.cpp ../games/onecard/OneCardBot.cpp -o onecard_test
//   (one command line)
//   ./onecard_test

#include "OneCardEngine.h"
#include "OneCardBot.h"

#include <cstdio>
#include <cstdlib>
#include <set>

using namespace onecard;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

static void checkConservation(const Engine &e)
{
	std::multiset<int> all;
	for (int s = 0; s < e.players(); ++s)
		for (int id : e.hand(s)) all.insert(id);
	// Every card is somewhere exactly once: hands + draw pile + discard = deck.
	CHECK(static_cast<int>(all.size()) + e.drawPileSize() + e.discardSize() == kDeckSize);
	std::set<int> unique(all.begin(), all.end());
	CHECK(unique.size() == all.size());
}

static void testDeck()
{
	int numbers = 0, wild = 0, wild4 = 0, actions = 0, zeros = 0;
	for (int i = 0; i < kDeckSize; ++i) {
		const Card c = cardFromId(i);
		CHECK(c.valid());
		if (c.kind == Number) { ++numbers; if (c.number == 0) ++zeros; CHECK(c.number >= 0 && c.number <= 9); }
		else if (c.kind == Wild) ++wild;
		else if (c.kind == WildDrawFour) ++wild4;
		else ++actions;
	}
	CHECK(numbers == 76 && zeros == 4 && wild == 4 && wild4 == 4 && actions == 24);
	CHECK(!cardFromId(-1).valid() && !cardFromId(kDeckSize).valid());
}

static void testIllegalMoves()
{
	Engine e;
	CHECK(!e.newMatch(1, 1) && !e.newMatch(5, 1));
	CHECK(e.newMatch(4, 42));
	CHECK(cardFromId(e.topCard()).kind == Number);
	const int other = e.nextSeat(e.turn(), 1);
	CHECK(!e.draw(other));                 // not your turn
	CHECK(!e.pass(e.turn()));              // pass only after drawing
	if (!e.hand(other).empty()) CHECK(!e.play(other, e.hand(other).front(), Red));
	for (int s = 0; s < 4; ++s) CHECK(e.handSize(s) == kHandSize);
	checkConservation(e);
}

static void testBotMatches(int matches)
{
	std::mt19937 rng(7);
	int rounds = 0;
	for (int m = 0; m < matches; ++m) {
		Engine e;
		const int players = 2 + m % 3;
		CHECK(e.newMatch(players, 1000 + m));
		Bot bot(70);
		int guard = 0;
		while (e.phase() != Engine::MatchOver && ++guard < 200000) {
			if (e.phase() == Engine::RoundOver) { ++rounds; CHECK(e.nextRound()); continue; }
			const int seat = e.turn();
			// Someone may catch a player who forgot ONE.
			if (e.vulnerable() >= 0 && bot.wantsToCatch(rng)) {
				const int target = e.vulnerable();
				const int before = e.handSize(target);
				CHECK(e.catchPlayer(e.nextSeat(target, 1), target));
				CHECK(e.handSize(target) >= before);
			}
			const BotMove mv = bot.decide(e, seat, rng);
			switch (mv.action) {
			case BotMove::Play:
				if (mv.callOne) CHECK(e.callOne(seat));
				CHECK(e.play(seat, mv.card, mv.color));
				break;
			case BotMove::Draw: CHECK(e.draw(seat)); break;
			case BotMove::Pass: CHECK(e.pass(seat)); break;
			case BotMove::None: CHECK(false); break;
			}
			checkConservation(e);
			if (e.phase() == Engine::Playing) CHECK(isValidColor(e.currentColor()));
			e.takeEvents();
		}
		CHECK(e.phase() == Engine::MatchOver);
		CHECK(e.score(e.roundWinner()) >= kTargetScore);
	}
	std::printf("played %d matches, %d rounds\n", matches, rounds);
}

static void testWildDrawFourRule()
{
	// Search a deal where the player on turn holds a Wild Draw Four together with
	// a card of the current colour: the Wild Draw Four must not be playable.
	for (uint32_t seed = 1; seed < 5000; ++seed) {
		Engine e;
		e.newMatch(4, seed);
		const int s = e.turn();
		int wd4 = -1;
		bool hasColor = false;
		for (int id : e.hand(s)) {
			const Card c = cardFromId(id);
			if (c.kind == WildDrawFour) wd4 = id;
			else if (!c.isWild() && c.color == e.currentColor()) hasColor = true;
		}
		if (wd4 >= 0 && hasColor) {
			CHECK(!e.isPlayable(s, wd4));
			CHECK(!e.play(s, wd4, Red));
			return;
		}
	}
	CHECK(false);
}

int main()
{
	testDeck();
	testIllegalMoves();
	testWildDrawFourRule();
	testBotMatches(600);
	if (failures) { std::printf("%d failure(s)\n", failures); return 1; }
	std::printf("all tests passed\n");
	return 0;
}
