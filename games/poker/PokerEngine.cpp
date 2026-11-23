/*******************************************************************************
 * games/poker/PokerEngine.cpp                                                 *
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

#include "PokerEngine.h"

#include <algorithm>

namespace poker {

/* ------------------------------------------------------------------------ */
/* Blinds and hand values                                                    */

int smallBlindForLevel(int level)
{
	static const int levels[] = { 10, 15, 20, 30, 40, 50, 75, 100, 150, 200, 300, 400, 500, 600, 800,
	                              1000, 1500, 2000, 3000, 4000, 5000, 7500, 10000 };
	const int n = int(sizeof(levels) / sizeof(levels[0]));
	return levels[std::min(std::max(level, 0), n - 1)];
}

int evaluate5(const int *cards)
{
	int count[13] = {0};
	bool flush = true;
	for (int i = 0; i < 5; ++i) {
		++count[rankOf(cards[i])];
		if (suitOf(cards[i]) != suitOf(cards[0])) flush = false;
	}
	// Groups ordered by size then rank, both descending.
	int order[5], n = 0;
	for (int size = 4; size >= 1; --size)
		for (int r = 12; r >= 0; --r)
			if (count[r] == size) order[n++] = r;

	int straightHigh = -1;
	if (n == 5) {
		if (order[0] - order[4] == 4) straightHigh = order[0];
		else if (order[0] == 12 && order[1] == 3) straightHigh = 3; // A-2-3-4-5
	}
	int category;
	if (straightHigh >= 0 && flush) category = 8;
	else if (count[order[0]] == 4) category = 7;
	else if (count[order[0]] == 3 && n == 2) category = 6;
	else if (flush) category = 5;
	else if (straightHigh >= 0) category = 4;
	else if (count[order[0]] == 3) category = 3;
	else if (count[order[0]] == 2 && n == 3) category = 2;
	else if (count[order[0]] == 2) category = 1;
	else category = 0;

	int value = category << 20;
	if (straightHigh >= 0 && (category == 8 || category == 4))
		return value | (straightHigh << 16);
	for (int i = 0; i < n; ++i) value |= order[i] << (16 - 4 * i);
	return value;
}

int evaluateBest(const std::vector<int> &cards)
{
	const int n = int(cards.size());
	if (n < 5) return -1;
	int best = -1, pick[5];
	for (int a = 0; a < n; ++a)
		for (int b = a + 1; b < n; ++b)
			for (int c = b + 1; c < n; ++c)
				for (int d = c + 1; d < n; ++d)
					for (int e = d + 1; e < n; ++e) {
						pick[0] = cards[a]; pick[1] = cards[b]; pick[2] = cards[c];
						pick[3] = cards[d]; pick[4] = cards[e];
						best = std::max(best, evaluate5(pick));
					}
	return best;
}

int handCategory(int value) { return value < 0 ? -1 : (value >> 20) & 0xf; }

std::string handName(int value)
{
	static const char *const names[9] = { "High Card", "Pair", "Two Pair", "Three of a Kind", "Straight",
	                                      "Flush", "Full House", "Four of a Kind", "Straight Flush" };
	const int c = handCategory(value);
	if (c < 0) return std::string();
	if (c == 8 && ((value >> 16) & 0xf) == 12) return "Royal Flush";
	return names[c];
}

/* ------------------------------------------------------------------------ */
/* Game flow                                                                 */

bool Engine::newGame(int players, uint32_t seed, int startChips)
{
	if (players < kMinPlayers || players > kMaxPlayers || startChips <= 0) return false;
	mRng.seed(seed);
	mPlayers = players;
	for (int s = 0; s < kMaxPlayers; ++s) {
		mSeats[s] = Seat();
		mSeats[s].chips = s < players ? startChips : 0;
		mSeats[s].out = s >= players;
	}
	mHand = 0;
	mLevel = 0;
	mWinner = -1;
	mOutCount = 0;
	mEvents.clear();
	mDealer = std::uniform_int_distribution<int>(0, players - 1)(mRng);
	startHand();
	return true;
}

bool Engine::nextHand()
{
	if (mPhase != HandOver) return false;
	mDealer = nextSeatWithChips(mDealer);
	startHand();
	return true;
}

int Engine::nextSeatWithChips(int from) const
{
	for (int i = 1; i <= mPlayers; ++i) {
		const int s = (from + i) % mPlayers;
		if (!mSeats[s].out) return s;
	}
	return from;
}

