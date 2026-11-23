/*******************************************************************************
 * games/rummy/RummyTable.h                                                    *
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

// The Rummy table as one seat sees it. Pure view: shows TableView states
// and emits what the player wants to do; RummyGame decides.
//
// How to play on it: click the deck or the discard pile to draw; click cards
// to select them; "Meld" puts a valid selection down; with one card selected
// the melds it fits on glow – click one to lay it off; "Discard" (or a
// double-click on a card, or a click on the discard pile) ends the turn.

#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QPixmap>
#include <QSet>
#include <QTimer>
#include <QWidget>

#include "RummyProtocol.h"

namespace Ui { class RummyTable; }

namespace rummy {

class RummyTable : public QWidget
{
	Q_OBJECT
public:
	explicit RummyTable(QWidget *parent = nullptr);
	~RummyTable() override;

	void setView(const TableView &view, bool isHost);
	void setEnded(const QString &reason);

signals:
	void drawCard(bool fromDiscard);
	void meldCards(const QVector<int> &cards);
	void layOff(int card, int meld);
	void discardCard(int card);
	void nextRound();

private:
	void cardClicked(int card);
	void tryDiscard(int card);
	void refresh();          // hand, piles, melds, buttons from mView + selection
	void updateOpponents();
	void updateScores();
	void updateCountdown();
	void playSounds(const TableView &view, bool turnArrived);
	void addLog(const QString &text);
	void lock();
	bool canDiscard(int card) const;
	QVector<int> sortedHand() const;
	QPixmap avatarFor(const PlayerView &player);
	QString nameOf(int seat) const;

	Ui::RummyTable *ui;
	TableView mView;
	bool mHost = false;
	bool mEnded = false;
	bool mPending = false;
	bool mSortByRank = false;
	QSet<int> mSelected;
	QSet<int> mNewCards;      // drawn this turn, badged in the hand
	int mDeadlineMs = 0;
	QElapsedTimer mDeadlineClock;
	QTimer mCountdown;
	QHash<QString, QPixmap> mAvatars;
};

} // namespace rummy
