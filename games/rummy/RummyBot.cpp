/*******************************************************************************
 * games/rummy/RummyBot.cpp                                                    *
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

#include "RummyBot.h"

#include <algorithm>

namespace rummy {

namespace {
int points(const std::vector<int> &cards)
{
	int p = 0;
	for (int c : cards) p += cardPoints(c);
	return p;
}

// How much a card is worth keeping: cards close to others may become melds.
int partners(const std::vector<int> &hand, int card)
{
	int n = 0;
	for (int o : hand) {
		if (o == card) continue;
		if (rankOf(o) == rankOf(card)) n += 2;
		else if (suitOf(o) == suitOf(card)) {
			const int d = std::abs(rankOf(o) - rankOf(card));
			if (d == 1 || d == 12) n += 2;  // neighbours (A-2 wraps for ace low)
			else if (d == 2 || d == 11) n += 1;
		}
	}
	return n;
}
}

bool Bot::bestMeld(const std::vector<int> &hand, std::vector<int> &best)
{
	best.clear();
	int bestPoints = -1;
	auto consider = [&](const std::vector<int> &cand) {
		if (cand.size() < 3 || !makeMeld(cand, nullptr)) return;
		const int p = points(cand) + int(cand.size()) * 3;
		if (p > bestPoints) { bestPoints = p; best = cand; }
	};
	// Sets: all cards of a rank.
	for (int r = 0; r < 13; ++r) {
		std::vector<int> set;
		for (int c : hand) if (rankOf(c) == r) set.push_back(c);
		consider(set);
	}
	// Runs: longest consecutive stretches per suit, ace low and ace high.
	for (int s = 0; s < 4; ++s) {
		for (int aceHigh = 0; aceHigh < 2; ++aceHigh) {
			int byValue[15];
			std::fill(byValue, byValue + 15, -1);
			for (int c : hand) {
				if (suitOf(c) != s) continue;
				const int r = rankOf(c);
				byValue[r == 12 ? (aceHigh ? 14 : 1) : r + 2] = c;
			}
			std::vector<int> run;
			for (int v = 1; v <= 14; ++v) {
				if (byValue[v] >= 0) { run.push_back(byValue[v]); continue; }
				consider(run);
				run.clear();
			}
			consider(run);
		}
	}
	return !best.empty();
}

BotStep Bot::next(const Engine &e, int seat, std::mt19937 &rng)
{
	BotStep step;
	if (e.turn() != seat) return step;
	const std::vector<int> &hand = e.hand(seat);

	if (e.phase() == Engine::Drawing) {
		const int top = e.discardTop();
		bool useful = false;
		if (top >= 0) {
			for (int m = 0; m < int(e.melds().size()) && !useful; ++m) useful = e.fits(top, m);
			if (!useful) {
				std::vector<int> with = hand, meld;
				with.push_back(top);
				useful = bestMeld(with, meld) && std::find(meld.begin(), meld.end(), top) != meld.end();
			}
		}
		step.action = useful ? BotStep::DrawDiscard : BotStep::DrawStock;
		return step;
	}
	if (e.phase() != Engine::Playing) return step;

	// 1. Put down melds.
	std::vector<int> meld;
	if (bestMeld(hand, meld)) {
		step.action = BotStep::Meld;
		step.cards = meld;
		return step;
	}
	// 2. Lay off what fits.
	for (int c : hand)
		for (int m = 0; m < int(e.melds().size()); ++m)
			if (e.canLayOff(seat, c, m)) {
				step.action = BotStep::LayOff;
				step.card = c;
				step.meld = m;
				return step;
			}
	// 3. Discard the least useful, highest card.
	int best = -1, bestScore = -1000;
	for (int c : hand) {
		if (!e.canDiscard(seat, c)) continue;
		const int s = cardPoints(c) * 4 - partners(hand, c) * 9 + std::uniform_int_distribution<int>(0, 3)(rng);
		if (s > bestScore) { bestScore = s; best = c; }
	}
	step.action = BotStep::Discard;
	step.card = best;
	return step;
}

} // namespace rummy
