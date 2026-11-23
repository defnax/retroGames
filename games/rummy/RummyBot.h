/*******************************************************************************
 * games/rummy/RummyBot.h                                                      *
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

// Computer player for Rummy. Plain C++, runs on the host only. Each call
// returns one step so the host can show the bot's moves one after another.

#pragma once

#include "RummyEngine.h"

namespace rummy {

struct BotStep
{
	enum Action { None, DrawStock, DrawDiscard, Meld, LayOff, Discard };
	Action action = None;
	std::vector<int> cards;  // Meld
	int card = -1;           // LayOff, Discard
	int meld = -1;           // LayOff
};

class Bot
{
public:
	static BotStep next(const Engine &engine, int seat, std::mt19937 &rng);
	// The best meld that can be made from these cards (largest points), if any.
	static bool bestMeld(const std::vector<int> &hand, std::vector<int> &meld);
};

} // namespace rummy
