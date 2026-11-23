/*******************************************************************************
 * games/onecard/OneCardBot.h                                                  *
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

// Computer player for One Card. Plain C++, runs on the host only.

#pragma once

#include "OneCardEngine.h"

namespace onecard {

struct BotMove
{
	enum Action { None, Play, Draw, Pass };
	Action action = None;
	int card = -1;
	Color color = NoColor;
	bool callOne = false; // call ONE before playing
};

class Bot
{
public:
	// skill 0..100: chance in percent to remember calling ONE and to catch
	// others; also how much it thinks about the next player.
	explicit Bot(int skill = 80) : mSkill(skill) {}

	BotMove decide(const Engine &engine, int seat, std::mt19937 &rng) const;
	bool wantsToCatch(std::mt19937 &rng) const;
	// Colour the bot would name for a wild card, given its hand without that card.
	static Color favouriteColor(const std::vector<int> &hand, int excludeCard, std::mt19937 &rng);

private:
	int mSkill;
};

} // namespace onecard
