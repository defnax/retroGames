/*******************************************************************************
 * games/poker/PokerBot.h                                                      *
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

// Computer player for Hold'em. Estimates its chance to win by dealing the
// unknown cards at random many times (Monte Carlo), then compares it with
// the pot odds, with a little randomness so it can be bluffed and bluffs.

#pragma once

#include "PokerEngine.h"

namespace poker {

struct BotAction
{
	enum Type { Fold, Check, Call, Raise, AllIn };
	Type type = Fold;
	int amount = 0;  // Raise: total bet
};

class Bot
{
public:
	// Win probability of seat's hand against the players still in it.
	static double equity(const Engine &engine, int seat, int simulations, std::mt19937 &rng);
	static BotAction decide(const Engine &engine, int seat, std::mt19937 &rng, int simulations = 300);
};

} // namespace poker
