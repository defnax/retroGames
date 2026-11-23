/*******************************************************************************
 * games/tilerummy/TileWidgets.cpp                                             *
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

#include "TileWidgets.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QtMath>

#include <algorithm>
#include <cmath>

namespace tilerummy {

namespace {
constexpr int kRackCols = 18;
constexpr int kMinRackRows = 2;
constexpr qreal kAspect = 1.38;       // tile height / width
constexpr qreal kRackScale = 1.1;     // rack tiles are a little bigger
const QColor kGold(255, 206, 84);

QRectF unite(const QRectF &a, const QRectF &b) { return a.isNull() ? b : a.united(b); }
}

QColor tileColor(int tile)
{
	if (tile == 104) return QColor(208, 49, 45);
	if (tile == 105) return QColor(27, 27, 27);
	switch (colorOf(tile)) {
	case Black: return QColor(27, 27, 27);
	case Red: return QColor(208, 49, 45);
	case Blue: return QColor(31, 95, 191);
	case Orange: return QColor(232, 139, 12);
	}
	return Qt::black;
}

void paintTile(QPainter &p, const QRectF &r, int tile, bool dim)
{
	p.save();
	p.setRenderHint(QPainter::Antialiasing);
	const qreal radius = r.width() * 0.14;
	// Shadow and the thickness of the tile
	p.setPen(Qt::NoPen);
	p.setBrush(QColor(0, 0, 0, 70));
	p.drawRoundedRect(r.translated(1, 2), radius, radius);
	p.setBrush(QColor(201, 176, 122));
	p.drawRoundedRect(r, radius, radius);
	const QRectF face = r.adjusted(0, 0, 0, -r.height() * 0.06);
	QLinearGradient g(face.topLeft(), face.bottomLeft());
	g.setColorAt(0, QColor(255, 253, 245));
	g.setColorAt(1, QColor(241, 230, 204));
	p.setPen(QPen(QColor(0, 0, 0, 45), 1));
	p.setBrush(g);
	p.drawRoundedRect(face, radius, radius);

	const QColor color = tileColor(tile);
	if (isJoker(tile)) {
		// A smiling face
		const qreal d = std::min(face.width(), face.height()) * 0.62;
		const QRectF head(face.center().x() - d / 2, face.top() + face.height() * 0.42 - d / 2, d, d);
		p.setPen(QPen(color, std::max<qreal>(1.2, d * 0.09)));
		p.setBrush(Qt::NoBrush);
		p.drawEllipse(head);
		p.setPen(Qt::NoPen);
		p.setBrush(color);
		const qreal eye = d * 0.13;
		p.drawEllipse(QRectF(head.left() + d * 0.27, head.top() + d * 0.3, eye, eye));
		p.drawEllipse(QRectF(head.right() - d * 0.27 - eye, head.top() + d * 0.3, eye, eye));
		p.setPen(QPen(color, std::max<qreal>(1.2, d * 0.08), Qt::SolidLine, Qt::RoundCap));
		p.setBrush(Qt::NoBrush);
		p.drawArc(head.adjusted(d * 0.24, d * 0.22, -d * 0.24, -d * 0.2), -20 * 16, -140 * 16);
		QFont f = p.font();
		f.setPixelSize(std::max(7, int(face.height() * 0.13)));
		f.setBold(true);
		p.setFont(f);
		p.setPen(color);
		p.drawText(QRectF(face.left(), face.top() + face.height() * 0.76, face.width(), face.height() * 0.2),
		           Qt::AlignCenter, QStringLiteral("J"));
	} else {
		QFont f = p.font();
		f.setPixelSize(std::max(8, int(face.height() * 0.44)));
		f.setBold(true);
		p.setFont(f);
		p.setPen(color);
		p.drawText(QRectF(face.left(), face.top() + face.height() * 0.06, face.width(), face.height() * 0.6),
		           Qt::AlignCenter, QString::number(numberOf(tile)));
		// The little ring under the number
		const qreal ring = face.width() * 0.16;
		p.setPen(QPen(color, std::max<qreal>(1.0, face.width() * 0.05)));
		p.setBrush(Qt::NoBrush);
		p.drawEllipse(QPointF(face.center().x(), face.top() + face.height() * 0.8), ring / 2, ring / 2);
	}
	if (dim) {
		p.setPen(Qt::NoPen);
		p.setBrush(QColor(0, 0, 0, 90));
		p.drawRoundedRect(r, radius, radius);
	}
	p.restore();
}

/* ------------------------------------------------------------------------ */
/* Arena                                                                     */

