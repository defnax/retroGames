/*******************************************************************************
 * games/tilerummy/TileBot.h                                                   *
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

// Computer player for Tile Rummy.
//
// Before its initial meld it looks for the sets of its rack that play the
// most tiles while reaching 30 points. Afterwards, each turn it
//   1. builds new sets from its rack,
//   2. adds tiles to the sets on the table,
//   3. takes spare tiles from the table (ends of long runs, the 4th tile of a
//      group, the middle of very long runs) to complete sets with its tiles,
//   4. wins jokers back by replacing them and reuses them at once,
// and draws when nothing fits. Every plan is checked by the engine before it
// is played.

#pragma once

#include "TileEngine.h"

#include <random>

namespace tilerummy {

struct BotMove
{
	bool play = false;          // false: draw a tile
	std::vector<int> cells;     // the table after the move
};

class Bot
{
public:
	static BotMove decide(const Engine &engine, int seat, std::mt19937 &rng);
};

} // namespace tilerummy
