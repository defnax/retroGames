/*******************************************************************************
 * games/hearts/HeartsGame.cpp                                                 *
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

#include "HeartsGame.h"
#include "HeartsBot.h"
#include "HeartsProtocol.h"
#include "HeartsTable.h"

#include <QJsonArray>
#include <QRandomGenerator>

#include <algorithm>

namespace hearts {

namespace {
constexpr int kPassMs       = 60000; // then the host passes for the player
constexpr int kTurnMs       = 30000; // then the host plays for the player
constexpr int kBotPassMs    = 1500;
constexpr int kBotMinMs     = 650;
constexpr int kBotMaxMs     = 1300;
constexpr int kTrickPauseMs = 1400;  // the full trick stays visible this long
constexpr int kNextHandMs   = 25000;
constexpr int kSyncRetryMs  = 5000;
}

HeartsGame::HeartsGame(GameSessionApi *api, QObject *parent)
    : GameInstance(api, parent)
{
	mRng.seed(QRandomGenerator::system()->generate());
	for (QTimer *t : { &mBotPassTimer, &mBotPlayTimer, &mPassTimer, &mTurnTimer, &mTrickTimer, &mNextHandTimer })
		t->setSingleShot(true);
	connect(&mBotPassTimer, &QTimer::timeout, this, &HeartsGame::botsPass);
	connect(&mBotPlayTimer, &QTimer::timeout, this, &HeartsGame::botPlay);
	connect(&mPassTimer, &QTimer::timeout, this, &HeartsGame::passTimeout);
	connect(&mTurnTimer, &QTimer::timeout, this, &HeartsGame::turnTimeout);
	connect(&mTrickTimer, &QTimer::timeout, this, [this] {
		if (!mEnded && mEngine.collectTrick()) afterChange(true);
	});
	connect(&mNextHandTimer, &QTimer::timeout, this, [this] {
		if (!mEnded && mEngine.phase() == Engine::HandOver) startNext();
	});
	mSyncTimer.setInterval(kSyncRetryMs);
	connect(&mSyncTimer, &QTimer::timeout, this, [this] { session()->sendToHost(action("sync")); });
}

QWidget *HeartsGame::createWidget(QWidget *parent)
{
	auto *table = new HeartsTable(parent);
	mTable = table;
	connect(table, &HeartsTable::passCards, this, [this](const QVector<int> &cards) {
		QJsonObject a = action("pass");
		QJsonArray arr;
		for (int c : cards) arr.append(c);
		a.insert(QStringLiteral("cards"), arr);
		localAction(a);
	});
	connect(table, &HeartsTable::playCard, this, [this](int card) {
		QJsonObject a = action("play");
		a.insert(QStringLiteral("card"), card);
		localAction(a);
	});
	connect(table, &HeartsTable::nextHand, this, [this] { localAction(action("next")); });
	return table;
}

void HeartsGame::start()
{
	if (session()->isHost()) {
		if (session()->seats().size() != kPlayers) {
			emit statusMessage(tr("Hearts needs exactly 4 seats."));
			return;
		}
		mEngine.newGame(QRandomGenerator::system()->generate());
		mStarted = true;
		emit statusMessage(tr("Cards are dealt. Good luck!"));
		afterChange(true);
	} else {
		session()->sendToHost(action("sync"));
		mSyncTimer.start();
	}
}

void HeartsGame::localAction(const QJsonObject &a)
{
	if (mEnded) return;
	if (session()->isHost()) hostAction(session()->localSeat(), a);
	else session()->sendToHost(a);
}

void HeartsGame::receive(int fromSeat, const QJsonObject &message)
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

void HeartsGame::seatsChanged()
{
	if (mEnded || !session()->isHost() || !mStarted) return;
	schedule(false); // a bot may have to take over now
	broadcast();
}

void HeartsGame::sessionEnded(const QString &reason)
{
	mEnded = true;
	for (QTimer *t : { &mBotPassTimer, &mBotPlayTimer, &mPassTimer, &mTurnTimer, &mTrickTimer, &mNextHandTimer, &mSyncTimer })
		t->stop();
	if (mTable) mTable->setEnded(reason);
}

/* ------------------------------------------------------------------------ */
/* Host                                                                      */

bool HeartsGame::isBotSeat(int seat) const
{
	const QVector<GameSeat> seats = session()->seats();
	return seat >= 0 && seat < seats.size() && seats.at(seat).kind == GameSeat::Bot;
}

int HeartsGame::randomMs(int from, int to)
{
	return std::uniform_int_distribution<int>(from, to)(mRng);
}

