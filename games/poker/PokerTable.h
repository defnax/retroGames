/*******************************************************************************
 * games/poker/PokerTable.h                                                    *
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

// The poker table as one seat sees it (layout in PokerTable.ui). Pure view:
// shows TableView states and emits what the player wants to do; PokerGame
// decides.

#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QPixmap>
#include <QTimer>
#include <QWidget>

#include "PokerProtocol.h"

namespace Ui { class PokerTable; }

namespace poker {

class PokerTable : public QWidget
{
	Q_OBJECT
public:
	explicit PokerTable(QWidget *parent = nullptr);
	~PokerTable() override;

	void setView(const TableView &view, bool isHost);
	void setEnded(const QString &reason);

signals:
	// what: "fold", "check", "call", "raise" (amount = total bet), "allin"
	void act(const QString &what, int amount);
	void newGame();

private:
	void send(const QString &what, int amount = 0);
	void refreshActions();
	void refreshInfo();
	void refreshResult();
	void setRaise(int amount);
	void updateClock();
	void playSounds(const TableView &view, bool turnArrived);
	void addLog(const QString &text, bool strong = false);
	QPixmap avatarFor(const PlayerView &player);
	QString nameOf(int seat) const;

	Ui::PokerTable *ui;
	TableView mView;
	bool mHost = false;
	bool mEnded = false;
	bool mPending = false;
	bool mSyncing = false;   // slider <-> spin box
	int mDeadlineMs = 0;
	QElapsedTimer mDeadlineClock;
	QTimer mClock;
	QHash<QString, QPixmap> mAvatars;
};

} // namespace poker
