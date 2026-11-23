/*******************************************************************************
 * games/hearts/HeartsEngine.h                                                 *
 *                                                                             *
 * Copyright (C) 2026 RetroShare Team <retroshare.project@gmail.com>           *
 *                                                                             *
 * This program is free software: you can redistribute it and/or modify        *
 * it under the terms of the GNU Affero General Public License as              *
 * published by the Free Software Foundation, either version 3 of the          *
 * License, or (at your option) any later version.                             *
 *                                                                             *
 * This program is distributed in the hope that it will be useful,             *
 * but WITHOUT ANY WARRANTY; without even the implied warranty of              *
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the                *
 * GNU Affero General Public License for more details.                         *
 *                                                                             *
 * You should have received a copy of the GNU Affero General Public License    *
 * along with this program. If not, see <https://www.gnu.org/licenses/>.       *
 *                                                                             *
 *******************************************************************************/

// Rules of Hearts for exactly four players. Plain C++ (unit tested in
// tests/hearts_engine_test.cpp); only the host of a table runs it.
//
// Cards: id = suit * 13 + rank, suits Clubs, Diamonds, Spades, Hearts,
// rank 0 = "2" ... 12 = Ace.
//
// Rules (as in the classic Windows game):
//   - 13 cards each. Before playing, everybody passes 3 cards: to the left,
//     to the right, across, then no passing; the cycle repeats.
//   - Whoever holds the 2 of clubs leads it. Play goes to the left (seat + 1).
//   - Follow suit if you can. On the first trick nobody may play a heart or
//     the queen of spades, unless they hold nothing else.
//   - Hearts may not be led until a heart has been played ("broken"),
//     unless you hold only hearts.
//   - The highest card of the suit led wins the trick and leads the next one.
//   - Every heart is 1 point, the queen of spades 13. Taking all 26 points
//     "shoots the moon": you get 0 and everyone else 26.
//   - When someone reaches 100 points after a hand, the lowest score wins.

#pragma once

#include <cstdint>
#include <random>
#include <utility>
#include <vector>

namespace hearts {

enum Suit : int { Clubs = 0, Diamonds = 1, Spades = 2, Hearts = 3 };
enum PassDirection : int { PassLeft = 0, PassRight = 1, PassAcross = 2, NoPass = 3 };

constexpr int kPlayers = 4;
constexpr int kHandSize = 13;
constexpr int kDeckSize = 52;
constexpr int kPassCount = 3;
constexpr int kTargetScore = 100;
constexpr int kTwoOfClubs = Clubs * 13 + 0;
constexpr int kQueenOfSpades = Spades * 13 + 10;

inline int suitOf(int card) { return card / 13; }
inline int rankOf(int card) { return card % 13; }
inline bool validCard(int card) { return card >= 0 && card < kDeckSize; }
int cardPoints(int card);

struct Event
{
	enum Type {
		HandStarted,     // value = hand number, card = pass direction
		PassesExchanged, // value = pass direction
		Played,          // seat played card
		HeartsBroken,
		TrickWon,        // seat took the trick, value = points in it
		MoonShot,        // seat took all 26 points
		HandScored,      // seat, value = points added this hand
		GameWon          // seat has the lowest score
	};
	Type type;
	int seat = -1;
	int card = -1;
	int value = 0;
};

class Engine
{
public:
	enum Phase { Idle, Passing, Playing, TrickDone, HandOver, GameOver };

	bool newGame(uint32_t seed);
	bool nextHand();                                     // after HandOver
	bool submitPass(int seat, const std::vector<int> &cards);
	bool play(int seat, int card);
	// After the 4th card the trick stays on the table (TrickDone) until the
	// host collects it, so everyone can see it.
	bool collectTrick();

	bool isPlayable(int seat, int card) const;
	std::vector<int> playableCards(int seat) const;

	Phase phase() const { return mPhase; }
	int handNumber() const { return mHand; }
	PassDirection passDirection() const { return static_cast<PassDirection>(mHand % 4); }
	int passTarget(int seat) const;
	bool hasPassed(int seat) const;
	const std::vector<int> &hand(int seat) const;
	const std::vector<int> &received(int seat) const;     // cards got in the last pass
	const std::vector<std::pair<int, int>> &trick() const { return mTrick; } // (seat, card)
	int turn() const { return mTurn; }
	int leader() const { return mLeader; }
	int trickNumber() const { return mTrickNo; }
	bool heartsBroken() const { return mHeartsBroken; }
	int score(int seat) const;
	int handPoints(int seat) const;    // taken so far this hand
	int lastHandPoints(int seat) const; // added by the last scored hand
	int trickWinner() const;           // winner of the trick on the table, -1 if incomplete
	int lastTrickWinner() const { return mLastTrickWinner; }
	int winner() const { return mWinner; }

	std::vector<Event> takeEvents();

	static int nextSeat(int seat, int steps = 1) { return ((seat + steps) % kPlayers + kPlayers) % kPlayers; }

private:
	void deal();
	void startPlay();
	void scoreHand();
	bool inHand(int seat, int card) const;

	struct Seat {
		std::vector<int> hand;
		std::vector<int> pass;
		std::vector<int> received;
		int score = 0;
		int handPoints = 0;
		int lastHandPoints = 0;
	};

	std::mt19937 mRng;
	Phase mPhase = Idle;
	Seat mSeats[kPlayers];
	std::vector<std::pair<int, int>> mTrick;
	int mHand = 0;
	int mTurn = 0;
	int mLeader = 0;
	int mTrickNo = 0;
	bool mHeartsBroken = false;
	int mLastTrickWinner = -1;
	int mWinner = -1;
	std::vector<Event> mEvents;
};

} // namespace hearts
