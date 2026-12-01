/*******************************************************************************
 * games/tilerummy/TileGame.cpp                                                *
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

#include "TileGame.h"
#include "TileBot.h"
#include "TileProtocol.h"
#include "TileTable.h"

#include <QRandomGenerator>

#include <algorithm>

namespace tilerummy {

namespace {
constexpr int kTurnMs      = 90000; // per turn; then the host ends it
constexpr int kBotMinMs    = 1200;
constexpr int kBotMaxMs    = 2200;
constexpr int kNextRoundMs = 30000;
constexpr int kSyncRetryMs = 5000;
}

TileGame::TileGame(GameSessionApi *api, QObject *parent)
    : GameInstance(api, parent)
{
	mRng.seed(QRandomGenerator::system()->generate());
	for (QTimer *t : { &mBotTimer, &mTurnTimer, &mNextRoundTimer }) t->setSingleShot(true);
	connect(&mBotTimer, &QTimer::timeout, this, &TileGame::botTurn);
	connect(&mTurnTimer, &QTimer::timeout, this, &TileGame::turnTimeout);
	connect(&mNextRoundTimer, &QTimer::timeout, this, [this] {
		if (!mEnded && mEngine.nextRound()) afterChange();
	});
	mSyncTimer.setInterval(kSyncRetryMs);
	connect(&mSyncTimer, &QTimer::timeout, this, [this] { session()->sendToHost(action("sync")); });
}

QWidget *TileGame::createWidget(QWidget *parent)
{
	auto *table = new TileTable(parent);
	mTable = table;
	connect(table, &TileTable::playTable, this, [this](int turnId, const std::vector<int> &cells) {
		localAction(cellsAction("play", turnId, cells));
	});
	connect(table, &TileTable::drawTile, this, [this](int turnId) { localAction(action("draw", turnId)); });
	connect(table, &TileTable::draftTable, this, [this](int turnId, const std::vector<int> &cells) {
		localAction(cellsAction("draft", turnId, cells));
	});
	connect(table, &TileTable::nextRound, this, [this] { localAction(action("next")); });
	return table;
}

void TileGame::start()
{
	if (session()->isHost()) {
		if (!mEngine.newGame(session()->seats().size(), QRandomGenerator::system()->generate())) {
			emit statusMessage(tr("Tile Rummy needs 2 to 4 players."));
			return;
		}
		mStarted = true;
		emit statusMessage(tr("Tiles are shuffled. Good luck!"));
		afterChange();
	} else {
		session()->sendToHost(action("sync"));
		mSyncTimer.start();
	}
}

void TileGame::localAction(const QJsonObject &a)
{
	if (mEnded) return;
	if (session()->isHost()) hostAction(session()->localSeat(), a);
	else session()->sendToHost(a);
}

void TileGame::receive(int fromSeat, const QJsonObject &message)
{
	if (mEnded) return;
	if (session()->isHost()) {
		hostAction(fromSeat, message);
		return;
	}
	const QString type = message.value(QStringLiteral("type")).toString();
	if (type == QLatin1String("draft")) {
		const std::vector<int> cells = cellsFromJson(message.value(QStringLiteral("cells")));
		if (mTable && !cells.empty()) mTable->setDraft(message.value(QStringLiteral("tid")).toInt(), cells);
		return;
	}
	const TableView view = parseView(message);
	if (!view.valid || view.seq <= mLastSeq) return;
	mLastSeq = view.seq;
	setDebugState(message);
	mSyncTimer.stop();
	if (mTable) mTable->setView(view, false);
}

void TileGame::seatsChanged()
{
	if (mEnded || !session()->isHost() || !mStarted) return;
	schedule();
	broadcast();
}

void TileGame::sessionEnded(const QString &reason)
{
	mEnded = true;
	for (QTimer *t : { &mBotTimer, &mTurnTimer, &mNextRoundTimer, &mSyncTimer }) t->stop();
	if (mTable) mTable->setEnded(reason);
}

/* ------------------------------------------------------------------------ */
/* Host                                                                      */

bool TileGame::isBotSeat(int seat) const
{
	const QVector<GameSeat> seats = session()->seats();
	return seat >= 0 && seat < seats.size() && seats.at(seat).kind == GameSeat::Bot;
}

