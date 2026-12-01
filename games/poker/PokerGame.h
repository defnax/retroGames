/*******************************************************************************
 * games/poker/PokerGame.h                                                     *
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

// One Texas Hold'em tournament.
//   Host:  runs the Engine, the bots and the turn clock (too slow: check or
//          fold); deals the next hand after a short pause; sends each seat
//          its own view (only its own hole cards).
//   Guest: forwards actions to the host and shows the views.

#pragma once

#include <QPointer>
#include <QTimer>

#include "core/GameModule.h"
#include "PokerEngine.h"

namespace poker {

class PokerTable;

class PokerGame : public GameInstance
{
	Q_OBJECT
public:
	PokerGame(GameSessionApi *api, QObject *parent);

	QWidget *createWidget(QWidget *parent) override;
	void start() override;
	void receive(int fromSeat, const QJsonObject &message) override;
	void seatsChanged() override;
	void sessionEnded(const QString &reason) override;
	// Only this seat gets them: left out of the state hash of the debug window.
	QStringList debugPrivateKeys() const override
	{ return {QStringLiteral("hole"), QStringLiteral("players.cards"), QStringLiteral("players.hv")}; }

private:
	void localAction(const QJsonObject &action);
	void hostAction(int seat, const QJsonObject &action);
	bool apply(int seat, const QString &what, int amount);
	void afterChange(bool resetClock);
	void schedule(bool resetClock);
	void broadcast();
	void sendState(int seat, const std::vector<Event> &events);
	void botTurn();
	void turnTimeout();
	void nextHand();
	bool isBotSeat(int seat) const;
	int deadlineLeft() const;

	QPointer<PokerTable> mTable;
	bool mEnded = false;
	bool mStarted = false;
	Engine mEngine;
	std::mt19937 mRng;
	quint32 mSeq = 0;
	QTimer mBotTimer;
	QTimer mTurnTimer;
	QTimer mNextHandTimer;

	quint32 mLastSeq = 0;
	QTimer mSyncTimer;
};

} // namespace poker