TileArena::TileArena(QWidget *parent)
    : QWidget(parent)
{
	setAttribute(Qt::WA_OpaquePaintEvent);
	setMouseTracking(true);
	mBase.assign(kCells, -1);
	mCells.assign(kCells, -1);
	mRackCells.fill(-1, kMinRackRows * kRackCols);
}

std::vector<int> TileArena::rackTiles() const
{
	std::vector<int> out;
	for (int t : mOwned) out.push_back(t);
	std::sort(out.begin(), out.end());
	return out;
}

int TileArena::placedCount() const
{
	QSet<int> base;
	for (int t : mBase) if (t >= 0) base.insert(t);
	int n = 0;
	for (int t : mCells) if (t >= 0 && !base.contains(t)) ++n;
	return n;
}

void TileArena::setState(const std::vector<int> &table, const QVector<int> &rack, bool myTurn, bool editable,
                         bool melded, bool newTurn, const QSet<int> &lastPlaced)
{
	if (!mDrag.isEmpty() && (newTurn || !myTurn || !editable)) cancelDrag();
	mOwned.clear();
	for (int t : rack) mOwned.insert(t);
	mLastPlaced = lastPlaced;
	mMyTurn = myTurn;
	mEditable = editable;
	mMelded = melded;
	if (!myTurn || newTurn || int(mBase.size()) != kCells || mBase != table) {
		mBase = table;
		mCells = table;
	}
	syncRack();
	update();
}

void TileArena::setDraft(const std::vector<int> &cells)
{
	if (mMyTurn || int(cells.size()) != kCells) return;
	mCells = cells;
	update();
}

void TileArena::setEditable(bool editable)
{
	if (!editable && !mDrag.isEmpty() && mDragFrom == Board) cancelDrag();
	mEditable = editable;
	update();
}

void TileArena::resetTurn()
{
	cancelDrag();
	mCells = mBase;
	syncRack();
	emit changed();
	update();
}

void TileArena::sortRack(bool byColor)
{
	cancelDrag();
	QVector<int> tiles;
	for (int t : mRackCells) if (t >= 0) tiles.push_back(t);
	std::sort(tiles.begin(), tiles.end(), [byColor](int a, int b) {
		if (isJoker(a) != isJoker(b)) return isJoker(b);
		if (isJoker(a)) return a < b;
		if (byColor && colorOf(a) != colorOf(b)) return colorOf(a) < colorOf(b);
		if (numberOf(a) != numberOf(b)) return numberOf(a) < numberOf(b);
		return colorOf(a) < colorOf(b);
	});
	mRackCells.fill(-1);
	for (int i = 0; i < tiles.size(); ++i) mRackCells[i] = tiles[i];
	syncRack();
	update();
}

// Your tiles not on the table are on the rack, each exactly once.
void TileArena::syncRack()
{
	QSet<int> onBoard;
	for (int t : mCells) if (t >= 0) onBoard.insert(t);
	for (int t : mDrag) onBoard.insert(t);   // in the hand right now
	QSet<int> inRack;
	for (int &t : mRackCells) {
		if (t >= 0 && (!mOwned.contains(t) || onBoard.contains(t) || inRack.contains(t))) t = -1;
		if (t >= 0) inRack.insert(t);
	}
	std::vector<int> missing;
	for (int t : mOwned) if (!onBoard.contains(t) && !inRack.contains(t)) missing.push_back(t);
	std::sort(missing.begin(), missing.end());
	const int rowsBefore = rackRows();
	for (int t : missing) {
		int free = int(mRackCells.indexOf(-1));
		if (free < 0) {
			free = mRackCells.size();
			for (int i = 0; i < kRackCols; ++i) mRackCells.push_back(-1);
		}
		mRackCells[free] = t;
	}
	// Keep one free slot, drop empty rows at the end.
	if (!mRackCells.contains(-1)) for (int i = 0; i < kRackCols; ++i) mRackCells.push_back(-1);
	while (mRackCells.size() > kMinRackRows * kRackCols) {
		bool empty = true;
		for (int i = mRackCells.size() - kRackCols; i < mRackCells.size(); ++i) if (mRackCells[i] >= 0) empty = false;
		if (!empty) break;
		mRackCells.resize(mRackCells.size() - kRackCols);
	}
	if (rackRows() != rowsBefore) layout();
}