int Engine::activeCount() const
{
	int n = 0;
	for (int s = 0; s < mPlayers; ++s) if (!mSeats[s].out) ++n;
	return n;
}

int Engine::remaining() const
{
	int n = 0;
	for (int s = 0; s < mPlayers; ++s) if (mSeats[s].inHand && !mSeats[s].folded) ++n;
	return n;
}

int Engine::pot() const
{
	int p = 0;
	for (int s = 0; s < mPlayers; ++s) p += mSeats[s].contributed;
	return p;
}

void Engine::startHand()
{
	++mHand;
	const int level = (mHand - 1) / kHandsPerLevel;
	if (level != mLevel) {
		mLevel = level;
		mEvents.push_back({Event::BlindsUp, -1, smallBlind(), bigBlind(), -1});
	}
	if (mSeats[mDealer].out) mDealer = nextSeatWithChips(mDealer);

	for (int s = 0; s < mPlayers; ++s) {
		Seat &seat = mSeats[s];
		seat.inHand = !seat.out;
		seat.bet = seat.contributed = 0;
		seat.folded = seat.shows = seat.needsAction = false;
		seat.lastAction = -1;
		seat.lastAmount = 0;
		seat.hole.clear();
	}
	mDeck.resize(52);
	for (int i = 0; i < 52; ++i) mDeck[i] = i;
	std::shuffle(mDeck.begin(), mDeck.end(), mRng);
	for (int round = 0; round < 2; ++round)
		for (int i = 1; i <= mPlayers; ++i) {
			const int s = (mDealer + i) % mPlayers;
			if (!mSeats[s].inHand) continue;
			mSeats[s].hole.push_back(mDeck.back());
			mDeck.pop_back();
		}
	mBoard.clear();
	mPots.clear();
	mEvents.push_back({Event::HandStarted, mDealer, mHand, smallBlind(), -1});

	if (activeCount() == 2) {
		mSbSeat = mDealer;
		mBbSeat = nextSeatWithChips(mDealer);
	} else {
		mSbSeat = nextSeatWithChips(mDealer);
		mBbSeat = nextSeatWithChips(mSbSeat);
	}
	postBlind(mSbSeat, smallBlind());
	postBlind(mBbSeat, bigBlind());
	mCurrentBet = bigBlind();
	mLastRaise = bigBlind();
	for (int s = 0; s < mPlayers; ++s) mSeats[s].needsAction = canAct(s);
	mPhase = Preflop;
	mTurn = nextActor(mBbSeat);
	if (mTurn < 0) endStreet();
}

void Engine::putChips(int seat, int amount)
{
	Seat &s = mSeats[seat];
	amount = std::min(amount, s.chips);
	s.chips -= amount;
	s.bet += amount;
	s.contributed += amount;
}

void Engine::postBlind(int seat, int amount)
{
	putChips(seat, amount);
	mSeats[seat].lastAction = Event::PostBlind;
	mSeats[seat].lastAmount = mSeats[seat].bet;
	mEvents.push_back({Event::PostBlind, seat, mSeats[seat].bet, 0, -1});
}

int Engine::nextActor(int from) const
{
	int able = 0, lone = -1;
	for (int s = 0; s < mPlayers; ++s) if (canAct(s)) { ++able; lone = s; }
	// A single player left who can act and has nothing to call: no decision.
	if (able == 0 || (able == 1 && mSeats[lone].bet >= mCurrentBet)) return -1;
	for (int i = 1; i <= mPlayers; ++i) {
		const int s = (from + i) % mPlayers;
		if (canAct(s) && (mSeats[s].needsAction || mSeats[s].bet < mCurrentBet)) return s;
	}
	return -1;
}

int Engine::firstToActAfterDealer() const
{
	return nextActor(mDealer);
}

bool Engine::canCheck(int seat) const
{
	return betting() && seat == mTurn && mSeats[seat].bet >= mCurrentBet;
}

int Engine::toCall(int seat) const
{
	return std::min(std::max(0, mCurrentBet - mSeats[seat].bet), mSeats[seat].chips);
}

int Engine::minRaiseTo() const
{
	return mCurrentBet == 0 ? bigBlind() : mCurrentBet + mLastRaise;
}

int Engine::maxRaiseTo(int seat) const
{
	return mSeats[seat].bet + mSeats[seat].chips;
}

