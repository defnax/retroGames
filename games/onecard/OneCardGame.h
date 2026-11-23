/*******************************************************************************
 * games/onecard/OneCardGame.h                                                 *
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

// One table of One Card.
//   Host:  runs the Engine, the bots and the turn clock; validates every
//          action and sends each seat its own view.
//   Guest: forwards the player's actions to the host and shows the views.

#pragma once

#include <QPointer>
#include <QTimer>

#include "core/GameModule.h"
#include "OneCardBot.h"
#include "OneCardEngine.h"

namespace onecard {

class OneCardTable;

class OneCardGame : public GameInstance
{
	Q_OBJECT
public:
	OneCardGame(GameSessionApi *api, QObject *parent);

	QWidget *createWidget(QWidget *parent) override;
	void start() override;
	void receive(int fromSeat, const QJsonObject &message) override;
	void seatsChanged() override;
	void sessionEnded(const QString &reason) override;

private:
	void localAction(const QJsonObject &action);

	// Host side
	void hostAction(int seat, const QJsonObject &action);
	void afterChange(bool turnAction);
	void scheduleTurn(bool resetClock);
	void broadcast();
	void sendState(int seat, const std::vector<Event> &events);
	void botTurn();
	void turnTimeout();
	void maybeBotCatch();
	void botCatch();
	void startNextRound();
	bool isBotSeat(int seat) const;
	int deadlineLeft() const;
	int randomMs(int from, int to);

	QPointer<OneCardTable> mTable;
	bool mEnded = false;

	Engine mEngine;
	Bot mBot{75};
	std::mt19937 mRng;
	quint32 mSeq = 0;
	QTimer mBotTimer;
	QTimer mTurnTimer;
	QTimer mNextRoundTimer;
	QTimer mCatchTimer;
	int mCatchTarget = -1;
	int mCatchBy = -1;
	int mCatchRolledFor = -1;   // vulnerable seat the bots already decided about

	// Guest side
	quint32 mLastSeq = 0;
	QTimer mSyncTimer;
};

} // namespace onecard