int TileArena::rackRows() const
{
	return std::max(kMinRackRows, int((mRackCells.size() + kRackCols - 1) / kRackCols));
}

/* ------------------------------------------------------------------------ */
/* Geometry                                                                  */

void TileArena::resizeEvent(QResizeEvent *)
{
	layout();
}

void TileArena::layout()
{
	const qreal W = width(), H = height(), m = 8, gap = 12;
	const int rows = rackRows();
	const qreal byW = (W - 2 * m - 24) / std::max<qreal>(kCols, kRackCols * kRackScale);
	const qreal byH = (H - 2 * m - gap - 16 - 20 - rows * 4) / (kAspect * (kRows + rows * kRackScale));
	const qreal s = std::max<qreal>(12, std::min<qreal>(std::min(byW, byH), 60));
	mTileW = s;
	mTileH = s * kAspect;
	const qreal boardW = kCols * s + 16, boardH = kRows * mTileH + 16;
	const qreal rs = s * kRackScale, rh = rs * kAspect;
	const qreal rackW = kRackCols * rs + 24, rackH = rows * (rh + 4) + 20;
	const qreal used = boardH + gap + rackH;
	const qreal top = std::max<qreal>(m, (H - used) / 2);
	mBoardRect = QRectF((W - boardW) / 2, top, boardW, boardH);
	mRackRect = QRectF((W - rackW) / 2, mBoardRect.bottom() + gap, rackW, rackH);
	update();
}

QRectF TileArena::cellRect(Area area, int cell) const
{
	if (area == Board) {
		const int r = cell / kCols, c = cell % kCols;
		return QRectF(mBoardRect.left() + 8 + c * mTileW + 1, mBoardRect.top() + 8 + r * mTileH + 1,
		              mTileW - 2, mTileH - 2);
	}
	const qreal rs = mTileW * kRackScale, rh = rs * kAspect;
	const int r = cell / kRackCols, c = cell % kRackCols;
	return QRectF(mRackRect.left() + 12 + c * rs + 1, mRackRect.top() + 8 + r * (rh + 4) + 1, rs - 2, rh - 2);
}

TileArena::Hit TileArena::hitAt(const QPointF &pos) const
{
	Hit h;
	const QRectF grid = mBoardRect.adjusted(8, 8, -8, -8);
	if (grid.contains(pos)) {
		const int c = qBound(0, int((pos.x() - grid.left()) / mTileW), kCols - 1);
		const int r = qBound(0, int((pos.y() - grid.top()) / mTileH), kRows - 1);
		h.area = Board;
		h.cell = r * kCols + c;
		return h;
	}
	const qreal rs = mTileW * kRackScale, rh = rs * kAspect;
	const QRectF rack(mRackRect.left() + 12, mRackRect.top() + 8, kRackCols * rs, rackRows() * (rh + 4));
	if (rack.contains(pos)) {
		const int c = qBound(0, int((pos.x() - rack.left()) / rs), kRackCols - 1);
		const int r = qBound(0, int((pos.y() - rack.top()) / (rh + 4)), rackRows() - 1);
		h.area = Rack;
		h.cell = r * kRackCols + c;
	}
	return h;
}

/* ------------------------------------------------------------------------ */
/* Dragging                                                                  */