bool Engine::fold(int seat)
{
	if (!betting() || seat != mTurn) return false;
	mSeats[seat].folded = true;
	mSeats[seat].lastAction = Event::Fold;
	mEvents.push_back({Event::Fold, seat, 0, 0, -1});
	afterAction(seat);
	return true;
}

bool Engine::check(int seat)
{
	if (!canCheck(seat)) return false;
	mSeats[seat].lastAction = Event::Check;
	mEvents.push_back({Event::Check, seat, 0, 0, -1});
	afterAction(seat);
	return true;
}

bool Engine::call(int seat)
{
	if (!betting() || seat != mTurn || mSeats[seat].bet >= mCurrentBet) return false;
	const int amount = toCall(seat);
	putChips(seat, amount);
	Seat &s = mSeats[seat];
	s.lastAction = s.chips == 0 ? Event::AllIn : Event::Call;
	s.lastAmount = s.bet;
	mEvents.push_back({s.chips == 0 ? Event::AllIn : Event::Call, seat, s.chips == 0 ? s.bet : amount, 0, -1});
	afterAction(seat);
	return true;
}

bool Engine::raiseTo(int seat, int amount)
{
	if (!betting() || seat != mTurn) return false;
	Seat &s = mSeats[seat];
	const int max = s.bet + s.chips;
	if (amount <= mCurrentBet || amount > max) return false;
	if (amount < minRaiseTo() && amount != max) return false;   // only all-in may be short
	const int raise = amount - mCurrentBet;
	if (raise >= mLastRaise) mLastRaise = raise;                // a full raise sets the new minimum
	mCurrentBet = amount;
	putChips(seat, amount - s.bet);
	for (int o = 0; o < mPlayers; ++o)
		if (o != seat) mSeats[o].needsAction = canAct(o);
	s.lastAction = s.chips == 0 ? Event::AllIn : Event::Raise;
	s.lastAmount = s.bet;
	mEvents.push_back({s.chips == 0 ? Event::AllIn : Event::Raise, seat, s.bet, 0, -1});
	afterAction(seat);
	return true;
}

bool Engine::allIn(int seat)
{
	if (!betting() || seat != mTurn || mSeats[seat].chips == 0) return false;
	const int total = maxRaiseTo(seat);
	if (total > mCurrentBet) return raiseTo(seat, total);
	return call(seat);
}

void Engine::afterAction(int seat)
{
	mSeats[seat].needsAction = false;
	if (remaining() == 1) {
		for (int s = 0; s < mPlayers; ++s)
			if (mSeats[s].inHand && !mSeats[s].folded) { awardUncontested(s); return; }
	}
	const int next = nextActor(seat);
	if (next < 0) endStreet();
	else mTurn = next;
}

void Engine::endStreet()
{
	for (int s = 0; s < mPlayers; ++s) {
		mSeats[s].bet = 0;
		if (canAct(s)) { mSeats[s].lastAction = -1; mSeats[s].lastAmount = 0; }
	}
	mCurrentBet = 0;
	mLastRaise = bigBlind();
	if (mPhase == River) { showdown(); return; }
	int able = 0;
	for (int s = 0; s < mPlayers; ++s) if (canAct(s)) ++able;
	if (able <= 1) { runOutAndShowdown(); return; }
	dealStreet();
	for (int s = 0; s < mPlayers; ++s) mSeats[s].needsAction = canAct(s);
	mTurn = firstToActAfterDealer();
	if (mTurn < 0) endStreet();
}

void Engine::dealStreet()
{
	auto draw = [this]() { const int c = mDeck.back(); mDeck.pop_back(); mBoard.push_back(c); return c; };
	if (mPhase == Preflop) {
		const int a = draw(), b = draw(), c = draw();
		mEvents.push_back({Event::Flop, -1, a, b, c});
		mPhase = Flop;
	} else if (mPhase == Flop) {
		mEvents.push_back({Event::Turn, -1, 0, 0, draw()});
		mPhase = Turn;
	} else if (mPhase == Turn) {
		mEvents.push_back({Event::River, -1, 0, 0, draw()});
		mPhase = River;
	}
}

