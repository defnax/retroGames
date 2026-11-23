/*******************************************************************************
 * games/poker/PokerEngine.h                                                   *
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

// No-limit Texas Hold'em tournament for 2 to 10 players. Plain C++ (unit
// tested in tests/poker_engine_test.cpp); only the host runs it.
//
// Cards: id = suit * 13 + rank (rank 0 = "2" ... 12 = Ace).
//
// Rules:
//   - Everybody starts with kStartChips. Blinds go up every kHandsPerLevel
//     hands. Players without chips are out; the last one left wins.
//   - The dealer button moves one seat per hand. Small and big blind are
//     the next two players (heads-up: the dealer posts the small blind and
//     acts first before the flop).
//   - Two hole cards each; betting rounds pre-flop, flop (3 cards), turn,
//     river. Fold, check, call, bet/raise (at least the last raise, at least
//     the big blind) or go all-in. Short all-ins create side pots.
//   - At the showdown the best five of seven cards wins; split pots share
//     the chips, odd chips go to the first winner left of the dealer.

#pragma once

#include <cstdint>
#include <random>
#include <string>
#include <vector>

namespace poker {

constexpr int kMinPlayers = 2;
constexpr int kMaxPlayers = 10;
constexpr int kStartChips = 5000;
constexpr int kHandsPerLevel = 10;

inline int suitOf(int card) { return card / 13; }
inline int rankOf(int card) { return card % 13; }
inline bool validCard(int card) { return card >= 0 && card < 52; }

int smallBlindForLevel(int level);

// Hand strength: higher is better. Category in bits 20..23
// (0 high card ... 8 straight flush), tie-breaking ranks below.
int evaluate5(const int *cards);
int evaluateBest(const std::vector<int> &cards); // best 5 of 5..7 cards
int handCategory(int value);
std::string handName(int value);                  // "Two Pair", "Flush"...

struct Event
{
	enum Type {
		HandStarted,  // seat = dealer, value = hand number, value2 = small blind
		BlindsUp,     // value = small blind, value2 = big blind
		PostBlind,    // seat, value = amount
		Fold,         // seat
		Check,        // seat
		Call,         // seat, value = amount added
		Raise,        // seat, value = raise to (bet total this street)
		AllIn,        // seat, value = bet total this street
		Flop,         // value/value2/card = cards
		Turn,         // card
		River,        // card
		Showdown,     // seat shows its cards (value, value2), card = hand value
		WinPot,       // seat, value = amount, value2 = pot index, card = hand value (-1: uncontested)
		Eliminated,   // seat, value = finishing place
		GameWon       // seat
	};
	Type type;
	int seat = -1;
	int value = 0;
	int value2 = 0;
	int card = -1;
};

class Engine
{
public:
	enum Phase { Idle, Preflop, Flop, Turn, River, HandOver, GameOver };

	struct Pot {
		int amount = 0;
		std::vector<int> eligible;
		std::vector<int> winners;
	};

	bool newGame(int players, uint32_t seed, int startChips = kStartChips);
	bool nextHand();

	bool fold(int seat);
	bool check(int seat);
	bool call(int seat);
	bool raiseTo(int seat, int amount);   // total bet for this street
	bool allIn(int seat);

	bool canCheck(int seat) const;
	int toCall(int seat) const;           // chips needed to call (capped by stack)
	int minRaiseTo() const;               // smallest legal raise total
	int maxRaiseTo(int seat) const;       // bet + stack (all-in)

	Phase phase() const { return mPhase; }
	bool betting() const { return mPhase >= Preflop && mPhase <= River; }
	int players() const { return mPlayers; }
	int handNumber() const { return mHand; }
	int level() const { return mLevel; }
	int smallBlind() const { return smallBlindForLevel(mLevel); }
	int bigBlind() const { return smallBlind() * 2; }
	int handsToNextLevel() const { return kHandsPerLevel - (mHand - 1) % kHandsPerLevel; }
	int dealer() const { return mDealer; }
	int smallBlindSeat() const { return mSbSeat; }
	int bigBlindSeat() const { return mBbSeat; }
	int turn() const { return mTurn; }
	const std::vector<int> &board() const { return mBoard; }
	int currentBet() const { return mCurrentBet; }
	int pot() const;                       // everything in the middle incl. current bets

	int chips(int seat) const { return mSeats[seat].chips; }
	int bet(int seat) const { return mSeats[seat].bet; }
	int contributed(int seat) const { return mSeats[seat].contributed; }
	bool folded(int seat) const { return mSeats[seat].folded; }
	bool allInPlayer(int seat) const { return mSeats[seat].inHand && !mSeats[seat].folded && mSeats[seat].chips == 0; }
	bool inHand(int seat) const { return mSeats[seat].inHand; }
	bool out(int seat) const { return mSeats[seat].out; }
	int place(int seat) const { return mSeats[seat].place; }
	const std::vector<int> &hole(int seat) const { return mSeats[seat].hole; }
	bool showsCards(int seat) const { return mSeats[seat].shows; }
	int lastAction(int seat) const { return mSeats[seat].lastAction; }  // Event::Type or -1
	int lastAmount(int seat) const { return mSeats[seat].lastAmount; }
	int handValue(int seat) const;          // best hand with the current board (>= 5 cards)
	const std::vector<Pot> &pots() const { return mPots; }  // after the hand
	int winner() const { return mWinner; }
	int activeCount() const;                // players still in the game (chips or in hand)

	int nextSeatWithChips(int from) const;
	std::vector<Event> takeEvents();

private:
	struct Seat {
		int chips = 0;
		int bet = 0;          // this street
		int contributed = 0;  // this hand
		bool inHand = false;
		bool folded = false;
		bool needsAction = false;
		bool out = false;
		bool shows = false;
		int place = 0;
		int lastAction = -1;
		int lastAmount = 0;
		std::vector<int> hole;
	};

	bool canAct(int s) const { return mSeats[s].inHand && !mSeats[s].folded && mSeats[s].chips > 0; }
	void startHand();
	void postBlind(int seat, int amount);
	void putChips(int seat, int amount);
	void afterAction(int seat);
	void endStreet();
	void dealStreet();
	void runOutAndShowdown();
	void showdown();
	void awardUncontested(int winner);
	void finishHand();
	int nextActor(int from) const;
	int firstToActAfterDealer() const;
	int remaining() const;   // not folded, in hand

	std::mt19937 mRng;
	Phase mPhase = Idle;
	int mPlayers = 0;
	Seat mSeats[kMaxPlayers];
	std::vector<int> mDeck;
	std::vector<int> mBoard;
	std::vector<Pot> mPots;
	int mHand = 0;
	int mLevel = 0;
	int mDealer = -1;
	int mSbSeat = -1;
	int mBbSeat = -1;
	int mTurn = -1;
	int mCurrentBet = 0;
	int mLastRaise = 0;
	int mWinner = -1;
	int mOutCount = 0;
	std::vector<Event> mEvents;
};

} // namespace poker
