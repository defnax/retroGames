/*******************************************************************************
 * games/tilerummy/TileEngine.cpp                                              *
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

#include "TileEngine.h"

#include <algorithm>

namespace tilerummy {

int rackPoints(int tile)
{
	return isJoker(tile) ? kJokerPoints : numberOf(tile);
}

/* ------------------------------------------------------------------------ */
/* Sets                                                                      */

bool validSet(const std::vector<int> &tiles, int *points, bool *run)
{
	const int n = int(tiles.size());
	if (n < 3) return false;
	std::vector<int> real;
	for (int t : tiles) {
		if (!validTile(t)) return false;
		if (!isJoker(t)) real.push_back(t);
	}
	if (real.empty()) return false;

	int best = -1;
	bool isRun = false;

	// Group: same number, different colours.
	if (n <= 4) {
		bool ok = true;
		bool used[4] = {};
		for (int t : real) {
			if (numberOf(t) != numberOf(real[0]) || used[colorOf(t)]) { ok = false; break; }
			used[colorOf(t)] = true;
		}
		if (ok) best = numberOf(real[0]) * n;
	}
	// Run: one colour, ascending by one from left to right.
	if (n <= 13) {
		int start = 0;
		bool ok = true;
		for (int i = 0; i < n && ok; ++i) {
			if (isJoker(tiles[i])) continue;
			if (colorOf(tiles[i]) != colorOf(real[0])) ok = false;
			else if (start == 0) start = numberOf(tiles[i]) - i;
			else if (numberOf(tiles[i]) != start + i) ok = false;
		}
		if (ok && start >= 1 && start + n - 1 <= 13) {
			const int pts = n * start + n * (n - 1) / 2;
			if (pts > best) { best = pts; isRun = true; }
		}
	}
	if (best < 0) return false;
	if (points) *points = best;
	if (run) *run = isRun;
	return true;
}

bool arrangeSet(const std::vector<int> &tiles, std::vector<int> &ordered)
{
	const int n = int(tiles.size());
	if (n < 3) return false;
	std::vector<int> real, jokers;
	for (int t : tiles) (isJoker(t) ? jokers : real).push_back(t);
	if (real.empty()) return false;

	// Run: one colour, different numbers, jokers fill the gaps, then extend.
	bool sameColor = true;
	for (int t : real) if (colorOf(t) != colorOf(real[0])) sameColor = false;
	if (sameColor && n <= 13) {
		std::vector<int> sorted = real;
		std::sort(sorted.begin(), sorted.end(), [](int a, int b) { return numberOf(a) < numberOf(b); });
		bool distinct = true;
		for (size_t i = 1; i < sorted.size(); ++i)
			if (numberOf(sorted[i]) == numberOf(sorted[i - 1])) distinct = false;
		if (distinct) {
			int lo = numberOf(sorted.front()), hi = numberOf(sorted.back());
			const int gaps = hi - lo + 1 - int(sorted.size());
			if (gaps <= int(jokers.size())) {
				int extra = int(jokers.size()) - gaps;
				while (extra > 0 && hi < 13) { ++hi; --extra; }
				while (extra > 0 && lo > 1) { --lo; --extra; }
				if (extra == 0) {
					ordered.clear();
					size_t r = 0, j = 0;
					for (int v = lo; v <= hi; ++v) {
						if (r < sorted.size() && numberOf(sorted[r]) == v) ordered.push_back(sorted[r++]);
						else ordered.push_back(jokers[j++]);
					}
					if (validSet(ordered)) return true;
				}
			}
		}
	}
	// Group
	if (n <= 4) {
		ordered = real;
		std::sort(ordered.begin(), ordered.end(), [](int a, int b) { return colorOf(a) < colorOf(b); });
		ordered.insert(ordered.end(), jokers.begin(), jokers.end());
		if (validSet(ordered)) return true;
	}
	return false;
}

std::vector<Set> findSets(const std::vector<int> &cells)
{
	std::vector<Set> sets;
	if (int(cells.size()) != kCells) return sets;
	for (int r = 0; r < kRows; ++r) {
		int c = 0;
		while (c < kCols) {
			if (cells[r * kCols + c] < 0) { ++c; continue; }
			Set s;
			s.firstCell = r * kCols + c;
			while (c < kCols && cells[r * kCols + c] >= 0) s.tiles.push_back(cells[r * kCols + c++]);
			s.valid = validSet(s.tiles, &s.points, &s.run);
			sets.push_back(s);
		}
	}
	return sets;
}

