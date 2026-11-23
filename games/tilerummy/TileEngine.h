/*******************************************************************************
 * games/tilerummy/TileEngine.h                                                *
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

// Rules of Tile Rummy (the rummy game with numbered tiles), no Qt.
//
// 106 tiles: numbers 1..13 in four colours, twice each, plus two jokers.
// Everybody gets 14 tiles. On your turn you either put tiles from your rack
// on the table, or draw one tile from the pool. The table is a grid; a "set"
// is a row of tiles side by side (an empty cell separates sets):
//   - group: 3 or 4 tiles of the same number in different colours,
//   - run:   3 or more consecutive numbers of one colour, ascending from
//            left to right, 1 is never after 13.
// Jokers stand for any tile. Your first play (the initial meld) must be made
// of your own tiles only and be worth 30 points or more. After that you may
// rearrange the whole table freely, as long as at the end of the turn every
// set is valid, no tile of the table went back to a rack, and you played at
// least one tile of your own. A joker on the table can be won back by
// replacing it: it then has to be used again in the same turn (it may never
// go to a rack). Too slow: tiles back to the rack and 3 penalty tiles.
//
// The first to empty the rack wins the round: the others lose the value of
// their tiles (joker 30), the winner gets the sum. When the pool is empty and
// nobody can play any more, the lowest rack wins the difference.
//
// Tile id: 0..103 = copy * 52 + colour * 13 + (number - 1); 104, 105 = jokers.

#pragma once

#include <cstdint>
#include <random>
#include <vector>

namespace tilerummy {

constexpr int kMinPlayers = 2;
constexpr int kMaxPlayers = 4;
constexpr int kTiles = 106;
constexpr int kStartTiles = 14;
constexpr int kInitialMeld = 30;
constexpr int kJokerPoints = 30;
constexpr int kPenaltyTiles = 3;
constexpr int kRows = 8;
constexpr int kCols = 24;
constexpr int kCells = kRows * kCols;

enum Color { Black = 0, Red = 1, Blue = 2, Orange = 3 };

inline bool validTile(int t) { return t >= 0 && t < kTiles; }
inline bool isJoker(int t) { return t >= 104; }
inline int colorOf(int t) { return (t % 52) / 13; }
inline int numberOf(int t) { return t % 13 + 1; }
inline int tileKey(int t) { return t % 52; }    // the same for both copies
int rackPoints(int tile);                        // number, joker 30

// One set as it lies on the table.
struct Set
{
	std::vector<int> tiles;   // left to right
	int firstCell = 0;
	bool valid = false;
	bool run = false;
	int points = 0;           // with the values the jokers stand for
};

// Checks a set (tiles left to right). points: value with jokers counted as
// the tile they replace (the higher one when a set could be both).
bool validSet(const std::vector<int> &tiles, int *points = nullptr, bool *run = nullptr);
// Puts tiles in an order that makes a valid set (jokers in the gaps of a
// run). False when they cannot make one set.
bool arrangeSet(const std::vector<int> &tiles, std::vector<int> &ordered);
// The sets of a table grid: tiles side by side in one row.
std::vector<Set> findSets(const std::vector<int> &cells);
// Lays sets out on a grid: sets found unchanged in old keep their place,
// the others go to free space. False when they do not fit.
bool layoutSets(const std::vector<int> &oldCells, const std::vector<std::vector<int>> &sets,
                std::vector<int> &cells);

// Result of a turn, see Engine::checkMove.
enum MoveResult { MoveOk, NotYourTurn, BadTiles, NothingPlayed, InvalidSets, InitialTooLow, InitialTouchesTable };
// Checks a whole turn: the table was oldCells, the player owns rack and has
// (not) made the initial meld yet. Also used by the table window to check
// the arrangement while the player is moving tiles.
MoveResult checkTable(const std::vector<int> &oldCells, const std::vector<int> &cells,
                      const std::vector<int> &rack, bool melded, int *initialPoints = nullptr, int *played = nullptr);

struct Event
{
	enum Type { RoundStarted, Played, InitialMeld, Drew, Penalty, Passed, RoundWon, Blocked };
	Type type;
	int seat = -1;
	int value = 0;     // Played: tiles; InitialMeld: points; Penalty: tiles; RoundWon: points
	int tile = -1;     // Drew: the tile (only shown to that player)
};

class Engine
{
public:
	enum Phase { Idle, Playing, RoundOver };
	using MoveResult = tilerummy::MoveResult;
	static constexpr MoveResult Ok = MoveOk;

	bool newGame(int players, uint32_t seed);
	bool nextRound();

	MoveResult checkMove(int seat, const std::vector<int> &cells, int *initialPoints = nullptr) const;
	MoveResult play(int seat, const std::vector<int> &cells);
	bool draw(int seat);            // or pass when the pool is empty
	bool penalty(int seat);         // too slow with an invalid table

	Phase phase() const { return mPhase; }
	int players() const { return mPlayers; }
	int turn() const { return mTurn; }
	int turnId() const { return mTurnId; }
	int round() const { return mRound; }
	const std::vector<int> &cells() const { return mCells; }
	const std::vector<int> &rack(int seat) const { return mRacks[seat]; }
	bool melded(int seat) const { return mMelded[seat]; }
	int poolSize() const { return int(mPool.size()); }
	int score(int seat) const { return mScores[seat]; }
	int roundScore(int seat) const { return mRoundScores[seat]; }
	int winner() const { return mWinner; }
	bool blocked() const { return mBlocked; }
	const std::vector<int> &lastPlaced() const { return mLastPlaced; }
	int rackValue(int seat) const;

	std::vector<Event> takeEvents();

private:
	void startRound();
	void nextTurn();
	void endRound(int winner);
	bool takeFromPool(int seat, int count);

	std::mt19937 mRng;
	int mPlayers = 0;
	Phase mPhase = Idle;
	std::vector<int> mPool;
	std::vector<int> mRacks[kMaxPlayers];
	std::vector<int> mCells;
	bool mMelded[kMaxPlayers] = {};
	int mScores[kMaxPlayers] = {};
	int mRoundScores[kMaxPlayers] = {};
	int mTurn = 0;
	int mTurnId = 0;
	int mRound = 0;
	int mPasses = 0;
	int mWinner = -1;
	bool mBlocked = false;
	std::vector<int> mLastPlaced;
	std::vector<Event> mEvents;
};

} // namespace tilerummy
