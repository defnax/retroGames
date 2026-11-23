/*******************************************************************************
 * games/tilerummy/TileTable.h                                                 *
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

// The Tile Rummy table as one seat sees it (layout in TileTable.ui). Pure
// view: shows TableView states, lets the player arrange tiles in the arena
// and emits what the player wants to do; TileGame decides.

#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QPixmap>
#include <QTimer>
#include <QWidget>

#include "TileProtocol.h"

namespace Ui { class TileTable; }

namespace tilerummy {

class TileOpponent;

class TileTable : public QWidget
{
	Q_OBJECT
public:
	explicit TileTable(QWidget *parent = nullptr);
	~TileTable() override;

	void setView(const TableView &view, bool isHost);
	void setDraft(int turnId, const std::vector<int> &cells);
	void setEnded(const QString &reason);

signals:
	void playTable(int turnId, const std::vector<int> &cells);
	void drawTile(int turnId);
	void draftTable(int turnId, const std::vector<int> &cells);
	void nextRound();

private:
	void done();
	void arenaChanged();
	void refreshActions();
	void refreshPlayers();
	void refreshInfo();
	void refreshResult();
	void updateClock();
	void playSounds(const TableView &view, bool turnArrived);
	void addLog(const QString &text, bool strong = false);
	QPixmap avatarFor(const PlayerView &player);
	QString nameOf(int seat) const;

	Ui::TileTable *ui;
	QVector<TileOpponent *> mOpponents;
	TableView mView;
	bool mHost = false;
	bool mEnded = false;
	bool mPending = false;
	int mShownTurn = -1;
	QString mError;
	int mDeadlineMs = 0;
	QElapsedTimer mDeadlineClock;
	QTimer mClock;
	QTimer mDraftTimer;
	QHash<QString, QPixmap> mAvatars;
};

} // namespace tilerummy
