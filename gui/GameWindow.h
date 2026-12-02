/*******************************************************************************
 * gui/GameWindow.h                                                            *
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

// Top-level window of one table: the waiting room, then the game's widget.
// Deletes itself when closed; the GameSession notices through destroyed().

#pragma once

#include <QIcon>
#include <QPixmap>
#include <QTimer>
#include <QVector>
#include <QWidget>

namespace Ui { class GameWindow; }

// One line of the waiting room.
struct GameSeatRow
{
	enum Tone { Neutral, Host, Good, Pending, Problem };
	QString name;
	QString state;
	QPixmap avatar;
	Tone tone = Neutral;
	bool you = false;
};

class GameWindow : public QWidget
{
	Q_OBJECT
public:
	explicit GameWindow(QWidget *parent = nullptr);
	~GameWindow() override;

	void setTitle(const QString &title);
	void setSeats(const QVector<GameSeatRow> &rows);
	void setGameIcon(const QIcon &icon);
	void setWaitingText(const QString &text);
	void setStartVisible(bool visible);
	void setStartEnabled(bool enabled);
	void setGameWidget(QWidget *widget);
	void setStatus(const QString &text);
	// While active, closing the window asks for confirmation.
	void setActive(bool active);
	void setEnded(const QString &reason);

signals:
	void startClicked();
	// "Debug…" button (only shown when enabled in Settings): open the debug
	// window of this table.
	void debugClicked();
	// The user closed the window (it deletes itself right after).
	void closing();

protected:
	void closeEvent(QCloseEvent *event) override;
	void changeEvent(QEvent *event) override;

private:
	void animateWaiting();

	Ui::GameWindow *ui;
	bool mActive = true;
	bool mHasGame = false;
	QString mWaitingText;
	int mDots = 0;
	QTimer mDotsTimer;
};