bool TileArena::canMoveFromBoard(int tile) const
{
	if (!mEditable || !mMyTurn) return false;
	if (mMelded) return true;
	return std::find(mBase.begin(), mBase.end(), tile) == mBase.end();   // only your new tiles
}

void TileArena::mousePressEvent(QMouseEvent *e)
{
	if (e->button() != Qt::LeftButton || !mDrag.isEmpty()) return;
	const QPointF pos = e->pos();
	const Hit h = hitAt(pos);
	if (h.area == Rack && h.cell < mRackCells.size() && mRackCells[h.cell] >= 0) {
		mDrag = { mRackCells[h.cell] };
		mDragFromCells = { h.cell };
		mDragFrom = Rack;
		mDragOffset = pos - cellRect(Rack, h.cell).topLeft();
		mRackCells[h.cell] = -1;
	} else if (h.area == Board && mCells[h.cell] >= 0 && canMoveFromBoard(mCells[h.cell])) {
		int from = h.cell, to = h.cell;
		if (e->modifiers() & Qt::ShiftModifier) {
			// The whole set this tile belongs to.
			const int row = h.cell / kCols;
			while (from % kCols > 0 && mCells[from - 1] >= 0) --from;
			while (to % kCols < kCols - 1 && mCells[to + 1] >= 0) ++to;
			for (int c = from; c <= to; ++c) if (!canMoveFromBoard(mCells[c])) from = to = h.cell;
			Q_UNUSED(row)
		}
		mDrag.clear();
		mDragFromCells.clear();
		for (int c = from; c <= to; ++c) {
			mDrag.push_back(mCells[c]);
			mDragFromCells.push_back(c);
			mCells[c] = -1;
		}
		mDragFrom = Board;
		mDragOffset = pos - cellRect(Board, from).topLeft();
	} else {
		return;
	}
	mDragPos = pos;
	mHover = Hit();
	emit picked();
	update();
}

void TileArena::mouseMoveEvent(QMouseEvent *e)
{
	if (mDrag.isEmpty()) return;
	mDragPos = e->pos();
	mHover = hitAt(mDragPos - mDragOffset + QPointF(mTileW / 2, mTileH / 2));
	update();
}

void TileArena::mouseReleaseEvent(QMouseEvent *e)
{
	if (e->button() != Qt::LeftButton || mDrag.isEmpty()) return;
	const Hit target = hitAt(QPointF(e->pos()) - mDragOffset + QPointF(mTileW / 2, mTileH / 2));
	const bool fromBoard = mDragFrom == Board;
	bool ok = false;
	if (target.area == Board) ok = dropOnBoard(target.cell);
	else if (target.area == Rack) ok = dropOnRack(target.cell);
	if (!ok) {
		cancelDrag();
		update();
		return;
	}
	mDrag.clear();
	mDragFromCells.clear();
	mDragFrom = None;
	mHover = Hit();
	syncRack();
	emit dropped(target.area == Board);
	if (fromBoard || target.area == Board) emit changed();
	update();
}

void TileArena::cancelDrag()
{
	if (mDrag.isEmpty()) return;
	for (int i = 0; i < mDrag.size(); ++i) {
		const int cell = mDragFromCells.value(i, -1);
		if (mDragFrom == Board && cell >= 0 && cell < kCells && mCells[cell] < 0) mCells[cell] = mDrag[i];
		else if (mDragFrom == Rack && cell >= 0 && cell < mRackCells.size() && mRackCells[cell] < 0) mRackCells[cell] = mDrag[i];
	}
	mDrag.clear();
	mDragFromCells.clear();
	mDragFrom = None;
	mHover = Hit();
	syncRack();
}

