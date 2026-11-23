/*******************************************************************************
 * games/hearts/HeartsTable.h                                                  *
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

// The Hearts table as one seat sees it. Pure view: shows TableView states,
// emits what the player wants to do; HeartsGame decides.

#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QMap>
#include <QSet>
#include <QTimer>
#include <QWidget>

#include "HeartsProtocol.h"

namespace Ui { class HeartsTable; }

namespace hearts {

class HeartsOpponent;

class HeartsTable : public QWidget
{
	Q_OBJECT
public:
	explicit HeartsTable(QWidget *parent = nullptr);
	~HeartsTable() override;

	void setView(const TableView &view, bool isHost);
	void setEnded(const QString &reason);

signals:
	void passCards(const QVector<int> &cards);
	void playCard(int card);
	void nextHand();

private:
	void cardClicked(int card);
	void updateHand();
	void updateCenter();
	void updateOpponents();
	void updateScores();
	void updateCountdown();
	void playSounds(const TableView &view, bool turnArrived);
	void openAppearance();
	void addLog(const QString &text);
	QPixmap avatarFor(const PlayerView &player);
	QString nameOf(int seat) const;

	Ui::HeartsTable *ui;
	TableView mView;
	bool mHost = false;
	bool mEnded = false;
	bool mPending = false;
	QSet<int> mSelected;          // cards chosen to pass
	int mDeadlineMs = 0;
	QElapsedTimer mDeadlineClock;
	QTimer mCountdown;
	QHash<QString, QPixmap> mAvatars;
};

} // namespace hearts
