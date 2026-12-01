/*******************************************************************************
 * games/tilerummy/TileGame.h                                                  *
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

// One Tile Rummy table.
//   Host:  runs the Engine, the bots and the turn clock; relays the table
//          while the player to move rearranges it ("draft"); when time runs
//          out it plays the last valid draft, or puts everything back and
//          gives 3 penalty tiles (only 1 draw when nothing was touched).
//   Guest: forwards actions to the host and shows the views.

#pragma once

#include <QPointer>
#include <QTimer>

#include "core/GameModule.h"
#include "TileEngine.h"

namespace tilerummy {

class TileTable;

class TileGame : public GameInstance
{
	Q_OBJECT
public:
	TileGame(GameSessionApi *api, QObject *parent);

	QWidget *createWidget(QWidget *parent) override;
	void start() override;
	void receive(int fromSeat, const QJsonObject &message) override;
	void seatsChanged() override;
	void sessionEnded(const QString &reason) override;
	// Only this seat gets them: left out of the state hash of the debug window.
	QStringList debugPrivateKeys() const override
	{ return {QStringLiteral("rack")}; }

private:
	void localAction(const QJsonObject &action);
	void hostAction(int seat, const QJsonObject &action);
	void relayDraft(int fromSeat, const std::vector<int> &cells);
	void afterChange();
	void schedule();
	void broadcast();
	void sendState(int seat, const std::vector<Event> &events, int error = MoveOk);
	void botTurn();
	void turnTimeout();
	bool isBotSeat(int seat) const;
	int deadlineLeft() const;

	QPointer<TileTable> mTable;
	bool mEnded = false;
	bool mStarted = false;
	Engine mEngine;
	std::mt19937 mRng;
	quint32 mSeq = 0;
	QTimer mBotTimer;
	QTimer mTurnTimer;
	QTimer mNextRoundTimer;
	std::vector<int> mDraft;     // last table shown by the player to move
	int mDraftTurn = -1;

	quint32 mLastSeq = 0;
	QTimer mSyncTimer;
};

} // namespace tilerummy