bool TileArena::dropOnBoard(int cell)
{
	if (!mEditable || !mMyTurn) return false;
	const int n = mDrag.size();
	const int row = cell / kCols, col = cell % kCols;
	if (n > 1) {
		if (col + n > kCols) return false;
		for (int i = 0; i < n; ++i) if (mCells[cell + i] >= 0) return false;
		for (int i = 0; i < n; ++i) mCells[cell + i] = mDrag[i];
		return true;
	}
	if (mCells[cell] < 0) {
		mCells[cell] = mDrag[0];
		return true;
	}
	// Push the tiles to the right up to the next empty cell of the row.
	int end = -1;
	for (int c = col + 1; c < kCols; ++c) if (mCells[row * kCols + c] < 0) { end = c; break; }
	if (end < 0) return false;
	if (!mMelded)   // before the initial meld the table may not move
		for (int c = col; c < end; ++c)
			if (std::find(mBase.begin(), mBase.end(), mCells[row * kCols + c]) != mBase.end()) return false;
	for (int c = end; c > col; --c) mCells[row * kCols + c] = mCells[row * kCols + c - 1];
	mCells[cell] = mDrag[0];
	return true;
}

bool TileArena::dropOnRack(int cell)
{
	for (int t : mDrag) {
		if (!mOwned.contains(t)) return false;                                     // a table tile
		if (std::find(mBase.begin(), mBase.end(), t) != mBase.end()) return false;
	}
	for (int t : mDrag) {
		if (cell < mRackCells.size() && mRackCells[cell] < 0) {
			mRackCells[cell] = t;
		} else {
			// Push right in this row, or take any free slot.
			const int row = cell / kRackCols;
			int end = -1;
			for (int c = cell + 1; c < (row + 1) * kRackCols && c < mRackCells.size(); ++c)
				if (mRackCells[c] < 0) { end = c; break; }
			if (end >= 0 && cell < mRackCells.size()) {
				for (int c = end; c > cell; --c) mRackCells[c] = mRackCells[c - 1];
				mRackCells[cell] = t;
			} else {
				int free = int(mRackCells.indexOf(-1));
				if (free < 0) {
					free = mRackCells.size();
					for (int i = 0; i < kRackCols; ++i) mRackCells.push_back(-1);
				}
				mRackCells[free] = t;
			}
		}
		++cell;
	}
	return true;
}

/* ------------------------------------------------------------------------ */
/* Painting                                                                  */

void TileArena::paintEvent(QPaintEvent *)
{
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	p.setRenderHint(QPainter::TextAntialiasing);
	QLinearGradient bg(0, 0, 0, height());
	bg.setColorAt(0, QColor(16, 72, 86));
	bg.setColorAt(1, QColor(9, 46, 56));
	p.fillRect(rect(), bg);
	paintBoard(p);
	paintRack(p);

	if (!mDrag.isEmpty()) {
		const QPointF topLeft = mDragPos - mDragOffset;
		const bool rack = mDragFrom == Rack && mHover.area != Board;
		const qreal w = rack ? mTileW * kRackScale : mTileW, h = w * kAspect;
		for (int i = 0; i < mDrag.size(); ++i) {
			const QRectF r(topLeft.x() + i * w - 2, topLeft.y() - 4, w, h);
			p.setPen(Qt::NoPen);
			p.setBrush(QColor(0, 0, 0, 60));
			p.drawRoundedRect(r.translated(4, 7), w * 0.14, w * 0.14);
			paintTile(p, r, mDrag[i]);
		}
	}
}

