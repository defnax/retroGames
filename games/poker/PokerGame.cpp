/*******************************************************************************
 * games/poker/PokerGame.cpp                                                   *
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

#include "PokerGame.h"
#include "PokerBot.h"
#include "PokerProtocol.h"
#include "PokerTable.h"

#include <QRandomGenerator>

#include <algorithm>

namespace poker {

namespace {
constexpr int kTurnMs        = 30000; // then the host checks or folds for the player
constexpr int kBotMinMs      = 900;
constexpr int kBotMaxMs      = 1800;
constexpr int kNextHandMs    = 5000;  // time to look at the showdown
constexpr int kAllInStreetMs = 1400;  // extra pause when the board is run out
constexpr int kSyncRetryMs   = 5000;
}

PokerGame::PokerGame(GameSessionApi *api, QObject *parent)
    : GameInstance(api, parent)
{
	mRng.seed(QRandomGenerator::system()->generate());
	for (QTimer *t : { &mBotTimer, &mTurnTimer, &mNextHandTimer }) t->setSingleShot(true);
	connect(&mBotTimer, &QTimer::timeout, this, &PokerGame::botTurn);
	connect(&mTurnTimer, &QTimer::timeout, this, &PokerGame::turnTimeout);
	connect(&mNextHandTimer, &QTimer::timeout, this, &PokerGame::nextHand);
	mSyncTimer.setInterval(kSyncRetryMs);
	connect(&mSyncTimer, &QTimer::timeout, this, [this] { session()->sendToHost(action("sync")); });
}

QWidget *PokerGame::createWidget(QWidget *parent)
{
	auto *table = new PokerTable(parent);
	mTable = table;
	connect(table, &PokerTable::act, this, [this](const QString &what, int amount) {
		localAction(betAction(what.toLatin1().constData(), amount));
	});
	connect(table, &PokerTable::newGame, this, [this] { localAction(action("next")); });
	return table;
}

void PokerGame::start()
{
	if (session()->isHost()) {
		if (!mEngine.newGame(session()->seats().size(), QRandomGenerator::system()->generate())) {
			emit statusMessage(tr("Poker needs 2 to 10 players."));
			return;
		}
		mStarted = true;
		emit statusMessage(tr("Shuffle up and deal!"));
		afterChange(true);
	} else {
		session()->sendToHost(action("sync"));
		mSyncTimer.start();
	}
}

void PokerGame::localAction(const QJsonObject &a)
{
	if (mEnded) return;
	if (session()->isHost()) hostAction(session()->localSeat(), a);
	else session()->sendToHost(a);
}

void PokerGame::receive(int fromSeat, const QJsonObject &message)
{
	if (mEnded) return;
	if (session()->isHost()) {
		hostAction(fromSeat, message);
		return;
	}
	const TableView view = parseView(message);
	if (!view.valid || view.seq <= mLastSeq) return;
	mLastSeq = view.seq;
	setDebugState(message);
	mSyncTimer.stop();
	if (mTable) mTable->setView(view, false);
}

void PokerGame::seatsChanged()
{
	if (mEnded || !session()->isHost() || !mStarted) return;
	schedule(false);
	broadcast();
}

void PokerGame::sessionEnded(const QString &reason)
{
	mEnded = true;
	for (QTimer *t : { &mBotTimer, &mTurnTimer, &mNextHandTimer, &mSyncTimer }) t->stop();
	if (mTable) mTable->setEnded(reason);
}

/* ------------------------------------------------------------------------ */
/* Host                                                                      */

bool PokerGame::isBotSeat(int seat) const
{
	const QVector<GameSeat> seats = session()->seats();
	return seat >= 0 && seat < seats.size() && seats.at(seat).kind == GameSeat::Bot;
}

bool PokerGame::apply(int seat, const QString &what, int amount)
{
	if (what == QLatin1String("fold")) return mEngine.fold(seat);
	if (what == QLatin1String("check")) return mEngine.check(seat);
	if (what == QLatin1String("call")) return mEngine.call(seat);
	if (what == QLatin1String("raise")) return mEngine.raiseTo(seat, amount);
	if (what == QLatin1String("allin")) return mEngine.allIn(seat);
	return false;
}