void TileGame::hostAction(int seat, const QJsonObject &a)
{
	if (!mStarted) return;
	const QString type = a.value(QStringLiteral("type")).toString();
	const int turnId = a.value(QStringLiteral("tid")).toInt(-1);
	if (type == QLatin1String("sync")) {
		++mSeq;
		sendState(seat, {});
		return;
	}
	if (type == QLatin1String("next")) {
		if (seat == session()->localSeat() && mEngine.nextRound()) afterChange();
		return;
	}
	// Turn actions of an earlier turn are stale: ignore them quietly.
	if (seat != mEngine.turn() || turnId != mEngine.turnId() || mEngine.phase() != Engine::Playing) {
		if (type != QLatin1String("draft")) { ++mSeq; sendState(seat, {}); }
		return;
	}
	if (type == QLatin1String("draft")) {
		const std::vector<int> cells = cellsFromJson(a.value(QStringLiteral("cells")));
		if (!cells.empty()) relayDraft(seat, cells);
		return;
	}
	if (type == QLatin1String("draw")) {
		mEngine.draw(seat);
		afterChange();
		return;
	}
	if (type == QLatin1String("play")) {
		const std::vector<int> cells = cellsFromJson(a.value(QStringLiteral("cells")));
		const MoveResult r = cells.empty() ? BadTiles : mEngine.play(seat, cells);
		if (r == MoveOk) { afterChange(); return; }
		++mSeq;            // refused: tell that seat why, its table unlocks
		sendState(seat, {}, r);
		return;
	}
}

// Shows the table being rearranged to everybody else. Only tiles of the
// table and of the mover's rack may appear (nothing else is revealed).
void TileGame::relayDraft(int fromSeat, const std::vector<int> &cells)
{
	bool allowed[kTiles] = {};
	for (int t : mEngine.cells()) if (t >= 0) allowed[t] = true;
	for (int t : mEngine.rack(fromSeat)) allowed[t] = true;
	for (int t : cells) if (t >= 0 && !allowed[t]) return;
	mDraft = cells;
	mDraftTurn = mEngine.turnId();
	const QJsonObject msg = cellsAction("draft", mDraftTurn, cells);
	const QVector<GameSeat> seats = session()->seats();
	for (int s = 0; s < seats.size(); ++s) {
		if (s == fromSeat) continue;
		if (s == session()->localSeat()) { if (mTable) mTable->setDraft(mDraftTurn, cells); }
		else session()->sendToSeat(s, msg);
	}
}

void TileGame::afterChange()
{
	schedule();
	broadcast();
}

void TileGame::schedule()
{
	mBotTimer.stop();
	if (mEngine.phase() == Engine::Playing) {
		mNextRoundTimer.stop();
		if (isBotSeat(mEngine.turn())) {
			mTurnTimer.stop();
			mBotTimer.start(std::uniform_int_distribution<int>(kBotMinMs, kBotMaxMs)(mRng));
		} else if (!mTurnTimer.isActive() || mDraftTurn != mEngine.turnId()) {
			// A new turn (or a human took over a bot's turn): full time.
			mTurnTimer.start(kTurnMs);
			mDraftTurn = mEngine.turnId();
			mDraft.clear();
		}
	} else if (mEngine.phase() == Engine::RoundOver) {
		mTurnTimer.stop();
		if (!mNextRoundTimer.isActive()) mNextRoundTimer.start(kNextRoundMs);
	} else {
		mTurnTimer.stop();
		mNextRoundTimer.stop();
	}
}

int TileGame::deadlineLeft() const
{
	if (mEngine.phase() == Engine::Playing && mTurnTimer.isActive()) return std::max(0, mTurnTimer.remainingTime());
	if (mEngine.phase() == Engine::RoundOver && mNextRoundTimer.isActive())
		return std::max(0, mNextRoundTimer.remainingTime());
	return 0;
}

void TileGame::broadcast()
{
	const std::vector<Event> events = mEngine.takeEvents();
	++mSeq;
	for (int s = 0; s < mEngine.players(); ++s) sendState(s, events);
}

void TileGame::sendState(int seat, const std::vector<Event> &events, int error)
{
	if (!mStarted) return;
	const QVector<GameSeat> seats = session()->seats();
	if (seat < 0 || seat >= seats.size()) return;
	const QJsonObject view = buildView(mEngine, seat, seats, events, mSeq, deadlineLeft(), error);
	if (seat == session()->localSeat()) {
		setDebugState(view);
		if (mTable) mTable->setView(parseView(view), true);
	} else if (seats.at(seat).kind == GameSeat::Remote) {
		session()->sendToSeat(seat, view);
	}
}

void TileGame::botTurn()
{
	if (mEnded || mEngine.phase() != Engine::Playing) return;
	const int seat = mEngine.turn();
	if (!isBotSeat(seat)) return;
	const BotMove m = Bot::decide(mEngine, seat, mRng);
	if (!m.play || mEngine.play(seat, m.cells) != MoveOk) mEngine.draw(seat);
	afterChange();
}

void TileGame::turnTimeout()
{
	if (mEnded || mEngine.phase() != Engine::Playing) return;
	const int seat = mEngine.turn();
	// The last arrangement is played when it is valid; otherwise the tiles
	// go back and there are penalty tiles (one draw when nothing moved).
	if (mDraftTurn == mEngine.turnId() && !mDraft.empty()) {
		if (mEngine.play(seat, mDraft) != MoveOk) {
			if (mDraft != mEngine.cells()) mEngine.penalty(seat);
			else mEngine.draw(seat);
		}
	} else {
		mEngine.draw(seat);
	}
	afterChange();
}

} // namespace tilerummy
