/*******************************************************************************
 * games/tilerummy/TileWidgets.h                                               *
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

// Painted widgets of the Tile Rummy table (promoted in TileTable.ui).
//
// TileArena: the table grid and your rack in one widget, so tiles can be
// dragged freely between them:
//   - drag a tile of your rack onto the table, or back while it is yours;
//   - after your initial meld, drag tiles of the table around (Shift + drag
//     moves a whole set);
//   - dropping on a tile pushes the row to the right to make room;
//   - you can sort your rack at any time, also while others play.
// Sets with a mistake get a red frame, new valid sets a green one.
//
// TileOpponent: avatar, name, number of tiles, score and turn clock of one
// other player.

#pragma once

#include <QColor>
#include <QPixmap>
#include <QSet>
#include <QTimer>
#include <QVector>
#include <QWidget>

#include "TileEngine.h"

class QPainter;

namespace tilerummy {

void paintTile(QPainter &p, const QRectF &rect, int tile, bool dim = false);
QColor tileColor(int tile);

class TileArena : public QWidget
{
	Q_OBJECT
public:
	explicit TileArena(QWidget *parent = nullptr);

	// table: the cells of the table; rack: the tiles you own; newTurn: the
	// turn changed, so your arrangement of the table starts again from table.
	void setState(const std::vector<int> &table, const QVector<int> &rack, bool myTurn, bool editable,
	              bool melded, bool newTurn, const QSet<int> &lastPlaced);
	// The table as the player to move arranges it right now (others' turn).
	void setDraft(const std::vector<int> &cells);
	void setEditable(bool editable);
	void resetTurn();                 // everything back as at the start of the turn
	void sortRack(bool byColor);

	std::vector<int> cells() const { return mCells; }
	std::vector<int> baseCells() const { return mBase; }
	std::vector<int> rackTiles() const;   // all your tiles (rack + placed)
	int placedCount() const;

	QSize sizeHint() const override { return QSize(980, 560); }
	QSize minimumSizeHint() const override { return QSize(620, 380); }

signals:
	void changed();                   // the player moved tiles on the table
	void picked();
	void dropped(bool onTable);

protected:
	void paintEvent(QPaintEvent *) override;
	void resizeEvent(QResizeEvent *) override;
	void mousePressEvent(QMouseEvent *) override;
	void mouseMoveEvent(QMouseEvent *) override;
	void mouseReleaseEvent(QMouseEvent *) override;

private:
	enum Area { None, Board, Rack };
	struct Hit { Area area = None; int cell = -1; };

	void layout();
	void syncRack();
	int rackRows() const;
	QRectF cellRect(Area area, int cell) const;
	Hit hitAt(const QPointF &pos) const;
	bool canMoveFromBoard(int tile) const;
	bool dropOnBoard(int cell);
	bool dropOnRack(int cell);
	void cancelDrag();
	void paintBoard(QPainter &p);
	void paintRack(QPainter &p);

	std::vector<int> mBase;           // the table at the start of the turn
	std::vector<int> mCells;          // the table as shown / being arranged
	QVector<int> mRackCells;          // your rack arrangement, -1 = empty
	QSet<int> mOwned;                 // tiles you own
	QSet<int> mLastPlaced;
	bool mMyTurn = false, mEditable = false, mMelded = false;

	// Drag
	QVector<int> mDrag;               // tiles being dragged (left to right)
	QVector<int> mDragFromCells;
	Area mDragFrom = None;
	QPointF mDragPos, mDragOffset;
	Hit mHover;

	// Geometry
	qreal mTileW = 30, mTileH = 40;
	QRectF mBoardRect, mRackRect;
};

class TileOpponent : public QWidget
{
	Q_OBJECT
public:
	explicit TileOpponent(QWidget *parent = nullptr);
	void setPlayer(const QString &name, const QPixmap &avatar, int tiles, int score, bool melded,
	               bool turn, double clock, bool connected);
	void clearPlayer();
	QSize sizeHint() const override { return QSize(230, 64); }
	QSize minimumSizeHint() const override { return QSize(170, 58); }

protected:
	void paintEvent(QPaintEvent *) override;

private:
	bool mPresent = false;
	QString mName;
	QPixmap mAvatar;
	int mTiles = 0, mScore = 0;
	bool mMelded = false, mTurn = false, mConnected = true;
	double mClock = -1;
};

} // namespace tilerummy
