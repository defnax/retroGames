/*******************************************************************************
 * games/hearts/HeartsEngine.cpp                                               *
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

#include "HeartsEngine.h"

#include <algorithm>

namespace hearts {

namespace { const std::vector<int> kNone; }

int cardPoints(int card)
{
	if (card == kQueenOfSpades) return 13;
	return suitOf(card) == Hearts ? 1 : 0;
}

bool Engine::newGame(uint32_t seed)
{
	mRng.seed(seed);
	for (Seat &s : mSeats) s = Seat();
	mHand = 0;
	mWinner = -1;
	mEvents.clear();
	deal();
	return true;
}

bool Engine::nextHand()
{
	if (mPhase != HandOver) return false;
	++mHand;
	deal();
	return true;
}

void Engine::deal()
{
	std::vector<int> deck(kDeckSize);
	for (int i = 0; i < kDeckSize; ++i) deck[i] = i;
	std::shuffle(deck.begin(), deck.end(), mRng);
	for (int s = 0; s < kPlayers; ++s) {
		Seat &seat = mSeats[s];
		seat.hand.assign(deck.begin() + s * kHandSize, deck.begin() + (s + 1) * kHandSize);
		std::sort(seat.hand.begin(), seat.hand.end());
		seat.pass.clear();
		seat.received.clear();
		seat.handPoints = 0;
	}
	mTrick.clear();
	mTrickNo = 0;
	mHeartsBroken = false;
	mLastTrickWinner = -1;
	mEvents.push_back({Event::HandStarted, -1, int(passDirection()), mHand});
	if (passDirection() == NoPass) startPlay();
	else mPhase = Passing;
}

int Engine::passTarget(int seat) const
{
	switch (passDirection()) {
	case PassLeft: return nextSeat(seat, 1);
	case PassRight: return nextSeat(seat, -1);
	case PassAcross: return nextSeat(seat, 2);
	case NoPass: break;
	}
	return seat;
}

bool Engine::hasPassed(int seat) const
{
	return seat >= 0 && seat < kPlayers && int(mSeats[seat].pass.size()) == kPassCount;
}

bool Engine::inHand(int seat, int card) const
{
	const auto &h = mSeats[seat].hand;
	return std::find(h.begin(), h.end(), card) != h.end();
}

bool Engine::submitPass(int seat, const std::vector<int> &cards)
{
	if (mPhase != Passing || seat < 0 || seat >= kPlayers || hasPassed(seat)) return false;
	if (int(cards.size()) != kPassCount) return false;
	for (size_t i = 0; i < cards.size(); ++i) {
		if (!validCard(cards[i]) || !inHand(seat, cards[i])) return false;
		for (size_t j = 0; j < i; ++j) if (cards[j] == cards[i]) return false;
	}
	mSeats[seat].pass = cards;

	for (int s = 0; s < kPlayers; ++s) if (!hasPassed(s)) return true;

	// Everybody chose: exchange.
	for (int s = 0; s < kPlayers; ++s) {
		auto &h = mSeats[s].hand;
		for (int c : mSeats[s].pass) h.erase(std::find(h.begin(), h.end(), c));
	}
	for (int s = 0; s < kPlayers; ++s) {
		Seat &to = mSeats[passTarget(s)];
		to.received = mSeats[s].pass;
		to.hand.insert(to.hand.end(), mSeats[s].pass.begin(), mSeats[s].pass.end());
	}
	for (Seat &s : mSeats) { std::sort(s.hand.begin(), s.hand.end()); s.pass.clear(); }
	mEvents.push_back({Event::PassesExchanged, -1, -1, int(passDirection())});
	startPlay();
	return true;
}

void Engine::startPlay()
{
	mPhase = Playing;
	for (int s = 0; s < kPlayers; ++s)
		if (inHand(s, kTwoOfClubs)) { mTurn = mLeader = s; break; }
}

bool Engine::isPlayable(int seat, int card) const
{
	if (mPhase != Playing || seat != mTurn || !validCard(card) || !inHand(seat, card)) return false;
	const auto &h = mSeats[seat].hand;
	auto has = [&h](auto pred) { return std::any_of(h.begin(), h.end(), pred); };

	if (mTrick.empty()) {
		if (mTrickNo == 0) return card == kTwoOfClubs;
		if (suitOf(card) == Hearts && !mHeartsBroken)
			return !has([](int c) { return suitOf(c) != Hearts; }); // only hearts left
		return true;
	}

	const int led = suitOf(mTrick.front().second);
	const bool canFollow = has([led](int c) { return suitOf(c) == led; });
	if (canFollow) return suitOf(card) == led;
	if (mTrickNo == 0 && cardPoints(card) > 0)
		return !has([](int c) { return cardPoints(c) == 0; }); // nothing harmless to discard
	return true;
}

std::vector<int> Engine::playableCards(int seat) const
{
	std::vector<int> out;
	if (seat < 0 || seat >= kPlayers) return out;
	for (int c : mSeats[seat].hand)
		if (isPlayable(seat, c)) out.push_back(c);
	return out;
}

bool Engine::play(int seat, int card)
{
	if (!isPlayable(seat, card)) return false;
	auto &h = mSeats[seat].hand;
	h.erase(std::find(h.begin(), h.end(), card));
	mTrick.emplace_back(seat, card);
	mEvents.push_back({Event::Played, seat, card, 0});
	if (suitOf(card) == Hearts && !mHeartsBroken) {
		mHeartsBroken = true;
		mEvents.push_back({Event::HeartsBroken, seat, card, 0});
	}
	if (mTrick.size() == size_t(kPlayers)) mPhase = TrickDone;
	else mTurn = nextSeat(seat, 1);
	return true;
}

int Engine::trickWinner() const
{
	if (mTrick.size() != size_t(kPlayers)) return -1;
	const int led = suitOf(mTrick.front().second);
	int best = 0;
	for (int i = 1; i < kPlayers; ++i) {
		const int c = mTrick[i].second;
		if (suitOf(c) == led && rankOf(c) > rankOf(mTrick[best].second)) best = i;
	}
	return mTrick[best].first;
}

bool Engine::collectTrick()
{
	if (mPhase != TrickDone) return false;
	const int w = trickWinner();
	int points = 0;
	for (const auto &sc : mTrick) points += cardPoints(sc.second);
	mSeats[w].handPoints += points;
	mEvents.push_back({Event::TrickWon, w, -1, points});
	mLastTrickWinner = w;
	mTrick.clear();
	++mTrickNo;
	if (mTrickNo == kHandSize) {
		scoreHand();
		return true;
	}
	mPhase = Playing;
	mTurn = mLeader = w;
	return true;
}

void Engine::scoreHand()
{
	int moon = -1;
	for (int s = 0; s < kPlayers; ++s)
		if (mSeats[s].handPoints == 26) moon = s;
	if (moon >= 0) mEvents.push_back({Event::MoonShot, moon, -1, 26});
	for (int s = 0; s < kPlayers; ++s) {
		Seat &seat = mSeats[s];
		seat.lastHandPoints = moon < 0 ? seat.handPoints : (s == moon ? 0 : 26);
		seat.score += seat.lastHandPoints;
		mEvents.push_back({Event::HandScored, s, -1, seat.lastHandPoints});
	}
	bool over = false;
	for (const Seat &s : mSeats) over = over || s.score >= kTargetScore;
	if (!over) { mPhase = HandOver; return; }
	mWinner = 0;
	for (int s = 1; s < kPlayers; ++s)
		if (mSeats[s].score < mSeats[mWinner].score) mWinner = s;
	mPhase = GameOver;
	mEvents.push_back({Event::GameWon, mWinner, -1, mSeats[mWinner].score});
}

const std::vector<int> &Engine::hand(int seat) const
{
	return (seat >= 0 && seat < kPlayers) ? mSeats[seat].hand : kNone;
}

const std::vector<int> &Engine::received(int seat) const
{
	return (seat >= 0 && seat < kPlayers) ? mSeats[seat].received : kNone;
}

int Engine::score(int seat) const { return (seat >= 0 && seat < kPlayers) ? mSeats[seat].score : 0; }
int Engine::handPoints(int seat) const { return (seat >= 0 && seat < kPlayers) ? mSeats[seat].handPoints : 0; }
int Engine::lastHandPoints(int seat) const { return (seat >= 0 && seat < kPlayers) ? mSeats[seat].lastHandPoints : 0; }

std::vector<Event> Engine::takeEvents()
{
	std::vector<Event> out;
	out.swap(mEvents);
	return out;
}

} // namespace hearts
