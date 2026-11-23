/*******************************************************************************
 * games/onecard/OneCardEngine.cpp                                             *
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

#include "OneCardEngine.h"

#include <algorithm>

namespace onecard {

namespace {
// Layout of the ids: 25 cards per colour, then 4 Wild, then 4 Wild Draw Four.
//   colour block offset 0      : the single 0
//   offset 1..18               : 1..9 twice (1,1,2,2,...)
//   offset 19..20 Skip, 21..22 Reverse, 23..24 Draw Two
constexpr int kPerColor = 25;
constexpr int kFirstWild = 4 * kPerColor;    // 100
constexpr int kFirstWildFour = kFirstWild + 4; // 104
const std::vector<int> kEmptyHand;
}

int Card::points() const
{
	switch (kind) {
	case Number: return number;
	case Skip: case Reverse: case DrawTwo: return 20;
	case Wild: case WildDrawFour: return 50;
	}
	return 0;
}

Card cardFromId(int id)
{
	Card c;
	if (id < 0 || id >= kDeckSize) return c;
	c.id = id;
	if (id >= kFirstWildFour) { c.kind = WildDrawFour; return c; }
	if (id >= kFirstWild) { c.kind = Wild; return c; }
	c.color = static_cast<Color>(id / kPerColor);
	const int off = id % kPerColor;
	if (off == 0) { c.kind = Number; c.number = 0; }
	else if (off <= 18) { c.kind = Number; c.number = (off + 1) / 2; }
	else if (off <= 20) c.kind = Skip;
	else if (off <= 22) c.kind = Reverse;
	else c.kind = DrawTwo;
	return c;
}

bool isValidColor(int color) { return color >= Red && color <= Blue; }

/* ------------------------------------------------------------------------ */

bool Engine::newMatch(int players, uint32_t seed)
{
	if (players < kMinPlayers || players > kMaxPlayers) return false;
	mRng.seed(seed);
	mPlayers = players;
	mSeats.assign(players, Seat());
	mEvents.clear();
	mRound = 0;
	mDealer = std::uniform_int_distribution<int>(0, players - 1)(mRng);
	dealRound();
	return true;
}

bool Engine::nextRound()
{
	if (mPhase != RoundOver) return false;
	mDealer = nextSeat(mDealer, 1);
	dealRound();
	return true;
}

void Engine::dealRound()
{
	mDrawPile.clear();
	mDiscard.clear();
	for (int i = 0; i < kDeckSize; ++i) mDrawPile.push_back(i);
	std::shuffle(mDrawPile.begin(), mDrawPile.end(), mRng);

	for (Seat &s : mSeats) { s.hand.clear(); s.oneCalled = false; }
	for (int r = 0; r < kHandSize; ++r)
		for (Seat &s : mSeats) { s.hand.push_back(mDrawPile.back()); mDrawPile.pop_back(); }

	// Turn up cards until a number card shows; action cards go back under the pile.
	for (;;) {
		const int id = mDrawPile.back();
		mDrawPile.pop_back();
		if (cardFromId(id).kind == Number) { mDiscard.push_back(id); break; }
		mDrawPile.insert(mDrawPile.begin(), id);
	}

	mColor = cardFromId(mDiscard.back()).color;
	mDirection = 1;
	mVulnerable = -1;
	mDrawnCard = -1;
	mRoundWinner = -1;
	mRoundPoints = 0;
	++mRound;
	mPhase = Playing;
	mTurn = nextSeat(mDealer, 1);
	mEvents.push_back({Event::RoundStarted, mTurn, mDiscard.back(), mRound, mColor});
}

int Engine::nextSeat(int from, int steps) const
{
	if (mPlayers <= 0) return 0;
	int s = from + steps * mDirection;
	s %= mPlayers;
	if (s < 0) s += mPlayers;
	return s;
}

void Engine::advance(int steps)
{
	mDrawnCard = -1;
	mTurn = nextSeat(mTurn, steps);
}

const std::vector<int> &Engine::hand(int seat) const
{
	if (seat < 0 || seat >= mPlayers) return kEmptyHand;
	return mSeats[seat].hand;
}

bool Engine::oneCalled(int seat) const
{
	return seat >= 0 && seat < mPlayers && mSeats[seat].oneCalled;
}

int Engine::score(int seat) const
{
	return (seat >= 0 && seat < mPlayers) ? mSeats[seat].score : 0;
}

std::vector<Event> Engine::takeEvents()
{
	std::vector<Event> out;
	out.swap(mEvents);
	return out;
}

int Engine::drawOne()
{
	if (mDrawPile.empty() && mDiscard.size() > 1) {
		const int top = mDiscard.back();
		mDiscard.pop_back();
		mDrawPile.swap(mDiscard);
		mDiscard.push_back(top);
		std::shuffle(mDrawPile.begin(), mDrawPile.end(), mRng);
		mEvents.push_back({Event::Reshuffled, -1, -1, static_cast<int>(mDrawPile.size()), mColor});
	}
	if (mDrawPile.empty()) return -1;
	const int id = mDrawPile.back();
	mDrawPile.pop_back();
	return id;
}

int Engine::giveCards(int seat, int count)
{
	int given = 0;
	for (int i = 0; i < count; ++i) {
		const int id = drawOne();
		if (id < 0) break;
		mSeats[seat].hand.push_back(id);
		++given;
	}
	if (mSeats[seat].hand.size() > 1) mSeats[seat].oneCalled = false;
	return given;
}

bool Engine::removeFromHand(int seat, int cardId)
{
	auto &h = mSeats[seat].hand;
	auto it = std::find(h.begin(), h.end(), cardId);
	if (it == h.end()) return false;
	h.erase(it);
	return true;
}

