/*******************************************************************************
 * games/hearts/HeartsBot.h                                                    *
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

// Computer player for Hearts: avoids points, dumps the queen of spades and
// high hearts on others. Plain C++, runs on the host only.

#pragma once

#include "HeartsEngine.h"

namespace hearts {

class Bot
{
public:
	// The 3 cards to pass from this hand.
	static std::vector<int> choosePass(const std::vector<int> &hand, std::mt19937 &rng);
	// The card to play (always a playable one).
	static int choosePlay(const Engine &engine, int seat, std::mt19937 &rng);
};

} // namespace hearts
