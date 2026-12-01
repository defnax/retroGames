/*******************************************************************************
 * games/rummy/RummyGame.cpp                                                   *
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

#include "RummyGame.h"
#include "RummyBot.h"
#include "RummyProtocol.h"
#include "RummyTable.h"

#include <QJsonArray>
#include <QRandomGenerator>

#include <algorithm>

namespace rummy {

namespace {
constexpr int kTurnMs      = 45000; // then the host plays the turn for the player
constexpr int kBotMinMs    = 700;   // pause between two visible bot steps
constexpr int kBotMaxMs    = 1200;
constexpr int kNextRoundMs = 25000;
constexpr int kSyncRetryMs = 5000;
}

RummyGame::RummyGame(GameSessionApi *api, QObject *parent)
    : GameInstance(api, parent)
{
	mRng.seed(QRandomGenerator::system()->generate());
	for (QTimer *t : { &mBotTimer, &mTurnTimer, &mNextRoundTimer }) t->setSingleShot(true);
	connect(&mBotTimer, &QTimer::timeout, this, &RummyGame::botTurn);
	connect(&mTurnTimer, &QTimer::timeout, this, &RummyGame::turnTimeout);
	connect(&mNextRoundTimer, &QTimer::timeout, this, [this] {
		if (!mEnded && mEngine.phase() == Engine::RoundOver) startNext();
	});
	mSyncTimer.setInterval(kSyncRetryMs);
	connect(&mSyncTimer, &QTimer::timeout, this, [this] { session()->sendToHost(action("sync")); });
}

QWidget *RummyGame::createWidget(QWidget *parent)
{
	auto *table = new RummyTable(parent);
	mTable = table;
	connect(table, &RummyTable::drawCard, this, [this](bool fromDiscard) {
		QJsonObject a = action("draw");
		a.insert(QStringLiteral("from"), fromDiscard ? QStringLiteral("discard") : QStringLiteral("stock"));
		localAction(a);
	});
	connect(table, &RummyTable::meldCards, this, [this](const QVector<int> &cards) {
		QJsonObject a = action("meld");
		QJsonArray arr;
		for (int c : cards) arr.append(c);
		a.insert(QStringLiteral("cards"), arr);
		localAction(a);
	});
	connect(table, &RummyTable::layOff, this, [this](int card, int meld) {
		QJsonObject a = action("layoff");
		a.insert(QStringLiteral("card"), card);
		a.insert(QStringLiteral("meld"), meld);
		localAction(a);
	});
	connect(table, &RummyTable::discardCard, this, [this](int card) {
		QJsonObject a = action("discard");
		a.insert(QStringLiteral("card"), card);
		localAction(a);
	});
	connect(table, &RummyTable::nextRound, this, [this] { localAction(action("next")); });
	return table;
}

void RummyGame::start()
{
	if (session()->isHost()) {
		if (!mEngine.newGame(session()->seats().size(), QRandomGenerator::system()->generate())) {
			emit statusMessage(tr("Rummy needs 2 to 4 players."));
			return;
		}
		mStarted = true;
		emit statusMessage(tr("Cards are dealt. Good luck!"));
		afterChange(true);
	} else {
		session()->sendToHost(action("sync"));
		mSyncTimer.start();
	}
}

void RummyGame::localAction(const QJsonObject &a)
{
	if (mEnded) return;
	if (session()->isHost()) hostAction(session()->localSeat(), a);
	else session()->sendToHost(a);
}

void RummyGame::receive(int fromSeat, const QJsonObject &message)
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

void RummyGame::seatsChanged()
{
	if (mEnded || !session()->isHost() || !mStarted) return;
	schedule(false);
	broadcast();
}

void RummyGame::sessionEnded(const QString &reason)
{
	mEnded = true;
	for (QTimer *t : { &mBotTimer, &mTurnTimer, &mNextRoundTimer, &mSyncTimer }) t->stop();
	if (mTable) mTable->setEnded(reason);
}

/* ------------------------------------------------------------------------ */
/* Host                                                                      */

bool RummyGame::isBotSeat(int seat) const
{
	const QVector<GameSeat> seats = session()->seats();
	return seat >= 0 && seat < seats.size() && seats.at(seat).kind == GameSeat::Bot;
}

