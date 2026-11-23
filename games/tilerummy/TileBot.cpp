/*******************************************************************************
 * games/tilerummy/TileBot.cpp                                                 *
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

#include "TileBot.h"

#include <algorithm>

namespace tilerummy {

namespace {

using Sets = std::vector<std::vector<int>>;

// A set made of tile kinds (key = colour * 13 + number - 1) plus jokers.
struct Candidate
{
	std::vector<int> keys;
	int jokers = 0;
	int points = 0;
};

struct Pool
{
	std::vector<int> byKey[52];   // tile ids still free, per kind
	std::vector<int> jokers;

	explicit Pool(const std::vector<int> &tiles)
	{
		for (int t : tiles) (isJoker(t) ? jokers : byKey[tileKey(t)]).push_back(t);
	}
};

std::vector<Candidate> candidates(const Pool &pool)
{
	std::vector<Candidate> out;
	const int jok = int(pool.jokers.size());
	auto have = [&pool](int color, int number) { return !pool.byKey[color * 13 + number - 1].empty(); };

	// Groups
	for (int n = 1; n <= 13; ++n) {
		std::vector<int> colors;
		for (int c = 0; c < 4; ++c) if (have(c, n)) colors.push_back(c);
		const int k = int(colors.size());
		for (int mask = 1; mask < (1 << k); ++mask) {
			Candidate cand;
			for (int i = 0; i < k; ++i) if (mask & (1 << i)) cand.keys.push_back(colors[i] * 13 + n - 1);
			const int real = int(cand.keys.size());
			for (int j = std::max(0, 3 - real); j <= std::min(jok, 4 - real); ++j) {
				Candidate c = cand;
				c.jokers = j;
				c.points = n * (real + j);
				if (real + j >= 3) out.push_back(c);
			}
		}
	}
	// Runs
	for (int c = 0; c < 4; ++c)
		for (int start = 1; start <= 11; ++start) {
			Candidate cand;
			int missing = 0;
			for (int len = 1; start + len - 1 <= 13; ++len) {
				const int n = start + len - 1;
				if (have(c, n)) cand.keys.push_back(c * 13 + n - 1);
				else ++missing;
				if (missing > jok) break;
				if (len >= 3 && !cand.keys.empty()) {
					Candidate x = cand;
					x.jokers = missing;
					x.points = len * start + len * (len - 1) / 2;
					out.push_back(x);
				}
			}
		}
	return out;
}

struct Search
{
	const std::vector<Candidate> *cands = nullptr;
	int counts[52] = {};
	int jokers = 0;
	int minPoints = 0;
	long nodes = 0;
	long maxNodes = 40000;

	std::vector<int> current, best;
	int bestScore = -1;

	void run(size_t from, int tiles, int points, int jokersUsed)
	{
		if (++nodes > maxNodes) return;
		if (points >= minPoints && tiles > 0) {
			const int score = tiles * 100 + points - jokersUsed * 60;
			if (score > bestScore) { bestScore = score; best = current; }
		}
		for (size_t i = from; i < cands->size(); ++i) {
			const Candidate &c = (*cands)[i];
			if (c.jokers > jokers) continue;
			bool ok = true;
			for (int k : c.keys) if (counts[k] == 0) { ok = false; break; }
			if (!ok) continue;
			for (int k : c.keys) --counts[k];
			jokers -= c.jokers;
			current.push_back(int(i));
			// The same candidate may be used twice (both copies of the tiles).
			run(i, tiles + int(c.keys.size()) + c.jokers, points + c.points, jokersUsed + c.jokers);
			current.pop_back();
			jokers += c.jokers;
			for (int k : c.keys) ++counts[k];
			if (nodes > maxNodes) return;
		}
	}
};

// Best new sets from these tiles (with at least minPoints). Takes the used
// tiles out of rack.
Sets bestNewSets(std::vector<int> &rack, int minPoints)
{
	Pool pool(rack);
	const std::vector<Candidate> cands = candidates(pool);
	Search s;
	s.cands = &cands;
	for (int t : rack) if (!isJoker(t)) ++s.counts[tileKey(t)];
	s.jokers = int(pool.jokers.size());
	s.minPoints = minPoints;
	s.run(0, 0, 0, 0);

	Sets sets;
	for (int i : s.best) {
		const Candidate &c = cands[i];
		std::vector<int> tiles;
		for (int k : c.keys) { tiles.push_back(pool.byKey[k].back()); pool.byKey[k].pop_back(); }
		for (int j = 0; j < c.jokers; ++j) { tiles.push_back(pool.jokers.back()); pool.jokers.pop_back(); }
		std::vector<int> ordered;
		if (!arrangeSet(tiles, ordered)) continue;   // cannot happen, but stay safe
		sets.push_back(ordered);
		for (int t : ordered) rack.erase(std::find(rack.begin(), rack.end(), t));
	}
	return sets;
}

bool removeOne(std::vector<int> &rack, int tile)
{
	auto it = std::find(rack.begin(), rack.end(), tile);
	if (it == rack.end()) return false;
	rack.erase(it);
	return true;
}

// Adds rack tiles to the sets on the table (no jokers unless onlyJokers).
bool layOff(Sets &sets, std::vector<int> &rack, bool jokersToo)
{
	bool any = false;
	for (bool again = true; again;) {
		again = false;
		for (size_t r = 0; r < rack.size() && !again; ++r) {
			const int t = rack[r];
			if (isJoker(t) && !jokersToo) continue;
			for (std::vector<int> &s : sets) {
				std::vector<int> grown = s, ordered;
				grown.push_back(t);
				if (arrangeSet(grown, ordered)) {
					s = ordered;
					rack.erase(rack.begin() + long(r));
					again = any = true;
					break;
				}
			}
		}
	}
	return any;
}

// What is left of set s without the tile at pos (two sets when a long run
// is cut in the middle). False when a rest would not be valid.
bool without(const std::vector<int> &s, size_t pos, Sets &rest)
{
	rest.clear();
	std::vector<int> left(s.begin(), s.begin() + long(pos)), right(s.begin() + long(pos) + 1, s.end());
	bool run = false;
	validSet(s, nullptr, &run);
	if (!run) {
		left.insert(left.end(), right.begin(), right.end());
		if (!validSet(left)) return false;
		rest.push_back(left);
		return true;
	}
	for (std::vector<int> *part : { &left, &right }) {
		if (part->empty()) continue;
		if (!validSet(*part)) return false;
		rest.push_back(*part);
	}
	return true;
}

struct Spare { size_t set; size_t pos; int tile; };

std::vector<Spare> spares(const Sets &sets)
{
	std::vector<Spare> out;
	Sets rest;
	for (size_t i = 0; i < sets.size(); ++i)
		for (size_t p = 0; p < sets[i].size(); ++p)
			if (without(sets[i], p, rest)) out.push_back({i, p, sets[i][p]});
	return out;
}

// Replaces sets[a] (and sets[b], when b != a) by their rests without the
// given tiles.
bool takeSpares(Sets &sets, const std::vector<Spare> &taken)
{
	Sets next;
	for (size_t i = 0; i < sets.size(); ++i) {
		std::vector<size_t> positions;
		for (const Spare &sp : taken) if (sp.set == i) positions.push_back(sp.pos);
		if (positions.empty()) { next.push_back(sets[i]); continue; }
		if (positions.size() > 1) return false;
		Sets rest;
		if (!without(sets[i], positions[0], rest)) return false;
		next.insert(next.end(), rest.begin(), rest.end());
	}
	sets.swap(next);
	return true;
}

// A rack tile + (another rack tile or a spare) + a spare make a new set.
bool steal(Sets &sets, std::vector<int> &rack)
{
	const std::vector<Spare> sp = spares(sets);
	std::vector<int> ordered;
	for (size_t a = 0; a < rack.size(); ++a) {
		const int t = rack[a];
		if (isJoker(t)) continue;
		for (size_t x = 0; x < sp.size(); ++x) {
			// t + rack tile + spare
			for (size_t b = 0; b < rack.size(); ++b) {
				if (b == a || isJoker(rack[b])) continue;
				if (!arrangeSet({t, rack[b], sp[x].tile}, ordered)) continue;
				Sets next = sets;
				if (!takeSpares(next, {sp[x]})) continue;
				next.push_back(ordered);
				const int u = rack[b];
				removeOne(rack, t);
				removeOne(rack, u);
				sets.swap(next);
				return true;
			}
			// t + two spares from different sets
			for (size_t y = x + 1; y < sp.size(); ++y) {
				if (sp[y].set == sp[x].set) continue;
				if (!arrangeSet({t, sp[x].tile, sp[y].tile}, ordered)) continue;
				Sets next = sets;
				if (!takeSpares(next, {sp[x], sp[y]})) continue;
				next.push_back(ordered);
				removeOne(rack, t);
				sets.swap(next);
				return true;
			}
		}
	}
	return false;
}

// Replace a joker on the table by a rack tile and use the joker at once in
// a new set with two rack tiles.
bool winJoker(Sets &sets, std::vector<int> &rack)
{
	std::vector<int> ordered;
	for (size_t i = 0; i < sets.size(); ++i)
		for (size_t p = 0; p < sets[i].size(); ++p) {
			const int joker = sets[i][p];
			if (!isJoker(joker)) continue;
			for (size_t r = 0; r < rack.size(); ++r) {
				if (isJoker(rack[r])) continue;
				std::vector<int> replaced = sets[i];
				replaced[p] = rack[r];
				if (!validSet(replaced)) continue;
				std::vector<int> rest = rack;
				rest.erase(rest.begin() + long(r));
				for (size_t a = 0; a < rest.size(); ++a)
					for (size_t b = a + 1; b < rest.size(); ++b)
						if (arrangeSet({joker, rest[a], rest[b]}, ordered)) {
							const int ta = rest[a], tb = rest[b];
							sets[i] = replaced;
							sets.push_back(ordered);
							removeOne(rack, sets[i][p]);
							removeOne(rack, ta);
							removeOne(rack, tb);
							return true;
						}
			}
		}
	return false;
}

} // namespace

BotMove Bot::decide(const Engine &e, int seat, std::mt19937 &)
{
	BotMove move;
	if (e.phase() != Engine::Playing || e.turn() != seat) return move;

	Sets table;
	for (const Set &s : findSets(e.cells())) table.push_back(s.tiles);
	std::vector<int> rack = e.rack(seat);
	const size_t before = rack.size();

	Sets sets = table;
	if (!e.melded(seat)) {
		Sets fresh = bestNewSets(rack, kInitialMeld);
		sets.insert(sets.end(), fresh.begin(), fresh.end());
	} else {
		Sets fresh = bestNewSets(rack, 0);
		sets.insert(sets.end(), fresh.begin(), fresh.end());
		for (int guard = 0; guard < 40; ++guard) {
			bool changed = layOff(sets, rack, false);
			if (!changed) changed = steal(sets, rack);
			if (!changed) changed = winJoker(sets, rack);
			if (!changed) break;
		}
		// Only jokers left: put them anywhere and go out.
		bool onlyJokers = !rack.empty();
		for (int t : rack) if (!isJoker(t)) onlyJokers = false;
		if (onlyJokers) layOff(sets, rack, true);
	}
	if (rack.size() == before) return move;

	std::vector<int> cells;
	if (!layoutSets(e.cells(), sets, cells) || e.checkMove(seat, cells) != Engine::Ok) {
		// Something did not work out: fall back to new sets of the rack only.
		std::vector<int> simple = e.rack(seat);
		Sets fresh = bestNewSets(simple, e.melded(seat) ? 0 : kInitialMeld);
		if (fresh.empty()) return move;
		Sets all = table;
		all.insert(all.end(), fresh.begin(), fresh.end());
		if (!layoutSets(e.cells(), all, cells) || e.checkMove(seat, cells) != Engine::Ok) return move;
	}
	move.play = true;
	move.cells = cells;
	return move;
}

} // namespace tilerummy