namespace {
bool fits(const std::vector<int> &cells, int r, int c, int len)
{
	if (c + len > kCols) return false;
	if (c > 0 && cells[r * kCols + c - 1] >= 0) return false;
	if (c + len < kCols && cells[r * kCols + c + len] >= 0) return false;
	for (int i = 0; i < len; ++i) if (cells[r * kCols + c + i] >= 0) return false;
	return true;
}

bool place(std::vector<int> &cells, const std::vector<int> &tiles)
{
	const int len = int(tiles.size());
	for (int r = 0; r < kRows; ++r)
		for (int c = 0; c + len <= kCols; ++c)
			if (fits(cells, r, c, len)) {
				for (int i = 0; i < len; ++i) cells[r * kCols + c + i] = tiles[i];
				return true;
			}
	return false;
}
}

bool layoutSets(const std::vector<int> &oldCells, const std::vector<std::vector<int>> &sets, std::vector<int> &cells)
{
	cells.assign(kCells, -1);
	const std::vector<Set> old = findSets(oldCells);
	std::vector<bool> oldUsed(old.size(), false), placed(sets.size(), false);
	for (size_t i = 0; i < sets.size(); ++i)
		for (size_t o = 0; o < old.size(); ++o)
			if (!oldUsed[o] && old[o].tiles == sets[i]) {
				for (size_t k = 0; k < sets[i].size(); ++k) cells[old[o].firstCell + int(k)] = sets[i][k];
				oldUsed[o] = placed[i] = true;
				break;
			}
	bool ok = true;
	for (size_t i = 0; i < sets.size() && ok; ++i)
		if (!placed[i]) ok = place(cells, sets[i]);
	if (ok) return true;

	// Full repack, longest sets first.
	std::vector<std::vector<int>> order = sets;
	std::stable_sort(order.begin(), order.end(), [](const std::vector<int> &a, const std::vector<int> &b) {
		return a.size() > b.size();
	});
	cells.assign(kCells, -1);
	for (const std::vector<int> &s : order) if (!place(cells, s)) return false;
	return true;
}

/* ------------------------------------------------------------------------ */
/* Game                                                                      */

bool Engine::newGame(int players, uint32_t seed)
{
	if (players < kMinPlayers || players > kMaxPlayers) return false;
	mRng.seed(seed);
	mPlayers = players;
	for (int s = 0; s < kMaxPlayers; ++s) mScores[s] = 0;
	mRound = 0;
	mEvents.clear();
	startRound();
	return true;
}

bool Engine::nextRound()
{
	if (mPhase != RoundOver) return false;
	startRound();
	return true;
}

void Engine::startRound()
{
	++mRound;
	mPool.resize(kTiles);
	for (int i = 0; i < kTiles; ++i) mPool[i] = i;
	std::shuffle(mPool.begin(), mPool.end(), mRng);
	for (int s = 0; s < kMaxPlayers; ++s) {
		mRacks[s].clear();
		mMelded[s] = false;
		mRoundScores[s] = 0;
	}
	for (int s = 0; s < mPlayers; ++s)
		for (int i = 0; i < kStartTiles; ++i) { mRacks[s].push_back(mPool.back()); mPool.pop_back(); }
	mCells.assign(kCells, -1);
	mTurn = (mRound - 1) % mPlayers;
	++mTurnId;
	mPasses = 0;
	mWinner = -1;
	mBlocked = false;
	mLastPlaced.clear();
	mPhase = Playing;
	mEvents.push_back({Event::RoundStarted, mTurn, mRound, -1});
}

int Engine::rackValue(int seat) const
{
	int v = 0;
	for (int t : mRacks[seat]) v += rackPoints(t);
	return v;
}

MoveResult checkTable(const std::vector<int> &oldCells, const std::vector<int> &cells,
                      const std::vector<int> &rack, bool melded, int *initialPoints, int *playedCount)
{
	if (int(cells.size()) != kCells || int(oldCells.size()) != kCells) return BadTiles;

	bool onNew[kTiles] = {}, onOld[kTiles] = {}, inRack[kTiles] = {};
	for (int t : oldCells) if (validTile(t)) onOld[t] = true;
	for (int t : rack) if (validTile(t)) inRack[t] = true;
	int played = 0;
	for (int t : cells) {
		if (t < 0) continue;
		if (!validTile(t) || onNew[t]) return BadTiles;
		onNew[t] = true;
		if (!onOld[t]) {
			if (!inRack[t]) return BadTiles;   // not this player's tile
			++played;
		}
	}
	if (playedCount) *playedCount = played;
	for (int t = 0; t < kTiles; ++t) if (onOld[t] && !onNew[t]) return BadTiles;   // table tile taken away
	if (played == 0) return NothingPlayed;

	// Initial meld: own tiles only, the table stays as it is.
	if (!melded)
		for (int c = 0; c < kCells; ++c) if (oldCells[c] >= 0 && cells[c] != oldCells[c]) return InitialTouchesTable;

	const std::vector<Set> sets = findSets(cells);
	int points = 0;
	for (const Set &s : sets) {
		bool hasOld = false, hasNew = false;
		for (int t : s.tiles) (onOld[t] ? hasOld : hasNew) = true;
		if (!melded && hasOld && hasNew) return InitialTouchesTable;
		if (hasNew && !hasOld) points += s.points;
	}
	if (initialPoints) *initialPoints = points;
	for (const Set &s : sets) if (!s.valid) return InvalidSets;
	if (!melded && points < kInitialMeld) return InitialTooLow;
	return MoveOk;
}

