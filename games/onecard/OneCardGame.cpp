/*******************************************************************************
 * games/onecard/OneCardGame.cpp                                               *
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

#include "OneCardGame.h"
#include "OneCardProtocol.h"
#include "OneCardTable.h"

#include <QRandomGenerator>

#include <algorithm>

namespace onecard {

namespace {
constexpr int kHumanTurnMs   = 30000; // then the host draws / passes for the player
constexpr int kDrawnCardMs   = 15000; // time to decide about a drawn playable card
constexpr int kBotMinMs      = 900;
constexpr int kBotMaxMs      = 1800;
constexpr int kCatchMinMs    = 1500;  // bots react to a forgotten ONE after this...
constexpr int kCatchMaxMs    = 3500;  // ...and at the latest after this
constexpr int kNextRoundMs   = 20000;
constexpr int kSyncRetryMs   = 5000;

QString str(const QJsonObject &o, const char *key) { return o.value(QLatin1String(key)).toString(); }
}

OneCardGame::OneCardGame(GameSessionApi *api, QObject *parent)
    : GameInstance(api, parent)
{
	mRng.seed(QRandomGenerator::system()->generate());

	mBotTimer.setSingleShot(true);
	mTurnTimer.setSingleShot(true);
	mNextRoundTimer.setSingleShot(true);
	mCatchTimer.setSingleShot(true);
	connect(&mBotTimer, &QTimer::timeout, this, &OneCardGame::botTurn);
	connect(&mTurnTimer, &QTimer::timeout, this, &OneCardGame::turnTimeout);
	connect(&mNextRoundTimer, &QTimer::timeout, this, [this] {
		if (mEngine.phase() == Engine::RoundOver) startNextRound();
	});
	connect(&mCatchTimer, &QTimer::timeout, this, &OneCardGame::botCatch);

	mSyncTimer.setInterval(kSyncRetryMs);
	connect(&mSyncTimer, &QTimer::timeout, this, [this] { session()->sendToHost(action("sync")); });
}

QWidget *OneCardGame::createWidget(QWidget *parent)
{
	auto *table = new OneCardTable(parent);
	mTable = table;
	connect(table, &OneCardTable::playCard, this, [this](int card, int color) {
		QJsonObject a = action("play");
		a.insert(QStringLiteral("card"), card);
		a.insert(QStringLiteral("col"), color);
		localAction(a);
	});
	connect(table, &OneCardTable::drawCard, this, [this] { localAction(action("draw")); });
	connect(table, &OneCardTable::passTurn, this, [this] { localAction(action("pass")); });
	connect(table, &OneCardTable::callOne, this, [this] { localAction(action("one")); });
	connect(table, &OneCardTable::catchPlayer, this, [this](int seat) {
		QJsonObject a = action("catch");
		a.insert(QStringLiteral("seat"), seat);
		localAction(a);
	});
	connect(table, &OneCardTable::nextRound, this, [this] { localAction(action("next")); });
	return table;
}

void OneCardGame::start()
{
	if (session()->isHost()) {
		const int players = session()->seats().size();
		if (!mEngine.newMatch(players, QRandomGenerator::system()->generate())) {
			emit statusMessage(tr("One Card needs 2 to 4 players."));
			return;
		}
		emit statusMessage(tr("Cards are dealt. Good luck!"));
		afterChange(true);
	} else {
		session()->sendToHost(action("sync"));
		mSyncTimer.start();
	}
}

void OneCardGame::localAction(const QJsonObject &a)
{
	if (mEnded) return;
	if (session()->isHost()) hostAction(session()->localSeat(), a);
	else session()->sendToHost(a);
}

void OneCardGame::receive(int fromSeat, const QJsonObject &message)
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

void OneCardGame::seatsChanged()
{
	if (mEnded || !session()->isHost() || mEngine.phase() == Engine::Idle) return;
	// A bot may have taken over the player on turn; names changed for everyone.
	scheduleTurn(false);
	broadcast();
}

void OneCardGame::sessionEnded(const QString &reason)
{
	mEnded = true;
	mBotTimer.stop();
	mTurnTimer.stop();
	mNextRoundTimer.stop();
	mCatchTimer.stop();
	mSyncTimer.stop();
	if (mTable) mTable->setEnded(reason);
}

/* ------------------------------------------------------------------------ */
/* Host                                                                      */

bool OneCardGame::isBotSeat(int seat) const
{
	const QVector<GameSeat> seats = session()->seats();
	return seat >= 0 && seat < seats.size() && seats.at(seat).kind == GameSeat::Bot;
}

int OneCardGame::randomMs(int from, int to)
{
	return std::uniform_int_distribution<int>(from, to)(mRng);
}