void Engine::runOutAndShowdown()
{
	// Everybody is all-in: show the cards first, then deal the rest.
	for (int s = 0; s < mPlayers; ++s)
		if (mSeats[s].inHand && !mSeats[s].folded && !mSeats[s].shows) {
			mSeats[s].shows = true;
			mEvents.push_back({Event::Showdown, s, mSeats[s].hole[0], mSeats[s].hole[1], -1});
		}
	while (mPhase != River) dealStreet();
	showdown();
}

int Engine::handValue(int seat) const
{
	std::vector<int> cards = mSeats[seat].hole;
	cards.insert(cards.end(), mBoard.begin(), mBoard.end());
	return evaluateBest(cards);
}

void Engine::showdown()
{
	for (int s = 0; s < mPlayers; ++s)
		if (mSeats[s].inHand && !mSeats[s].folded && !mSeats[s].shows) {
			mSeats[s].shows = true;
			mEvents.push_back({Event::Showdown, s, mSeats[s].hole[0], mSeats[s].hole[1], handValue(s)});
		}

	// Build the main pot and side pots from what everybody put in.
	int c[kMaxPlayers];
	for (int s = 0; s < mPlayers; ++s) c[s] = mSeats[s].contributed;
	mPots.clear();
	for (;;) {
		int level = -1;
		for (int s = 0; s < mPlayers; ++s)
			if (mSeats[s].inHand && !mSeats[s].folded && c[s] > 0 && (level < 0 || c[s] < level)) level = c[s];
		if (level < 0) break;
		Pot pot;
		for (int s = 0; s < mPlayers; ++s) {
			if (mSeats[s].inHand && !mSeats[s].folded && c[s] >= level) pot.eligible.push_back(s);
			const int take = std::min(c[s], level);
			pot.amount += take;
			c[s] -= take;
		}
		mPots.push_back(pot);
	}
	int leftover = 0;   // folded chips above the last all-in level
	for (int s = 0; s < mPlayers; ++s) leftover += c[s];
	if (!mPots.empty()) mPots.back().amount += leftover;

	for (int i = 0; i < int(mPots.size()); ++i) {
		Pot &pot = mPots[i];
		int best = -1;
		for (int s : pot.eligible) best = std::max(best, handValue(s));
		// Winners in seat order starting left of the dealer (odd chips go to the first).
		for (int k = 1; k <= mPlayers; ++k) {
			const int s = (mDealer + k) % mPlayers;
			if (std::find(pot.eligible.begin(), pot.eligible.end(), s) != pot.eligible.end() && handValue(s) == best)
				pot.winners.push_back(s);
		}
		const int share = pot.amount / int(pot.winners.size());
		int odd = pot.amount - share * int(pot.winners.size());
		for (int s : pot.winners) {
			const int win = share + (odd-- > 0 ? 1 : 0);
			mSeats[s].chips += win;
			mEvents.push_back({Event::WinPot, s, win, i, best});
		}
	}
	finishHand();
}

void Engine::awardUncontested(int winner)
{
	Pot pot;
	pot.amount = this->pot();
	pot.eligible.push_back(winner);
	pot.winners.push_back(winner);
	mPots.assign(1, pot);
	mSeats[winner].chips += pot.amount;
	mEvents.push_back({Event::WinPot, winner, pot.amount, 0, -1});
	finishHand();
}

void Engine::finishHand()
{
	// The pot has been paid out (pots() keeps the details for display).
	for (int s = 0; s < mPlayers; ++s) mSeats[s].bet = mSeats[s].contributed = 0;
	mCurrentBet = 0;
	mTurn = -1;
	std::vector<int> busted;
	for (int s = 0; s < mPlayers; ++s)
		if (mSeats[s].inHand && mSeats[s].chips == 0 && !mSeats[s].out) busted.push_back(s);
	for (int s : busted) mSeats[s].out = true;
	const int left = activeCount();
	for (int s : busted) {
		mSeats[s].place = left + 1;
		mEvents.push_back({Event::Eliminated, s, left + 1, 0, -1});
	}
	if (left <= 1) {
		for (int s = 0; s < mPlayers; ++s)
			if (!mSeats[s].out) { mWinner = s; mSeats[s].place = 1; }
		mPhase = GameOver;
		mEvents.push_back({Event::GameWon, mWinner, 0, 0, -1});
		return;
	}
	mPhase = HandOver;
}

std::vector<Event> Engine::takeEvents()
{
	std::vector<Event> out;
	out.swap(mEvents);
	return out;
}

} // namespace poker
