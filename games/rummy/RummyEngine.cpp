/*******************************************************************************
 * games/rummy/RummyEngine.cpp                                                 *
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

#include "RummyEngine.h"

#include <algorithm>

namespace rummy {

namespace {
const std::vector<int> kNone;

// Run value of a card, ace low (1) or high (14).
int runValue(int card, bool aceHigh)
{
	const int r = rankOf(card);
	if (r == 12) return aceHigh ? 14 : 1;
	return r + 2;
}

bool consecutive(std::vector<int> &cards, bool aceHigh)
{
	std::sort(cards.begin(), cards.end(), [aceHigh](int a, int b) { return runValue(a, aceHigh) < runValue(b, aceHigh); });
	for (size_t i = 1; i < cards.size(); ++i)
		if (runValue(cards[i], aceHigh) != runValue(cards[i - 1], aceHigh) + 1) return false;
	return true;
}
}

int cardPoints(int card)
{
	const int r = rankOf(card);
	if (r == 12) return 1;       // ace
	if (r >= 9) return 10;       // J, Q, K
	return r + 2;
}

int handSize(int players) { return players == 2 ? 10 : 7; }

bool makeMeld(const std::vector<int> &cards, Meld *out)
{
	if (cards.size() < 3) return false;
	std::vector<int> c = cards;
	for (size_t i = 0; i < c.size(); ++i) {
		if (!validCard(c[i])) return false;
		for (size_t j = 0; j < i; ++j) if (c[j] == c[i]) return false;
	}
	const bool sameRank = std::all_of(c.begin(), c.end(), [&c](int x) { return rankOf(x) == rankOf(c[0]); });
	if (sameRank) {
		if (c.size() > 4) return false;
		std::sort(c.begin(), c.end(), [](int a, int b) { return suitOf(a) < suitOf(b); });
		if (out) { out->cards = c; out->run = false; }
		return true;
	}
	const bool sameSuit = std::all_of(c.begin(), c.end(), [&c](int x) { return suitOf(x) == suitOf(c[0]); });
	if (!sameSuit) return false;
	if (consecutive(c, false) || consecutive(c, true)) {
		if (out) { out->cards = c; out->run = true; }
		return true;
	}
	return false;
}

/* ------------------------------------------------------------------------ */

bool Engine::newGame(int players, uint32_t seed)
{
	if (players < kMinPlayers || players > kMaxPlayers) return false;
	mRng.seed(seed);
	mPlayers = players;
	for (Seat &s : mSeats) s = Seat();
	mRound = 0;
	mWinner = -1;
	mEvents.clear();
	mDealer = std::uniform_int_distribution<int>(0, players - 1)(mRng);
	deal();
	return true;
}

bool Engine::nextRound()
{
	if (mPhase != RoundOver) return false;
	mDealer = nextSeat(mDealer);
	deal();
	return true;
}

void Engine::deal()
{
	std::vector<int> deck(kDeckSize);
	for (int i = 0; i < kDeckSize; ++i) deck[i] = i;
	std::shuffle(deck.begin(), deck.end(), mRng);
	const int n = handSize(mPlayers);
	for (int s = 0; s < kMaxPlayers; ++s) {
		mSeats[s].hand.clear();
		mSeats[s].hasMelded = false;
		mSeats[s].lastRound = 0;
	}
	for (int r = 0; r < n; ++r)
		for (int s = 0; s < mPlayers; ++s) { mSeats[s].hand.push_back(deck.back()); deck.pop_back(); }
	mDiscard.assign(1, deck.back());
	deck.pop_back();
	mStock = deck;
	mMelds.clear();
	mTakenFromDiscard = -1;
	mMeldedThisTurn = false;
	mReshuffles = 0;
	mRoundWinner = -1;
	mRummy = false;
	++mRound;
	mTurn = nextSeat(mDealer);
	mPhase = Drawing;
	mEvents.push_back({Event::RoundStarted, mTurn, -1, mRound});
}

bool Engine::inHand(int seat, int card) const
{
	const auto &h = mSeats[seat].hand;
	return std::find(h.begin(), h.end(), card) != h.end();
}

bool Engine::removeCards(int seat, const std::vector<int> &cards)
{
	auto &h = mSeats[seat].hand;
	for (int c : cards) {
		auto it = std::find(h.begin(), h.end(), c);
		if (it == h.end()) return false;
		h.erase(it);
	}
	return true;
}

bool Engine::drawStock(int seat)
{
	if (mPhase != Drawing || seat != mTurn) return false;
	if (mStock.empty() && mDiscard.size() > 1 && mReshuffles < kMaxReshuffles) {
		++mReshuffles;
		const int top = mDiscard.back();
		mDiscard.pop_back();
		mStock.swap(mDiscard);
		mDiscard.assign(1, top);
		std::shuffle(mStock.begin(), mStock.end(), mRng);
		mEvents.push_back({Event::Reshuffled, -1, -1, int(mStock.size())});
	}
	if (mStock.empty()) {
		mEvents.push_back({Event::Blocked, -1, -1, 0});
		finishRound(-1);
		return true;
	}
	mSeats[seat].hand.push_back(mStock.back());
	mStock.pop_back();
	mEvents.push_back({Event::DrewStock, seat, -1, 0});
	mPhase = Playing;
	return true;
}