void PokerGame::hostAction(int seat, const QJsonObject &a)
{
	if (!mStarted) return;
	const QString type = a.value(QStringLiteral("type")).toString();
	if (type == QLatin1String("sync")) {
		++mSeq;
		sendState(seat, {});
		return;
	}
	if (type == QLatin1String("next")) {
		if (seat == session()->localSeat() && mEngine.phase() == Engine::GameOver) {
			mEngine.newGame(mEngine.players(), QRandomGenerator::system()->generate());
			afterChange(true);
		}
		return;
	}
	if (type == QLatin1String("act")
	        && apply(seat, a.value(QStringLiteral("a")).toString(), a.value(QStringLiteral("amount")).toInt())) {
		afterChange(true);
		return;
	}
	++mSeq;            // refused: resynchronise that seat so its table unlocks
	sendState(seat, {});
}

void PokerGame::afterChange(bool resetClock)
{
	schedule(resetClock);
	broadcast();
}

void PokerGame::schedule(bool resetClock)
{
	mBotTimer.stop();
	if (mEngine.betting()) {
		mNextHandTimer.stop();
		if (isBotSeat(mEngine.turn())) {
			mTurnTimer.stop();
			mBotTimer.start(std::uniform_int_distribution<int>(kBotMinMs, kBotMaxMs)(mRng));
		} else if (resetClock || !mTurnTimer.isActive()) {
			mTurnTimer.start(kTurnMs);
		}
	} else if (mEngine.phase() == Engine::HandOver) {
		mTurnTimer.stop();
		if (!mNextHandTimer.isActive()) {
			// Longer pause when the board was run out with everybody all-in.
			int shown = 0;
			for (int s = 0; s < mEngine.players(); ++s) if (mEngine.showsCards(s)) ++shown;
			mNextHandTimer.start(kNextHandMs + (shown >= 2 ? kAllInStreetMs : 0));
		}
	} else {
		mTurnTimer.stop();
		mNextHandTimer.stop();
	}
}

int PokerGame::deadlineLeft() const
{
	if (mEngine.betting() && mTurnTimer.isActive()) return std::max(0, mTurnTimer.remainingTime());
	if (mEngine.phase() == Engine::HandOver && mNextHandTimer.isActive())
		return std::max(0, mNextHandTimer.remainingTime());
	return 0;
}

void PokerGame::broadcast()
{
	const std::vector<Event> events = mEngine.takeEvents();
	++mSeq;
	for (int s = 0; s < mEngine.players(); ++s) sendState(s, events);
}

void PokerGame::sendState(int seat, const std::vector<Event> &events)
{
	if (!mStarted) return;
	const QVector<GameSeat> seats = session()->seats();
	if (seat < 0 || seat >= seats.size()) return;
	const QJsonObject view = buildView(mEngine, seat, seats, events, mSeq, deadlineLeft());
	if (seat == session()->localSeat()) {
		setDebugState(view);
		if (mTable) mTable->setView(parseView(view), true);
	} else if (seats.at(seat).kind == GameSeat::Remote) {
		session()->sendToSeat(seat, view);
	}
}

void PokerGame::botTurn()
{
	if (mEnded || !mEngine.betting()) return;
	const int seat = mEngine.turn();
	if (!isBotSeat(seat)) return;
	const BotAction a = Bot::decide(mEngine, seat, mRng);
	bool ok = false;
	switch (a.type) {
	case BotAction::Fold: ok = mEngine.canCheck(seat) ? mEngine.check(seat) : mEngine.fold(seat); break;
	case BotAction::Check: ok = mEngine.check(seat) || mEngine.call(seat); break;
	case BotAction::Call: ok = mEngine.call(seat) || mEngine.check(seat); break;
	case BotAction::Raise: ok = mEngine.raiseTo(seat, a.amount); break;
	case BotAction::AllIn: ok = mEngine.allIn(seat); break;
	}
	if (!ok && !mEngine.check(seat) && !mEngine.call(seat)) mEngine.fold(seat);   // never get stuck
	afterChange(true);
}

void PokerGame::turnTimeout()
{
	if (mEnded || !mEngine.betting()) return;
	const int seat = mEngine.turn();
	if (!mEngine.check(seat)) mEngine.fold(seat);
	afterChange(true);
}

void PokerGame::nextHand()
{
	if (mEnded || !mEngine.nextHand()) return;
	afterChange(true);
}

} // namespace poker
