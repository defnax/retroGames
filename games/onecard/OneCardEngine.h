/*******************************************************************************
 * games/onecard/OneCardEngine.h                                               *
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

// Rules of "One Card", a shedding card game for 2-4 players.
//
// Plain C++ without Qt so it can be unit tested on its own (see
// tests/onecard_engine_test.cpp). Only the host of a table runs an Engine;
// guests receive a view of it over the network.
//
// Deck (108 cards), ids are stable and travel over the network:
//   per colour (red, yellow, green, blue): one 0, two of each 1..9,
//   two Skip, two Reverse, two Draw Two          -> 25 cards * 4 = 100
//   four Wild and four Wild Draw Four            ->   8 cards
//
// Rules:
//   - 7 cards each. The first card turned up is always a number card.
//   - Play a card matching the colour, or the number/symbol, of the top card,
//     or a Wild. Wild Draw Four may only be played when you hold no card of
//     the current colour.
//   - Otherwise draw one card. If it can be played you may play it right
//     away (only that card) or pass; if not, your turn ends.
//   - Skip: next player loses a turn. Reverse: direction changes (acts as Skip
//     with two players). Draw Two / Wild Draw Four: next player draws and
//     loses the turn. No stacking.
//   - Call "ONE" before or right after playing your second-to-last card.
//     Until the next player acts, anyone can catch a player who forgot:
//     they draw two cards.
//   - The first player out of cards wins the round and scores the cards left
//     in the other hands (number = face value, action = 20, wild = 50).
//     First to kTargetScore wins the match.

#pragma once

#include <cstdint>
#include <random>
#include <vector>

namespace onecard {

enum Color : int { Red = 0, Yellow = 1, Green = 2, Blue = 3, NoColor = 4 };
enum Kind : int { Number = 0, Skip = 1, Reverse = 2, DrawTwo = 3, Wild = 4, WildDrawFour = 5 };

constexpr int kDeckSize    = 108;
constexpr int kHandSize    = 7;
constexpr int kMinPlayers  = 2;
constexpr int kMaxPlayers  = 4;
constexpr int kTargetScore = 500;

struct Card
{
	int id = -1;
	Color color = NoColor;
	Kind kind = Number;
	int number = 0;

	bool valid() const { return id >= 0; }
	bool isWild() const { return kind == Wild || kind == WildDrawFour; }
	int points() const;
};

// Card for an id in [0, kDeckSize); an invalid Card (id -1) otherwise.
Card cardFromId(int id);
bool isValidColor(int color);

struct Event
{
	enum Type {
		RoundStarted, // seat = first player, card = first discard
		Played,       // seat played card; color = colour in force afterwards
		Drew,         // seat drew count cards (normal draw)
		Passed,       // seat kept the drawn card
		Skipped,      // seat loses its turn
		Reversed,     // direction changed
		Penalty,      // seat drew count cards because of Draw Two / Wild Draw Four
		CalledOne,    // seat called ONE
		Caught,       // seat (target) caught by `count` (catcher seat): drew 2
		Reshuffled,   // discard pile shuffled into the draw pile
		RoundWon,     // seat won the round, count = points scored
		MatchWon      // seat won the match
	};
	Type type;
	int seat = -1;
	int card = -1;
	int count = 0;
	int color = NoColor;
};

class Engine
{
public:
	enum Phase { Idle, Playing, RoundOver, MatchOver };

	// Starts a match for `players` seats (2..4) and deals the first round.
	bool newMatch(int players, uint32_t seed);
	// Deals the next round after RoundOver. The dealer moves one seat.
	bool nextRound();

	// Actions. They return false and change nothing when not allowed.
	bool play(int seat, int cardId, Color chosen = NoColor);
	bool draw(int seat);
	bool pass(int seat);
	bool callOne(int seat);
	bool catchPlayer(int catcher, int target);

	// Queries
	bool isPlayable(int seat, int cardId) const;
	std::vector<int> playableCards(int seat) const;
	bool canCallOne(int seat) const;

	Phase phase() const { return mPhase; }
	int players() const { return mPlayers; }
	int turn() const { return mTurn; }
	int direction() const { return mDirection; }
	int dealer() const { return mDealer; }
	int topCard() const { return mDiscard.empty() ? -1 : mDiscard.back(); }
	Color currentColor() const { return mColor; }
	const std::vector<int> &hand(int seat) const;
	int handSize(int seat) const { return static_cast<int>(hand(seat).size()); }
	bool oneCalled(int seat) const;
	int vulnerable() const { return mVulnerable; }  // seat that can be caught, or -1
	int drawnCard() const { return mDrawnCard; }   // card the player on turn may still play, or -1
	int drawPileSize() const { return static_cast<int>(mDrawPile.size()); }
	int discardSize() const { return static_cast<int>(mDiscard.size()); }
	int score(int seat) const;
	int roundWinner() const { return mRoundWinner; }
	int roundPoints() const { return mRoundPoints; }
	int round() const { return mRound; }
	int nextSeat(int from, int steps = 1) const;

	// Events produced since the last call, oldest first.
	std::vector<Event> takeEvents();

private:
	void dealRound();
	void advance(int steps);
	int drawOne(); // -1 when no card is left anywhere
	int giveCards(int seat, int count); // returns how many were actually drawn
	void endRound(int winner);
	void closeCatchWindow(int actingSeat);
	bool removeFromHand(int seat, int cardId);

	struct Seat {
		std::vector<int> hand;
		bool oneCalled = false;
		int score = 0;
	};

	std::mt19937 mRng;
	Phase mPhase = Idle;
	int mPlayers = 0;
	std::vector<Seat> mSeats;
	std::vector<int> mDrawPile; // back() is the top
	std::vector<int> mDiscard;  // back() is the top
	Color mColor = NoColor;
	int mTurn = 0;
	int mDirection = 1;
	int mDealer = 0;
	int mVulnerable = -1;
	int mDrawnCard = -1;
	int mRoundWinner = -1;
	int mRoundPoints = 0;
	int mRound = 0;
	std::vector<Event> mEvents;
};

} // namespace onecard