Engine::MoveResult Engine::checkMove(int seat, const std::vector<int> &cells, int *initialPoints) const
{
	if (mPhase != Playing || seat != mTurn) return NotYourTurn;
	return checkTable(mCells, cells, mRacks[seat], mMelded[seat], initialPoints);
}

Engine::MoveResult Engine::play(int seat, const std::vector<int> &cells)
{
	int initial = 0;
	const MoveResult r = checkMove(seat, cells, &initial);
	if (r != Ok) return r;
	bool onOld[kTiles] = {};
	for (int t : mCells) if (t >= 0) onOld[t] = true;
	mLastPlaced.clear();
	for (int t : cells) if (t >= 0 && !onOld[t]) mLastPlaced.push_back(t);
	std::vector<int> &rack = mRacks[seat];
	for (int t : mLastPlaced) rack.erase(std::find(rack.begin(), rack.end(), t));
	mCells = cells;
	if (!mMelded[seat]) {
		mMelded[seat] = true;
		mEvents.push_back({Event::InitialMeld, seat, initial, -1});
	}
	mEvents.push_back({Event::Played, seat, int(mLastPlaced.size()), -1});
	mPasses = 0;
	if (rack.empty()) endRound(seat);
	else nextTurn();
	return Ok;
}

bool Engine::takeFromPool(int seat, int count)
{
	int taken = 0;
	for (; taken < count && !mPool.empty(); ++taken) {
		const int t = mPool.back();
		mPool.pop_back();
		mRacks[seat].push_back(t);
		mEvents.push_back({Event::Drew, seat, 1, t});
	}
	return taken > 0;
}

bool Engine::draw(int seat)
{
	if (mPhase != Playing || seat != mTurn) return false;
	mLastPlaced.clear();
	if (mPool.empty()) {
		mEvents.push_back({Event::Passed, seat, 0, -1});
		if (++mPasses >= mPlayers) { endRound(-1); return true; }
	} else {
		takeFromPool(seat, 1);
		mPasses = 0;
	}
	nextTurn();
	return true;
}

bool Engine::penalty(int seat)
{
	if (mPhase != Playing || seat != mTurn) return false;
	if (mPool.empty()) return draw(seat);
	mLastPlaced.clear();
	const int n = std::min(kPenaltyTiles, int(mPool.size()));
	mEvents.push_back({Event::Penalty, seat, n, -1});
	takeFromPool(seat, n);
	mPasses = 0;
	nextTurn();
	return true;
}

void Engine::nextTurn()
{
	mTurn = (mTurn + 1) % mPlayers;
	++mTurnId;
}

void Engine::endRound(int winner)
{
	int total = 0;
	if (winner >= 0) {
		for (int s = 0; s < mPlayers; ++s) {
			if (s == winner) continue;
			const int v = rackValue(s);
			mRoundScores[s] = -v;
			total += v;
		}
	} else {
		// Blocked: the lowest rack wins the differences.
		mBlocked = true;
		winner = 0;
		for (int s = 1; s < mPlayers; ++s) if (rackValue(s) < rackValue(winner)) winner = s;
		const int low = rackValue(winner);
		for (int s = 0; s < mPlayers; ++s) {
			if (s == winner) continue;
			mRoundScores[s] = -(rackValue(s) - low);
			total += rackValue(s) - low;
		}
	}
	mRoundScores[winner] = total;
	for (int s = 0; s < mPlayers; ++s) mScores[s] += mRoundScores[s];
	mWinner = winner;
	mPhase = RoundOver;
	++mTurnId;
	mEvents.push_back({mBlocked ? Event::Blocked : Event::RoundWon, winner, total, -1});
}

std::vector<Event> Engine::takeEvents()
{
	std::vector<Event> out;
	out.swap(mEvents);
	return out;
}

} // namespace tilerummy
