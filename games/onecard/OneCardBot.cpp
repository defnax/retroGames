/*******************************************************************************
 * games/onecard/OneCardBot.cpp                                                *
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

#include "OneCardBot.h"

namespace onecard {

namespace {
bool chance(std::mt19937 &rng, int percent)
{
	return std::uniform_int_distribution<int>(0, 99)(rng) < percent;
}
}

Color Bot::favouriteColor(const std::vector<int> &hand, int excludeCard, std::mt19937 &rng)
{
	int count[4] = {0, 0, 0, 0};
	for (int id : hand) {
		if (id == excludeCard) continue;
		const Card c = cardFromId(id);
		if (!c.isWild()) count[c.color] += 1 + (c.kind != Number ? 1 : 0);
	}
	int best = std::uniform_int_distribution<int>(0, 3)(rng);
	for (int i = 0; i < 4; ++i)
		if (count[i] > count[best]) best = i;
	return static_cast<Color>(best);
}

BotMove Bot::decide(const Engine &engine, int seat, std::mt19937 &rng) const
{
	BotMove move;
	if (engine.phase() != Engine::Playing || engine.turn() != seat) return move;

	const std::vector<int> playable = engine.playableCards(seat);
	if (playable.empty()) {
		move.action = engine.drawnCard() >= 0 ? BotMove::Pass : BotMove::Draw;
		return move;
	}

	const std::vector<int> &hand = engine.hand(seat);
	int colorCount[4] = {0, 0, 0, 0};
	for (int id : hand) {
		const Card c = cardFromId(id);
		if (!c.isWild()) ++colorCount[c.color];
	}
	const int nextSize = engine.handSize(engine.nextSeat(seat, 1));
	const bool threat = nextSize <= 2 && chance(rng, mSkill);
	const bool almostOut = hand.size() <= 3;

	int bestScore = -1000000;
	int bestCard = playable.front();
	for (int id : playable) {
		const Card c = cardFromId(id);
		int score = std::uniform_int_distribution<int>(0, 3)(rng);
		switch (c.kind) {
		case Number:
			score += 10 + c.number;              // get rid of points
			break;
		case Skip:
		case Reverse:
			score += threat ? 45 : 22;
			break;
		case DrawTwo:
			score += threat ? 60 : 24;
			break;
		case Wild:
			score += (threat || almostOut) ? 30 : 2;   // keep wilds for later
			break;
		case WildDrawFour:
			score += threat ? 70 : (almostOut ? 28 : 0);
			break;
		}
		// Staying in the colour we hold the most keeps options open.
		if (!c.isWild()) score += 3 * colorCount[c.color];
		if (score > bestScore) { bestScore = score; bestCard = id; }
	}

	move.action = BotMove::Play;
	move.card = bestCard;
	if (cardFromId(bestCard).isWild())
		move.color = favouriteColor(hand, bestCard, rng);
	move.callOne = hand.size() == 2 && chance(rng, mSkill + 10);
	return move;
}

bool Bot::wantsToCatch(std::mt19937 &rng) const
{
	return chance(rng, mSkill);
}

} // namespace onecard
