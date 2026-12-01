/*******************************************************************************
 * gui/GameTableDebugDialog.h                                                  *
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

// The debug window of one table (layout in GameTableDebugDialog.ui), opened
// with the "Debug…" button of the table window. The counterpart of the
// per-game debug window of RetroChess:
//   State  – sequence number and hash of the state this seat shows, and the
//            state itself. Seats at the same sequence number must show the
//            same hash (see GameDebug::sharedState());
//   Events – the packets, notes and states of this table only;
//   Seats  – every seat with its identity, tunnel and connection.
// "Copy report" / "Save report" put all of it in one text.
//
// GameDebugDialog is the window for all tables and all tunnels.

#pragma once

#include <QDialog>
#include <QPointer>
#include <QTimer>

#include "core/GameDebug.h"

class GameSession;
class QTreeWidgetItem;
namespace Ui { class GameTableDebugDialog; }

class GameTableDebugDialog : public QDialog
{
	Q_OBJECT
public:
	GameTableDebugDialog(GameSession *session, QWidget *parent);
	~GameTableDebugDialog() override;

private:
	bool belongsToTable(const GameDebugEntry &entry) const;
	void addEntry(const GameDebugEntry &entry);
	void applyFilter(QTreeWidgetItem *item) const;
	void applyFilterAll();
	void refreshHeader();
	void refreshState();
	void refreshSeats();
	QString gameName() const;
	QString roleText() const;
	QString stateLine() const;
	QString report() const;
	void saveReport();

	Ui::GameTableDebugDialog *ui;
	QPointer<GameSession> mSession;
	QString mTable;   // short session id, as in GameDebugEntry::table
	QTimer mRefresh;
};
