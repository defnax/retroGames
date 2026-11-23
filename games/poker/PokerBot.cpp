/*******************************************************************************
 * games/poker/PokerBot.cpp                                                    *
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

#include "PokerBot.h"

#include <algorithm>

namespace poker {

double Bot::equity(const Engine &e, int seat, int simulations, std::mt19937 &rng)
{
	int opponents = 0;
	for (int s = 0; s < e.players(); ++s)
		if (s != seat && e.inHand(s) && !e.folded(s)) ++opponents;
	if (opponents == 0) return 1.0;

	bool used[52] = {false};
	for (int c : e.hole(seat)) used[c] = true;
	for (int c : e.board()) used[c] = true;
	std::vector<int> unknown;
	for (int c = 0; c < 52; ++c) if (!used[c]) unknown.push_back(c);

	const int boardMissing = 5 - int(e.board().size());
	double score = 0;
	std::vector<int> mine, theirs, board;
	for (int sim = 0; sim < simulations; ++sim) {
		// Partial shuffle: only as many cards as needed.
		const int need = boardMissing + 2 * opponents;
		for (int i = 0; i < need; ++i) {
			const int j = std::uniform_int_distribution<int>(i, int(unknown.size()) - 1)(rng);
			std::swap(unknown[i], unknown[j]);
		}
		board = e.board();
		for (int i = 0; i < boardMissing; ++i) board.push_back(unknown[i]);
		mine = e.hole(seat);
		mine.insert(mine.end(), board.begin(), board.end());
		const int myValue = evaluateBest(mine);
		int better = 0, equal = 0;
		for (int o = 0; o < opponents; ++o) {
			theirs.assign({ unknown[boardMissing + 2 * o], unknown[boardMissing + 2 * o + 1] });
			theirs.insert(theirs.end(), board.begin(), board.end());
			const int v = evaluateBest(theirs);
			if (v > myValue) { ++better; break; }
			if (v == myValue) ++equal;
		}
		if (better == 0) score += 1.0 / (1 + equal);
	}
	return score / simulations;
}

BotAction Bot::decide(const Engine &e, int seat, std::mt19937 &rng, int simulations)
{
	BotAction a;
	const double noise = std::uniform_real_distribution<double>(-0.06, 0.06)(rng);
	const double roll = std::uniform_real_distribution<double>(0.0, 1.0)(rng);
	const double eq = equity(e, seat, simulations, rng) + noise;
	const int pot = e.pot();
	const int call = e.toCall(seat);
	const int stack = e.chips(seat);
	const int minRaise = e.minRaiseTo();
	const int maxRaise = e.maxRaiseTo(seat);
	int opponents = 0;
	for (int s = 0; s < e.players(); ++s) if (s != seat && e.inHand(s) && !e.folded(s)) ++opponents;
	// Equity needed to be "strong" shrinks with more opponents.
	const double strong = opponents >= 3 ? 0.45 : (opponents == 2 ? 0.58 : 0.72);

	auto raiseTo = [&](int target) {
		target = std::max(target, minRaise);
		if (target >= maxRaise || minRaise > maxRaise) { a.type = BotAction::AllIn; return; }
		a.type = BotAction::Raise;
		a.amount = target;
	};

	if (call == 0) {
		if (eq > strong && roll < 0.8) raiseTo(e.currentBet() + std::max(e.bigBlind(), int(pot * (0.5 + roll * 0.5))));
		else if (eq > strong * 0.75 && roll < 0.25) raiseTo(e.currentBet() + std::max(e.bigBlind(), pot / 3));
		else if (roll < 0.04) raiseTo(e.currentBet() + std::max(e.bigBlind(), pot / 2));   // occasional bluff
		else a.type = BotAction::Check;
		return a;
	}

	const double potOdds = double(call) / double(pot + call);
	if (eq > strong + 0.12 && roll < 0.7) {
		if (stack <= pot || roll < 0.08) a.type = BotAction::AllIn;
		else raiseTo(e.currentBet() + std::max(e.bigBlind(), pot));
	} else if (eq > potOdds + 0.05) {
		if (eq > strong && roll < 0.3) raiseTo(e.currentBet() * 2 + e.bigBlind());
		else a.type = call >= stack ? BotAction::AllIn : BotAction::Call;
	} else if (call <= e.bigBlind() && eq > 0.18) {
		a.type = BotAction::Call;   // cheap: have a look
	} else {
		a.type = BotAction::Fold;
	}
	return a;
}

} // namespace poker
