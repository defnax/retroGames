/*******************************************************************************
 * games/hearts/HeartsBot.cpp                                                  *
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

#include "HeartsBot.h"

#include <algorithm>

namespace hearts {

namespace {
constexpr int kKingOfSpades = Spades * 13 + 11;
constexpr int kAceOfSpades = Spades * 13 + 12;

int suitCount(const std::vector<int> &hand, int suit)
{
	return int(std::count_if(hand.begin(), hand.end(), [suit](int c) { return suitOf(c) == suit; }));
}

int pickBy(const std::vector<int> &cards, std::mt19937 &rng, int (*score)(int))
{
	// Highest score wins; random tie-break so bots are not predictable.
	int best = cards.front(), bestScore = -1000;
	for (int c : cards) {
		const int s = score(c) * 4 + std::uniform_int_distribution<int>(0, 3)(rng);
		if (s > bestScore) { bestScore = s; best = c; }
	}
	return best;
}
}

std::vector<int> Bot::choosePass(const std::vector<int> &hand, std::mt19937 &rng)
{
	const int spades = suitCount(hand, Spades);
	std::vector<std::pair<int, int>> scored; // (score, card)
	for (int c : hand) {
		const int r = rankOf(c);
		int s = r * 2;
		if (c == kQueenOfSpades) s = 100;
		else if ((c == kAceOfSpades || c == kKingOfSpades) && spades < 5) s = 90 + r;
		else if (suitOf(c) == Spades && r < 10) s = r - 6;          // low spades protect
		else if (suitOf(c) == Hearts) s = 12 + r * 3;
		// Emptying a short suit lets us discard later.
		if ((suitOf(c) == Clubs || suitOf(c) == Diamonds) && suitCount(hand, suitOf(c)) <= 2) s += 14;
		if (c == kTwoOfClubs) s -= 30;
		s = s * 4 + std::uniform_int_distribution<int>(0, 3)(rng);
		scored.emplace_back(s, c);
	}
	std::sort(scored.begin(), scored.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
	std::vector<int> out;
	for (int i = 0; i < kPassCount && i < int(scored.size()); ++i) out.push_back(scored[i].second);
	return out;
}

int Bot::choosePlay(const Engine &e, int seat, std::mt19937 &rng)
{
	const std::vector<int> playable = e.playableCards(seat);
	if (playable.empty()) return -1;
	if (playable.size() == 1) return playable.front();
	const auto &trick = e.trick();
	const auto &hand = e.hand(seat);

	if (trick.empty()) {
		// Lead something low and harmless; keep hearts and high spades.
		const bool holdQueen = std::find(hand.begin(), hand.end(), kQueenOfSpades) != hand.end();
		auto withQueen = [](int c) {
			int s = -rankOf(c);
			if (suitOf(c) == Hearts) s -= 8;
			if (suitOf(c) == Spades) s -= 6; // do not draw spades out
			return s;
		};
		auto withoutQueen = [](int c) {
			int s = -rankOf(c);
			if (suitOf(c) == Hearts) s -= 8;
			if (c == kKingOfSpades || c == kAceOfSpades || c == kQueenOfSpades) s -= 30;
			return s;
		};
		return holdQueen ? pickBy(playable, rng, +withQueen) : pickBy(playable, rng, +withoutQueen);
	}

	const int led = suitOf(trick.front().second);
	int winRank = -1, points = 0;
	for (const auto &sc : trick) {
		if (suitOf(sc.second) == led) winRank = std::max(winRank, rankOf(sc.second));
		points += cardPoints(sc.second);
	}
	const bool last = trick.size() == size_t(kPlayers - 1);

	if (suitOf(playable.front()) == led) {
		// Following suit.
		std::vector<int> under, over;
		for (int c : playable) (rankOf(c) < winRank ? under : over).push_back(c);
		// Spades: dump the queen under a higher spade already played.
		if (led == Spades && winRank > rankOf(kQueenOfSpades)
		        && std::find(playable.begin(), playable.end(), kQueenOfSpades) != playable.end())
			return kQueenOfSpades;
		if (last && points == 0) {
			// Nothing to lose: get rid of the highest card (but not the queen).
			std::vector<int> safe;
			for (int c : playable) if (c != kQueenOfSpades) safe.push_back(c);
			if (!safe.empty()) return *std::max_element(safe.begin(), safe.end());
		}
		if (!under.empty()) return *std::max_element(under.begin(), under.end()); // duck as high as possible
		std::vector<int> safe;
		for (int c : over) if (c != kQueenOfSpades) safe.push_back(c);
		if (safe.empty()) safe = over;
		// Have to win it: with high cards if we are last, else as low as possible.
		return last ? *std::max_element(safe.begin(), safe.end()) : *std::min_element(safe.begin(), safe.end());
	}

	// Cannot follow: unload the worst cards.
	if (std::find(playable.begin(), playable.end(), kQueenOfSpades) != playable.end()) return kQueenOfSpades;
	return pickBy(playable, rng, +[](int c) {
		if (c == kAceOfSpades || c == kKingOfSpades) return 40 + rankOf(c);
		if (suitOf(c) == Hearts) return 20 + rankOf(c);
		return rankOf(c);
	});
}

} // namespace hearts