bool Engine::canDrawDiscard(int seat) const
{
	return mPhase == Drawing && seat == mTurn && !mDiscard.empty();
}

bool Engine::drawDiscard(int seat)
{
	if (!canDrawDiscard(seat)) return false;
	const int card = mDiscard.back();
	mDiscard.pop_back();
	mSeats[seat].hand.push_back(card);
	mTakenFromDiscard = card;
	mEvents.push_back({Event::DrewDiscard, seat, card, 0});
	mPhase = Playing;
	return true;
}

bool Engine::canMeld(int seat, const std::vector<int> &cards) const
{
	if (mPhase != Playing || seat != mTurn) return false;
	for (int c : cards) if (!validCard(c) || !inHand(seat, c)) return false;
	return makeMeld(cards, nullptr);
}

bool Engine::meld(int seat, const std::vector<int> &cards)
{
	Meld m;
	if (!canMeld(seat, cards) || !makeMeld(cards, &m)) return false;
	removeCards(seat, cards);
	m.owner = seat;
	mMelds.push_back(m);
	mMeldedThisTurn = true;
	mEvents.push_back({Event::Melded, seat, -1, int(mMelds.size()) - 1});
	if (mSeats[seat].hand.empty()) goOut(seat);
	return true;
}

bool Engine::fits(int card, int meldIndex) const
{
	if (meldIndex < 0 || meldIndex >= int(mMelds.size()) || !validCard(card)) return false;
	const Meld &m = mMelds[meldIndex];
	std::vector<int> c = m.cards;
	c.push_back(card);
	Meld out;
	return makeMeld(c, &out) && out.run == m.run;
}

bool Engine::canLayOff(int seat, int card, int meldIndex) const
{
	return mPhase == Playing && seat == mTurn && validCard(card) && inHand(seat, card) && fits(card, meldIndex);
}

bool Engine::layOff(int seat, int card, int meldIndex)
{
	if (!canLayOff(seat, card, meldIndex)) return false;
	Meld &m = mMelds[meldIndex];
	std::vector<int> c = m.cards;
	c.push_back(card);
	Meld out;
	makeMeld(c, &out);
	m.cards = out.cards;
	removeCards(seat, {card});
	mMeldedThisTurn = true;
	mEvents.push_back({Event::LaidOff, seat, card, meldIndex});
	if (mSeats[seat].hand.empty()) goOut(seat);
	return true;
}

bool Engine::canDiscard(int seat, int card) const
{
	if (mPhase != Playing || seat != mTurn || !validCard(card) || !inHand(seat, card)) return false;
	// The card just taken from the pile cannot go straight back (unless it is the last one).
	return card != mTakenFromDiscard || mSeats[seat].hand.size() == 1;
}

bool Engine::discard(int seat, int card)
{
	if (!canDiscard(seat, card)) return false;
	removeCards(seat, {card});
	mDiscard.push_back(card);
	mEvents.push_back({Event::Discarded, seat, card, 0});
	if (mSeats[seat].hand.empty()) goOut(seat);
	else endTurn();
	return true;
}

void Engine::endTurn()
{
	if (mMeldedThisTurn) mSeats[mTurn].hasMelded = true;
	mMeldedThisTurn = false;
	mTakenFromDiscard = -1;
	mTurn = nextSeat(mTurn);
	mPhase = Drawing;
}

void Engine::goOut(int seat)
{
	// "Rummy!": the whole hand went down in this one turn.
	mRummy = !mSeats[seat].hasMelded;
	finishRound(seat);
}

void Engine::finishRound(int winner)
{
	mRoundWinner = winner;
	mTakenFromDiscard = -1;
	for (int s = 0; s < mPlayers; ++s) mSeats[s].lastRound = 0;
	if (winner >= 0) {
		int points = 0;
		for (int s = 0; s < mPlayers; ++s)
			if (s != winner) for (int c : mSeats[s].hand) points += cardPoints(c);
		if (mRummy) points *= 2;
		mSeats[winner].score += points;
		mSeats[winner].lastRound = points;
		mEvents.push_back({Event::WentOut, winner, mRummy ? 1 : 0, points});
		if (mSeats[winner].score >= kTargetScore) {
			mWinner = winner;
			mPhase = GameOver;
			mEvents.push_back({Event::GameWon, winner, -1, mSeats[winner].score});
			return;
		}
	}
	mPhase = RoundOver;
}

const std::vector<int> &Engine::hand(int seat) const
{
	return (seat >= 0 && seat < mPlayers) ? mSeats[seat].hand : kNone;
}

int Engine::score(int seat) const { return (seat >= 0 && seat < mPlayers) ? mSeats[seat].score : 0; }
int Engine::lastRoundPoints(int seat) const { return (seat >= 0 && seat < mPlayers) ? mSeats[seat].lastRound : 0; }

std::vector<Event> Engine::takeEvents()
{
	std::vector<Event> out;
	out.swap(mEvents);
	return out;
}

} // namespace rummy