void TileArena::paintBoard(QPainter &p)
{
	const qreal radius = 14;
	QLinearGradient g(mBoardRect.topLeft(), mBoardRect.bottomLeft());
	g.setColorAt(0, QColor(24, 103, 117));
	g.setColorAt(1, QColor(17, 82, 95));
	p.setPen(QPen(QColor(0, 0, 0, 90), 2));
	p.setBrush(g);
	p.drawRoundedRect(mBoardRect, radius, radius);

	// Empty slots
	p.setPen(Qt::NoPen);
	p.setBrush(QColor(255, 255, 255, 12));
	for (int c = 0; c < kCells; ++c)
		if (mCells[c] < 0) p.drawRoundedRect(cellRect(Board, c).adjusted(2, 2, -2, -2), 4, 4);

	// Drop target
	if (!mDrag.isEmpty() && mHover.area == Board && mEditable) {
		QRectF target;
		for (int i = 0; i < mDrag.size() && mHover.cell % kCols + i < kCols; ++i)
			target = unite(target, cellRect(Board, mHover.cell + i));
		p.setPen(QPen(QColor(255, 255, 255, 160), 2, Qt::DashLine));
		p.setBrush(QColor(255, 255, 255, 30));
		p.drawRoundedRect(target, 5, 5);
	}

	QSet<int> base;
	for (int t : mBase) if (t >= 0) base.insert(t);
	const bool arranging = mCells != mBase;
	for (const Set &s : findSets(mCells)) {
		bool hasNew = false;
		for (int t : s.tiles) if (!base.contains(t)) hasNew = true;
		QColor frame;
		if (!s.valid && arranging) frame = mMyTurn ? QColor(235, 64, 52) : QColor(255, 176, 59);
		else if (hasNew && mMyTurn && s.valid) frame = QColor(92, 214, 110);
		if (!frame.isValid()) continue;
		QRectF r;
		for (int i = 0; i < int(s.tiles.size()); ++i) r = unite(r, cellRect(Board, s.firstCell + i));
		p.setPen(QPen(frame, 2.4, mMyTurn ? Qt::SolidLine : Qt::DashLine));
		p.setBrush(Qt::NoBrush);
		p.drawRoundedRect(r.adjusted(-2.5, -2.5, 2.5, 2.5), 6, 6);
	}

	for (int c = 0; c < kCells; ++c) {
		const int t = mCells[c];
		if (t < 0) continue;
		const QRectF r = cellRect(Board, c);
		if (mLastPlaced.contains(t) && !arranging) {
			p.setPen(Qt::NoPen);
			p.setBrush(QColor(kGold.red(), kGold.green(), kGold.blue(), 120));
			p.drawRoundedRect(r.adjusted(-3, -3, 3, 3), 7, 7);
		}
		paintTile(p, r, t);
		if (mMyTurn && !base.contains(t)) {
			// Your tile, placed this turn
			p.setPen(Qt::NoPen);
			p.setBrush(QColor(64, 156, 255));
			p.drawRoundedRect(QRectF(r.left() + r.width() * 0.25, r.top() + 2, r.width() * 0.5, 3), 1.5, 1.5);
		}
	}
}

void TileArena::paintRack(QPainter &p)
{
	const qreal radius = 12;
	QLinearGradient wood(mRackRect.topLeft(), mRackRect.bottomLeft());
	wood.setColorAt(0, QColor(168, 112, 58));
	wood.setColorAt(1, QColor(110, 66, 28));
	p.setPen(QPen(QColor(60, 32, 10), 2));
	p.setBrush(wood);
	p.drawRoundedRect(mRackRect, radius, radius);
	p.setPen(QPen(QColor(255, 225, 180, 60), 1));
	p.setBrush(Qt::NoBrush);
	p.drawRoundedRect(mRackRect.adjusted(3, 3, -3, -3), radius - 3, radius - 3);

	const qreal rs = mTileW * kRackScale, rh = rs * kAspect;
	for (int r = 0; r < rackRows(); ++r) {
		// Ledge each row of tiles stands on
		const qreal y = mRackRect.top() + 8 + r * (rh + 4) + rh;
		p.setPen(Qt::NoPen);
		p.setBrush(QColor(72, 40, 14));
		p.drawRoundedRect(QRectF(mRackRect.left() + 8, y - 1, mRackRect.width() - 16, 5), 2, 2);
	}
	if (!mDrag.isEmpty() && mHover.area == Rack) {
		p.setPen(QPen(QColor(255, 255, 255, 150), 2, Qt::DashLine));
		p.setBrush(QColor(255, 255, 255, 30));
		p.drawRoundedRect(cellRect(Rack, mHover.cell), 5, 5);
	}
	for (int c = 0; c < mRackCells.size(); ++c)
		if (mRackCells[c] >= 0) paintTile(p, cellRect(Rack, c), mRackCells[c]);
}

/* ------------------------------------------------------------------------ */
/* Opponent                                                                  */

TileOpponent::TileOpponent(QWidget *parent)
    : QWidget(parent)
{
	setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
}

