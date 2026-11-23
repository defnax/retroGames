/*******************************************************************************
 * games/rummy/RummyEngine.h                                                   *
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

// Rules of classic Rummy for 2 to 4 players. Plain C++ (unit tested in
// tests/rummy_engine_test.cpp); only the host of a table runs it.
//
// Cards: id = suit * 13 + rank (suits clubs, diamonds, spades, hearts;
// rank 0 = "2" ... 12 = Ace), one 52-card deck, no jokers.
//
// Rules:
//   - 10 cards each with 2 players, 7 with 3 or 4. The rest is the stock,
//     its top card starts the discard pile.
//   - A turn: draw the top card of the stock or of the discard pile; then
//     put down melds and lay cards off on any meld on the table; then
//     discard one card. A card taken from the discard pile cannot be
//     discarded again in the same turn.
//   - Melds: a set is 3 or 4 cards of the same rank; a run is 3 or more
//     consecutive cards of one suit. Ace is low (A-2-3) or high (Q-K-A),
//     never both (no K-A-2).
//   - The first player with no cards left wins the round (discarding the
//     last card, or melding/laying off all of them). They score the cards
//     left in the other hands: ace 1, 2-10 face value, J/Q/K 10.
//     Going out in a single turn without having melded before ("Rummy!")
//     scores double.
//   - When the stock runs out the discard pile is shuffled into it, at most
//     kMaxReshuffles times per round; after that the round ends without a
//     winner (nobody could go out).
//   - First to 100 points wins the game.

#pragma once

#include <cstdint>
#include <random>
#include <vector>

namespace rummy {

enum Suit : int { Clubs = 0, Diamonds = 1, Spades = 2, Hearts = 3 };

constexpr int kMinPlayers = 2;
constexpr int kMaxPlayers = 4;
constexpr int kDeckSize = 52;
constexpr int kTargetScore = 100;
constexpr int kMaxReshuffles = 2;

inline int suitOf(int card) { return card / 13; }
inline int rankOf(int card) { return card % 13; }   // 0 = "2" ... 12 = Ace
inline bool validCard(int card) { return card >= 0 && card < kDeckSize; }
int cardPoints(int card);                           // ace 1, faces 10
int handSize(int players);                          // 10 or 7

struct Meld
{
	std::vector<int> cards; // in display order (runs ascending)
	int owner = -1;         // who put it down
	bool run = false;
};

// Checks cards as a new meld; on success fills `out` (sorted, type set).
bool makeMeld(const std::vector<int> &cards, Meld *out);

struct Event
{
	enum Type {
		RoundStarted,  // seat = first player, value = round number
		DrewStock,     // seat
		DrewDiscard,   // seat, card
		Melded,        // seat, value = meld index
		LaidOff,       // seat, card, value = meld index
		Discarded,     // seat, card
		Reshuffled,
		WentOut,       // seat, value = points scored, card = 1 for "Rummy!"
		Blocked,       // no cards left to draw: round ends without winner
		GameWon        // seat, value = score
	};
	Type type;
	int seat = -1;
	int card = -1;
	int value = 0;
};

class Engine
{
public:
	enum Phase { Idle, Drawing, Playing, RoundOver, GameOver };

	bool newGame(int players, uint32_t seed);
	bool nextRound();

	bool drawStock(int seat);
	bool drawDiscard(int seat);
	bool meld(int seat, const std::vector<int> &cards);
	bool layOff(int seat, int card, int meldIndex);
	bool discard(int seat, int card);

	bool canDrawDiscard(int seat) const;
	bool canMeld(int seat, const std::vector<int> &cards) const;
	bool canLayOff(int seat, int card, int meldIndex) const;
	bool canDiscard(int seat, int card) const;
	// Would `card` fit on table meld `meldIndex`? (ignores whose turn it is)
	bool fits(int card, int meldIndex) const;

	Phase phase() const { return mPhase; }
	int players() const { return mPlayers; }
	int turn() const { return mTurn; }
	int round() const { return mRound; }
	int dealer() const { return mDealer; }
	const std::vector<int> &hand(int seat) const;
	int stockSize() const { return int(mStock.size()); }
	int discardTop() const { return mDiscard.empty() ? -1 : mDiscard.back(); }
	int discardSize() const { return int(mDiscard.size()); }
	const std::vector<Meld> &melds() const { return mMelds; }
	int drawnFromDiscard() const { return mTakenFromDiscard; } // card that may not be discarded now
	int score(int seat) const;
	int lastRoundPoints(int seat) const;
	int roundWinner() const { return mRoundWinner; }
	bool rummyBonus() const { return mRummy; }
	int winner() const { return mWinner; }
	int nextSeat(int seat) const { return (seat + 1) % mPlayers; }

	std::vector<Event> takeEvents();

private:
	void deal();
	bool removeCards(int seat, const std::vector<int> &cards);
	bool inHand(int seat, int card) const;
	void endTurn();
	void goOut(int seat);
	void finishRound(int winner);

	struct Seat {
		std::vector<int> hand;
		int score = 0;
		int lastRound = 0;
		bool hasMelded = false;      // put something on the table in an earlier turn
	};

	std::mt19937 mRng;
	Phase mPhase = Idle;
	int mPlayers = 0;
	Seat mSeats[kMaxPlayers];
	std::vector<int> mStock;   // back() is the top
	std::vector<int> mDiscard; // back() is the top
	std::vector<Meld> mMelds;
	int mTurn = 0;
	int mDealer = 0;
	int mRound = 0;
	int mTakenFromDiscard = -1;
	int mReshuffles = 0;
	bool mMeldedThisTurn = false;
	int mRoundWinner = -1;
	bool mRummy = false;
	int mWinner = -1;
	std::vector<Event> mEvents;
};

} // namespace rummy
