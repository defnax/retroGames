/*******************************************************************************
 * games/onecard/OneCardTable.h                                                *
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

// The One Card table as one seat sees it. Pure view: it shows TableView
// states and emits what the player wants to do; OneCardGame decides.

#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QPixmap>
#include <QMap>
#include <QTimer>
#include <QWidget>

#include "OneCardProtocol.h"

namespace Ui { class OneCardTable; }

namespace onecard {

class OpponentWidget;
class OneCardSound;

class OneCardTable : public QWidget
{
	Q_OBJECT
public:
	explicit OneCardTable(QWidget *parent = nullptr);
	~OneCardTable() override;

	void setView(const TableView &view, bool isHost);
	void setWaiting(const QString &text);
	void setEnded(const QString &reason);

signals:
	void playCard(int cardId, int color);
	void drawCard();
	void passTurn();
	void callOne();
	void catchPlayer(int seat);
	void nextRound();

private:
	void cardClicked(int cardId);
	void updateOpponents();
	void updateResult();
	void updateCountdown();
	void addLog(const QString &text);
	void lockInput();
	void playSounds(const TableView &view, bool turnArrived);
	QPixmap avatarFor(const PlayerView &player);

	Ui::OneCardTable *ui;
	TableView mView;
	bool mHost = false;
	bool mEnded = false;
	bool mPending = false;       // action sent, waiting for the next state
	int mDeadlineMs = 0;
	QElapsedTimer mDeadlineClock;
	QTimer mCountdown;
	QMap<OpponentWidget *, int> mSeatOf;
	OneCardSound *mSound = nullptr;
	QHash<QString, QPixmap> mAvatars; // by gxs id, "" = bot
};

} // namespace onecard