void HeartsGame::hostAction(int seat, const QJsonObject &a)
{
	if (!mStarted) return;
	const QString type = a.value(QStringLiteral("type")).toString();
	bool ok = false;
	if (type == QLatin1String("sync")) {
		++mSeq;
		sendState(seat, {});
		return;
	} else if (type == QLatin1String("pass")) {
		std::vector<int> cards;
		for (const QJsonValue &v : a.value(QStringLiteral("cards")).toArray()) cards.push_back(v.toInt(-1));
		const bool wasPassing = mEngine.phase() == Engine::Passing;
		ok = mEngine.submitPass(seat, cards);
		if (ok) { afterChange(wasPassing && mEngine.phase() != Engine::Passing); return; }
	} else if (type == QLatin1String("play")) {
		ok = mEngine.play(seat, a.value(QStringLiteral("card")).toInt(-1));
		if (ok) { afterChange(true); return; }
	} else if (type == QLatin1String("next")) {
		if (seat == session()->localSeat()
		        && (mEngine.phase() == Engine::HandOver || mEngine.phase() == Engine::GameOver)) {
			startNext();
			return;
		}
	}
	// Refused (late click...): resynchronise that seat so its table unlocks.
	++mSeq;
	sendState(seat, {});
}

void HeartsGame::afterChange(bool resetClocks)
{
	schedule(resetClocks);
	broadcast();
}

void HeartsGame::schedule(bool resetClocks)
{
	mBotPlayTimer.stop();
	switch (mEngine.phase()) {
	case Engine::Passing: {
		mTurnTimer.stop();
		bool botsPending = false, humansPending = false;
		for (int s = 0; s < kPlayers; ++s) {
			if (mEngine.hasPassed(s)) continue;
			(isBotSeat(s) ? botsPending : humansPending) = true;
		}
		if (botsPending && !mBotPassTimer.isActive()) mBotPassTimer.start(kBotPassMs);
		if (!humansPending) mPassTimer.stop();
		else if (resetClocks || !mPassTimer.isActive()) mPassTimer.start(kPassMs);
		break;
	}
	case Engine::Playing:
		mPassTimer.stop();
		mNextHandTimer.stop();
		if (isBotSeat(mEngine.turn())) {
			mTurnTimer.stop();
			mBotPlayTimer.start(randomMs(kBotMinMs, kBotMaxMs));
		} else if (resetClocks || !mTurnTimer.isActive()) {
			mTurnTimer.start(kTurnMs);
		}
		break;
	case Engine::TrickDone:
		mTurnTimer.stop();
		if (!mTrickTimer.isActive()) mTrickTimer.start(kTrickPauseMs);
		break;
	case Engine::HandOver:
		mTurnTimer.stop();
		if (!mNextHandTimer.isActive()) mNextHandTimer.start(kNextHandMs);
		break;
	default:
		mTurnTimer.stop();
		mPassTimer.stop();
		mNextHandTimer.stop();
		break;
	}
}

int HeartsGame::deadlineLeft() const
{
	switch (mEngine.phase()) {
	case Engine::Passing: return mPassTimer.isActive() ? std::max(0, mPassTimer.remainingTime()) : 0;
	case Engine::Playing: return mTurnTimer.isActive() ? std::max(0, mTurnTimer.remainingTime()) : 0;
	case Engine::HandOver: return mNextHandTimer.isActive() ? std::max(0, mNextHandTimer.remainingTime()) : 0;
	default: return 0;
	}
}

void HeartsGame::broadcast()
{
	const std::vector<Event> events = mEngine.takeEvents();
	++mSeq;
	for (int s = 0; s < kPlayers; ++s) sendState(s, events);
}

void HeartsGame::sendState(int seat, const std::vector<Event> &events)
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

void HeartsGame::botsPass()
{
	if (mEnded || mEngine.phase() != Engine::Passing) return;
	for (int s = 0; s < kPlayers; ++s)
		if (isBotSeat(s) && !mEngine.hasPassed(s) && mEngine.phase() == Engine::Passing)
			mEngine.submitPass(s, Bot::choosePass(mEngine.hand(s), mRng));
	afterChange(mEngine.phase() != Engine::Passing);
}

void HeartsGame::botPlay()
{
	if (mEnded || mEngine.phase() != Engine::Playing) return;
	const int seat = mEngine.turn();
	if (!isBotSeat(seat)) return;
	mEngine.play(seat, Bot::choosePlay(mEngine, seat, mRng));
	afterChange(true);
}

void HeartsGame::passTimeout()
{
	// Too slow: pass the bot's choice for every human still choosing.
	if (mEnded || mEngine.phase() != Engine::Passing) return;
	for (int s = 0; s < kPlayers; ++s)
		if (!mEngine.hasPassed(s) && mEngine.phase() == Engine::Passing)
			mEngine.submitPass(s, Bot::choosePass(mEngine.hand(s), mRng));
	afterChange(true);
}

void HeartsGame::turnTimeout()
{
	if (mEnded || mEngine.phase() != Engine::Playing) return;
	const int seat = mEngine.turn();
	mEngine.play(seat, Bot::choosePlay(mEngine, seat, mRng));
	afterChange(true);
}

void HeartsGame::startNext()
{
	if (mEngine.phase() == Engine::HandOver) mEngine.nextHand();
	else if (mEngine.phase() == Engine::GameOver) mEngine.newGame(QRandomGenerator::system()->generate());
	else return;
	afterChange(true);
}

} // namespace hearts