void RummyGame::hostAction(int seat, const QJsonObject &a)
{
	if (!mStarted) return;
	const QString type = a.value(QStringLiteral("type")).toString();
	bool ok = false;
	bool endsTurn = false;
	if (type == QLatin1String("sync")) {
		++mSeq;
		sendState(seat, {});
		return;
	} else if (type == QLatin1String("draw")) {
		ok = a.value(QStringLiteral("from")).toString() == QLatin1String("discard")
		     ? mEngine.drawDiscard(seat) : mEngine.drawStock(seat);
	} else if (type == QLatin1String("meld")) {
		std::vector<int> cards;
		for (const QJsonValue &v : a.value(QStringLiteral("cards")).toArray()) cards.push_back(v.toInt(-1));
		ok = mEngine.meld(seat, cards);
	} else if (type == QLatin1String("layoff")) {
		ok = mEngine.layOff(seat, a.value(QStringLiteral("card")).toInt(-1), a.value(QStringLiteral("meld")).toInt(-1));
	} else if (type == QLatin1String("discard")) {
		ok = mEngine.discard(seat, a.value(QStringLiteral("card")).toInt(-1));
		endsTurn = ok;
	} else if (type == QLatin1String("next")) {
		if (seat == session()->localSeat()
		        && (mEngine.phase() == Engine::RoundOver || mEngine.phase() == Engine::GameOver)) {
			startNext();
			return;
		}
	}
	if (ok) { afterChange(endsTurn); return; }
	++mSeq;            // refused: resynchronise that seat so its table unlocks
	sendState(seat, {});
}

void RummyGame::afterChange(bool resetClock)
{
	schedule(resetClock);
	broadcast();
}

void RummyGame::schedule(bool resetClock)
{
	mBotTimer.stop();
	const Engine::Phase phase = mEngine.phase();
	if (phase == Engine::Drawing || phase == Engine::Playing) {
		mNextRoundTimer.stop();
		if (isBotSeat(mEngine.turn())) {
			mTurnTimer.stop();
			mBotTimer.start(std::uniform_int_distribution<int>(kBotMinMs, kBotMaxMs)(mRng));
		} else if (resetClock || !mTurnTimer.isActive()) {
			mTurnTimer.start(kTurnMs);
		}
	} else if (phase == Engine::RoundOver) {
		mTurnTimer.stop();
		if (!mNextRoundTimer.isActive()) mNextRoundTimer.start(kNextRoundMs);
	} else {
		mTurnTimer.stop();
		mNextRoundTimer.stop();
	}
}

int RummyGame::deadlineLeft() const
{
	const Engine::Phase phase = mEngine.phase();
	if ((phase == Engine::Drawing || phase == Engine::Playing) && mTurnTimer.isActive())
		return std::max(0, mTurnTimer.remainingTime());
	if (phase == Engine::RoundOver && mNextRoundTimer.isActive())
		return std::max(0, mNextRoundTimer.remainingTime());
	return 0;
}

void RummyGame::broadcast()
{
	const std::vector<Event> events = mEngine.takeEvents();
	++mSeq;
	for (int s = 0; s < mEngine.players(); ++s) sendState(s, events);
}

void RummyGame::sendState(int seat, const std::vector<Event> &events)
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

// One step of the computer's turn. Returns true when the turn ended.
bool RummyGame::botStep(int seat)
{
	const BotStep st = Bot::next(mEngine, seat, mRng);
	bool ok = false;
	switch (st.action) {
	case BotStep::DrawStock: ok = mEngine.drawStock(seat); break;
	case BotStep::DrawDiscard: ok = mEngine.drawDiscard(seat); break;
	case BotStep::Meld: ok = mEngine.meld(seat, st.cards); break;
	case BotStep::LayOff: ok = mEngine.layOff(seat, st.card, st.meld); break;
	case BotStep::Discard: ok = mEngine.discard(seat, st.card); break;
	case BotStep::None: break;
	}
	if (!ok) {
		// Never get stuck: draw, or throw away any allowed card.
		if (mEngine.phase() == Engine::Drawing) mEngine.drawStock(seat);
		else for (int c : std::vector<int>(mEngine.hand(seat))) if (mEngine.discard(seat, c)) break;
	}
	return mEngine.turn() != seat || (mEngine.phase() != Engine::Drawing && mEngine.phase() != Engine::Playing);
}

void RummyGame::botTurn()
{
	if (mEnded) return;
	const int seat = mEngine.turn();
	if (!isBotSeat(seat) || (mEngine.phase() != Engine::Drawing && mEngine.phase() != Engine::Playing)) return;
	const bool ended = botStep(seat);
	afterChange(ended);
}

void RummyGame::turnTimeout()
{
	if (mEnded) return;
	const int seat = mEngine.turn();
	if (mEngine.phase() != Engine::Drawing && mEngine.phase() != Engine::Playing) return;
	// Too slow: the computer finishes the turn.
	for (int i = 0; i < 30 && !botStep(seat); ++i) {}
	afterChange(true);
}

void RummyGame::startNext()
{
	if (mEngine.phase() == Engine::RoundOver) mEngine.nextRound();
	else if (mEngine.phase() == Engine::GameOver) mEngine.newGame(mEngine.players(), QRandomGenerator::system()->generate());
	else return;
	afterChange(true);
}

} // namespace rummy
