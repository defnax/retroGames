/*******************************************************************************
 * games/rummy/RummyGame.h                                                     *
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

// One table of Rummy.
//   Host:  runs the Engine, the bots (one visible step at a time) and the
//          turn clock; validates every action, sends each seat its view.
//   Guest: forwards actions to the host and shows the views.

#pragma once

#include <QPointer>
#include <QTimer>

#include "core/GameModule.h"
#include "RummyEngine.h"

namespace rummy {

class RummyTable;

class RummyGame : public GameInstance
{
	Q_OBJECT
public:
	RummyGame(GameSessionApi *api, QObject *parent);

	QWidget *createWidget(QWidget *parent) override;
	void start() override;
	void receive(int fromSeat, const QJsonObject &message) override;
	void seatsChanged() override;
	void sessionEnded(const QString &reason) override;
	// Only this seat gets them: left out of the state hash of the debug window.
	QStringList debugPrivateKeys() const override
	{ return {QStringLiteral("taken")}; }

private:
	void localAction(const QJsonObject &action);
	void hostAction(int seat, const QJsonObject &action);
	void afterChange(bool resetClock);
	void schedule(bool resetClock);
	void broadcast();
	void sendState(int seat, const std::vector<Event> &events);
	bool botStep(int seat);
	void botTurn();
	void turnTimeout();
	void startNext();
	bool isBotSeat(int seat) const;
	int deadlineLeft() const;

	QPointer<RummyTable> mTable;
	bool mEnded = false;
	bool mStarted = false;
	Engine mEngine;
	std::mt19937 mRng;
	quint32 mSeq = 0;
	QTimer mBotTimer;
	QTimer mTurnTimer;
	QTimer mNextRoundTimer;

	quint32 mLastSeq = 0;
	QTimer mSyncTimer;
};

} // namespace rummy