void TileOpponent::setPlayer(const QString &name, const QPixmap &avatar, int tiles, int score, bool melded,
                             bool turn, double clock, bool connected)
{
	mPresent = true;
	mName = name;
	mAvatar = avatar;
	mTiles = tiles;
	mScore = score;
	mMelded = melded;
	mTurn = turn;
	mClock = clock;
	mConnected = connected;
	update();
}

void TileOpponent::clearPlayer()
{
	mPresent = false;
	update();
}

void TileOpponent::paintEvent(QPaintEvent *)
{
	if (!mPresent) return;
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	const QRectF box = QRectF(rect()).adjusted(2, 2, -2, -2);
	p.setPen(mTurn ? QPen(kGold, 2.4) : QPen(QColor(255, 255, 255, 50), 1));
	p.setBrush(QColor(10, 30, 36, 220));
	p.drawRoundedRect(box, 12, 12);

	const qreal av = box.height() - 14;
	const QRectF avRect(box.left() + 8, box.top() + 7, av, av);
	if (!mAvatar.isNull()) {
		p.save();
		QPainterPath clip;
		clip.addEllipse(avRect);
		p.setClipPath(clip);
		p.drawPixmap(avRect.toRect(), mAvatar);
		p.restore();
	}
	if (mTurn && mClock >= 0) {
		p.setPen(QPen(QColor(60, 60, 60, 160), 3.2));
		p.drawEllipse(avRect.adjusted(-2, -2, 2, 2));
		p.setPen(QPen(mClock > 0.25 ? QColor(92, 214, 110) : QColor(235, 64, 52), 3.2, Qt::SolidLine, Qt::RoundCap));
		p.drawArc(avRect.adjusted(-2, -2, 2, 2), 90 * 16, int(mClock * 360 * 16));
	} else {
		p.setPen(QPen(QColor(255, 255, 255, 120), 1.2));
		p.setBrush(Qt::NoBrush);
		p.drawEllipse(avRect);
	}
	if (!mConnected) {
		p.setPen(QPen(Qt::white, 1));
		p.setBrush(QColor(220, 50, 50));
		p.drawEllipse(QRectF(avRect.right() - av * 0.3, avRect.top(), av * 0.3, av * 0.3));
	}

	const QRectF text(avRect.right() + 10, box.top() + 6, box.right() - avRect.right() - 18, box.height() - 12);
	QFont f = font();
	f.setBold(true);
	f.setPixelSize(std::max(11, int(box.height() * 0.24)));
	p.setFont(f);
	p.setPen(Qt::white);
	const QString score = QString::number(mScore);
	const qreal scoreW = QFontMetricsF(f).horizontalAdvance(score) + 6;
	p.drawText(QRectF(text.left(), text.top(), text.width() - scoreW, text.height() / 2), Qt::AlignLeft | Qt::AlignVCenter,
	           QFontMetrics(f).elidedText(mName, Qt::ElideRight, int(text.width() - scoreW)));
	p.setPen(mScore < 0 ? QColor(255, 140, 120) : kGold);
	p.drawText(QRectF(text.left(), text.top(), text.width(), text.height() / 2), Qt::AlignRight | Qt::AlignVCenter, score);

	// Tiles left as a small tile, plus "out" mark after the initial meld.
	const qreal th = text.height() * 0.42, tw = th / kAspect;
	const QRectF tile(text.left(), text.center().y() + (text.height() / 2 - th) / 2, tw, th);
	p.setPen(QPen(QColor(120, 100, 60), 1));
	p.setBrush(QColor(245, 236, 214));
	p.drawRoundedRect(tile, 2, 2);
	f.setPixelSize(std::max(10, int(box.height() * 0.21)));
	p.setFont(f);
	p.setPen(QColor(230, 236, 240));
	QString info = tr("%n tile(s)", "", mTiles);
	if (mMelded) info += QStringLiteral("  ✓");
	p.drawText(QRectF(tile.right() + 6, text.center().y(), text.width() - tw - 6, text.height() / 2),
	           Qt::AlignLeft | Qt::AlignVCenter, info);
}

} // namespace tilerummy