void OneCardGame::hostAction(int seat, const QJsonObject &a)
{
	const QString type = str(a, "type");
	bool ok = false;
	bool turnAction = false;

	if (type == QLatin1String("sync")) {
		++mSeq;
		sendState(seat, {});
		return;
	} else if (type == QLatin1String("play")) {
		const int col = a.value(QStringLiteral("col")).toInt(NoColor);
		ok = mEngine.play(seat, a.value(QStringLiteral("card")).toInt(-1),
		                  isValidColor(col) ? static_cast<Color>(col) : NoColor);
		turnAction = true;
	} else if (type == QLatin1String("draw")) {
		ok = mEngine.draw(seat);
		turnAction = true;
	} else if (type == QLatin1String("pass")) {
		ok = mEngine.pass(seat);
		turnAction = true;
	} else if (type == QLatin1String("one")) {
		ok = mEngine.callOne(seat);
	} else if (type == QLatin1String("catch")) {
		ok = mEngine.catchPlayer(seat, a.value(QStringLiteral("seat")).toInt(-1));
	} else if (type == QLatin1String("next")) {
		if (seat == session()->localSeat()
		        && (mEngine.phase() == Engine::RoundOver || mEngine.phase() == Engine::MatchOver)) {
			startNextRound();
			return;
		}
	}

	if (ok) afterChange(turnAction);
	else {
		// Refused (late click, cheating...): resynchronise that seat with a
		// newer sequence number so its table unlocks.
		++mSeq;
		sendState(seat, {});
	}
}

void OneCardGame::afterChange(bool turnAction)
{
	scheduleTurn(turnAction);
	broadcast();
}

void OneCardGame::scheduleTurn(bool resetClock)
{
	mBotTimer.stop();
	if (mEngine.vulnerable() < 0) {
		mCatchRolledFor = -1;
		mCatchTimer.stop();
	}

	switch (mEngine.phase()) {
	case Engine::Playing: {
		mNextRoundTimer.stop();
		const int seat = mEngine.turn();
		if (isBotSeat(seat)) {
			mTurnTimer.stop();
			mBotTimer.start(randomMs(kBotMinMs, kBotMaxMs));
		} else if (resetClock || !mTurnTimer.isActive()) {
			mTurnTimer.start(mEngine.drawnCard() >= 0 ? kDrawnCardMs : kHumanTurnMs);
		}
		maybeBotCatch();
		break;
	}
	case Engine::RoundOver:
		mTurnTimer.stop();
		mCatchTimer.stop();
		if (!mNextRoundTimer.isActive()) mNextRoundTimer.start(kNextRoundMs);
		break;
	default:
		mTurnTimer.stop();
		mCatchTimer.stop();
		mNextRoundTimer.stop();
		break;
	}
}

int OneCardGame::deadlineLeft() const
{
	if (mEngine.phase() == Engine::Playing && mTurnTimer.isActive()) return std::max(0, mTurnTimer.remainingTime());
	if (mEngine.phase() == Engine::RoundOver && mNextRoundTimer.isActive()) return std::max(0, mNextRoundTimer.remainingTime());
	return 0;
}

void OneCardGame::broadcast()
{
	const std::vector<Event> events = mEngine.takeEvents();
	++mSeq;
	const int n = session()->seats().size();
	for (int s = 0; s < n; ++s) sendState(s, events);
}

void OneCardGame::sendState(int seat, const std::vector<Event> &events)
{
	if (mEngine.phase() == Engine::Idle) return;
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

void OneCardGame::botTurn()
{
	if (mEnded) return;
	const int seat = mEngine.turn();
	if (mEngine.phase() != Engine::Playing || !isBotSeat(seat)) return;
	const BotMove move = mBot.decide(mEngine, seat, mRng);
	bool ok = false;
	switch (move.action) {
	case BotMove::Play:
		if (move.callOne) mEngine.callOne(seat);
		ok = mEngine.play(seat, move.card, move.color);
		break;
	case BotMove::Draw: ok = mEngine.draw(seat); break;
	case BotMove::Pass: ok = mEngine.pass(seat); break;
	case BotMove::None: break;
	}
	if (!ok) ok = mEngine.draw(seat) || mEngine.pass(seat); // never get stuck
	afterChange(true);
}

void OneCardGame::turnTimeout()
{
	if (mEnded || mEngine.phase() != Engine::Playing) return;
	const int seat = mEngine.turn();
	if (isBotSeat(seat)) { scheduleTurn(true); return; }
	// Too slow: draw for the player, and keep the card if it could be played.
	if (mEngine.drawnCard() >= 0) mEngine.pass(seat);
	else {
		mEngine.draw(seat);
		if (mEngine.phase() == Engine::Playing && mEngine.turn() == seat && mEngine.drawnCard() >= 0)
			mEngine.pass(seat);
	}
	afterChange(true);
}

void OneCardGame::maybeBotCatch()
{
	const int target = mEngine.vulnerable();
	if (target < 0 || target == mCatchRolledFor || mCatchTimer.isActive()) return;
	mCatchRolledFor = target;
	const int n = mEngine.players();
	for (int i = 1; i < n; ++i) {
		const int seat = (target + i) % n;
		if (!isBotSeat(seat)) continue;
		if (!mBot.wantsToCatch(mRng)) continue;
		mCatchTarget = target;
		mCatchBy = seat;
		mCatchTimer.start(randomMs(kCatchMinMs, kCatchMaxMs));
		return;
	}
}

void OneCardGame::botCatch()
{
	if (mEnded || mEngine.vulnerable() != mCatchTarget || !isBotSeat(mCatchBy)) return;
	if (mEngine.catchPlayer(mCatchBy, mCatchTarget)) afterChange(false);
}

void OneCardGame::startNextRound()
{
	if (mEngine.phase() == Engine::RoundOver) mEngine.nextRound();
	else if (mEngine.phase() == Engine::MatchOver) mEngine.newMatch(mEngine.players(), QRandomGenerator::system()->generate());
	else return;
	afterChange(true);
}

} // namespace onecard
