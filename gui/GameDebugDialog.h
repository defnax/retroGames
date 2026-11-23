/*******************************************************************************
 * gui/GameDebugDialog.h                                                       *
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

// The debug window of RetroGames (layout in GameDebugDialog.ui):
//   Traffic – every packet in / out / dropped (with the reason), tunnel
//             changes and table decisions, from GameDebug;
//   Tunnels – all GXS tunnels of this RetroShare with their status;
//   Tables  – the tables and invitations of RetroGames, seat by seat.
// One window, opened from the "Debug…" button of the RetroGames page.

#pragma once

#include <QDialog>
#include <QTimer>

#include "core/GameDebug.h"

class QTreeWidgetItem;
namespace Ui { class GameDebugDialog; }

class GameDebugDialog : public QDialog
{
	Q_OBJECT
public:
	static void showDialog(QWidget *parent);
	~GameDebugDialog() override;

private:
	explicit GameDebugDialog(QWidget *parent);
	void addEntry(const GameDebugEntry &entry);
	void applyFilter(QTreeWidgetItem *item) const;
	void applyFilterAll();
	void refreshTunnels();
	void refreshTables();
	void refreshSummary();
	void copyAll();

	Ui::GameDebugDialog *ui;
	QTimer mRefresh;
	int mIn = 0, mOut = 0, mDropped = 0;
};
