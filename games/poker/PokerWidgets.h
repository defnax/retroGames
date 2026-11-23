/*******************************************************************************
 * games/poker/PokerWidgets.h                                                  *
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

// The painted Hold'em table (promoted in PokerTable.ui). Two layouts, chosen
// in the "Table…" dialog (PokerStyle.h):
//   - PokerTH (default): a full table cloth with a top bar (total, bets,
//     street, hand), PokerTH-like seat boxes (avatar and cards on top, name
//     and chips below, action label on the cards), SB/BB/dealer pucks, on
//     the green of PokerTH's default table.
//   - Classic: a dark room, an oval table with a wooden rail and the felt
//     chosen in the Appearance dialog.
// Up to ten seats around the table (you at the bottom), the board and the
// pot in the middle.

#pragma once

#include <QPixmap>
#include <QTimer>
#include <QVector>
#include <QWidget>

#include "PokerProtocol.h"
#include "PokerStyle.h"

namespace poker {

class PokerTableView : public QWidget
{
	Q_OBJECT
public:
	explicit PokerTableView(QWidget *parent = nullptr);

	void setView(const TableView &view, const QVector<QPixmap> &avatars, const QStringList &names);
	// Remaining part (1..0) of the clock of the player to act, -1: none.
	void setClock(double fraction);
	void clear();
	// Reads tableLook() again (after the "Table…" dialog).
	void reloadLook();

	QSize sizeHint() const override { return QSize(900, 600); }
	QSize minimumSizeHint() const override { return QSize(560, 400); }

protected:
	void paintEvent(QPaintEvent *) override;
	void resizeEvent(QResizeEvent *) override;

private:
	struct Geometry {
		QPointF center;
		qreal rx = 0, ry = 0;     // felt ellipse
		qreal rail = 0;
		qreal boxW = 0, boxH = 0;
		qreal cardW = 0;          // small cards next to the seats
		qreal boardW = 0;         // board cards
		qreal topBar = 0;         // PokerTH layout
		qreal line = 0;
	};
	bool flat() const { return mLook.layout == TableLook::PokerTH; }
	void layout();
	// PokerTH layout
	void paintFlatBackground(QPainter &p);
	QPixmap pokerThCloth(int w, int h) const;
	void paintFlatTopBar(QPainter &p);
	void paintFlatSeat(QPainter &p, int seat, const QPointF &pos);
	void paintFlatBet(QPainter &p, int seat, const QPointF &pos);
	void paintPucks(QPainter &p, int seat, const QPointF &pos);
	void paintPuck(QPainter &p, const QRectF &r, const QColor &color, const QString &text);
	QRectF seatBox(const QPointF &pos) const;
	QPointF seatPoint(int displayIndex) const;
	int seatOfDisplay(int displayIndex) const;
	void paintRoom(QPainter &p);
	void paintTableTop(QPainter &p);
	void paintBoard(QPainter &p);
	void paintSeat(QPainter &p, int seat, const QPointF &pos);
	void paintSeatCards(QPainter &p, int seat, const QPointF &pos);
	void paintBet(QPainter &p, int seat, const QPointF &pos);
	void paintDealer(QPainter &p, const QPointF &pos);
	void paintChipStack(QPainter &p, const QPointF &bottom, int amount, qreal size);

	TableView mView;
	TableLook mLook;
	QPixmap mBackground;            // PokerTH layout: cloth at widget size (cached)
	QVector<QPixmap> mAvatars;
	QStringList mNames;
	double mClock = -1;
	Geometry mG;
	QVector<QPointF> mSeatPoints;   // display index -> centre of the seat box
	QTimer mPulse;
	int mPulsePhase = 0;
};

} // namespace poker