void Engine::closeCatchWindow(int actingSeat)
{
	// Once another player acts, a forgotten ONE can no longer be punished.
	if (mVulnerable >= 0 && mVulnerable != actingSeat) mVulnerable = -1;
}

bool Engine::isPlayable(int seat, int cardId) const
{
	if (mPhase != Playing || seat != mTurn) return false;
	const auto &h = hand(seat);
	if (std::find(h.begin(), h.end(), cardId) == h.end()) return false;
	if (mDrawnCard >= 0 && cardId != mDrawnCard) return false;

	const Card c = cardFromId(cardId);
	if (c.kind == Wild) return true;
	if (c.kind == WildDrawFour) {
		for (int other : h) {
			if (other == cardId) continue;
			const Card o = cardFromId(other);
			if (!o.isWild() && o.color == mColor) return false;
		}
		return true;
	}
	if (c.color == mColor) return true;
	const Card top = cardFromId(topCard());
	if (c.kind != top.kind) return false;
	return c.kind != Number || c.number == top.number;
}

std::vector<int> Engine::playableCards(int seat) const
{
	std::vector<int> out;
	for (int id : hand(seat))
		if (isPlayable(seat, id)) out.push_back(id);
	return out;
}

bool Engine::play(int seat, int cardId, Color chosen)
{
	if (!isPlayable(seat, cardId)) return false;
	const Card c = cardFromId(cardId);
	if (c.isWild() && !isValidColor(chosen)) return false;

	closeCatchWindow(seat);
	removeFromHand(seat, cardId);
	mDiscard.push_back(cardId);
	mColor = c.isWild() ? chosen : c.color;
	mEvents.push_back({Event::Played, seat, cardId, 0, mColor});

	Seat &me = mSeats[seat];
	if (me.hand.size() == 1 && !me.oneCalled) mVulnerable = seat;
	if (me.hand.size() != 1) me.oneCalled = false;

	int steps = 1;
	const int victim = nextSeat(seat, 1);
	switch (c.kind) {
	case Number:
	case Wild:
		break;
	case Skip:
		mEvents.push_back({Event::Skipped, victim, -1, 0, mColor});
		steps = 2;
		break;
	case Reverse:
		if (mPlayers == 2) {
			mEvents.push_back({Event::Skipped, victim, -1, 0, mColor});
			steps = 2;
		} else {
			mDirection = -mDirection;
			mEvents.push_back({Event::Reversed, seat, -1, mDirection, mColor});
		}
		break;
	case DrawTwo:
	case WildDrawFour: {
		const int n = giveCards(victim, c.kind == DrawTwo ? 2 : 4);
		mEvents.push_back({Event::Penalty, victim, cardId, n, mColor});
		mEvents.push_back({Event::Skipped, victim, -1, 0, mColor});
		steps = 2;
		break;
	}
	}

	if (me.hand.empty()) {
		endRound(seat);
		return true;
	}
	advance(steps);
	return true;
}

bool Engine::draw(int seat)
{
	if (mPhase != Playing || seat != mTurn || mDrawnCard >= 0) return false;
	closeCatchWindow(seat);
	const int id = drawOne();
	if (id < 0) {
		// Nothing left to draw at all: the turn simply passes.
		mEvents.push_back({Event::Drew, seat, -1, 0, mColor});
		advance(1);
		return true;
	}
	mSeats[seat].hand.push_back(id);
	if (mSeats[seat].hand.size() > 1) mSeats[seat].oneCalled = false;
	mEvents.push_back({Event::Drew, seat, id, 1, mColor});
	mDrawnCard = id;
	if (!isPlayable(seat, id)) {
		mEvents.push_back({Event::Passed, seat, -1, 0, mColor});
		advance(1);
	}
	return true;
}

bool Engine::pass(int seat)
{
	if (mPhase != Playing || seat != mTurn || mDrawnCard < 0) return false;
	mEvents.push_back({Event::Passed, seat, -1, 0, mColor});
	advance(1);
	return true;
}

bool Engine::canCallOne(int seat) const
{
	if (mPhase != Playing || seat < 0 || seat >= mPlayers) return false;
	const Seat &s = mSeats[seat];
	if (s.oneCalled) return false;
	if (s.hand.size() == 1) return true;                     // forgot it, still in time
	return s.hand.size() == 2 && seat == mTurn && !playableCards(seat).empty();
}

bool Engine::callOne(int seat)
{
	if (!canCallOne(seat)) return false;
	mSeats[seat].oneCalled = true;
	if (mVulnerable == seat) mVulnerable = -1;
	mEvents.push_back({Event::CalledOne, seat, -1, 0, mColor});
	return true;
}

bool Engine::catchPlayer(int catcher, int target)
{
	if (mPhase != Playing || target != mVulnerable || catcher == target
	        || catcher < 0 || catcher >= mPlayers) return false;
	mVulnerable = -1;
	const int n = giveCards(target, 2);
	mEvents.push_back({Event::Caught, target, -1, catcher, mColor});
	mEvents.push_back({Event::Penalty, target, -1, n, mColor});
	return true;
}

void Engine::endRound(int winner)
{
	int points = 0;
	for (int s = 0; s < mPlayers; ++s)
		for (int id : mSeats[s].hand) points += cardFromId(id).points();
	mSeats[winner].score += points;
	mRoundWinner = winner;
	mRoundPoints = points;
	mVulnerable = -1;
	mDrawnCard = -1;
	mEvents.push_back({Event::RoundWon, winner, -1, points, mColor});
	if (mSeats[winner].score >= kTargetScore) {
		mPhase = MatchOver;
		mEvents.push_back({Event::MatchWon, winner, -1, mSeats[winner].score, mColor});
	} else {
		mPhase = RoundOver;
	}
}

} // namespace onecard
