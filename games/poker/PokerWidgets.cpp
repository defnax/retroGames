/*******************************************************************************
 * games/poker/PokerWidgets.cpp                                                *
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

#include "PokerWidgets.h"

#include "games/common/PlayingCards.h"

#include <QPainter>
#include <QPainterPath>
#include <QtMath>

#include <algorithm>
#include <cmath>

namespace poker {

namespace pc = playingcards;

namespace {
const QColor kGold(255, 210, 63);

QColor actionColor(int action)
{
	switch (action) {
	case Event::Fold: return QColor(110, 110, 118);
	case Event::Check: return QColor(52, 120, 196);
	case Event::Call: return QColor(46, 150, 87);
	case Event::Raise: return QColor(222, 128, 30);
	case Event::AllIn: return QColor(200, 45, 45);
	case Event::PostBlind: return QColor(120, 85, 170);
	}
	return QColor(60, 60, 60);
}

void pill(QPainter &p, const QPointF &center, const QString &text, const QColor &fill, qreal height,
          const QColor &textColor = Qt::white)
{
	QFont f = p.font();
	f.setPixelSize(std::max(9, int(height * 0.62)));
	f.setBold(true);
	p.setFont(f);
	const qreal w = QFontMetricsF(f).horizontalAdvance(text) + height * 0.9;
	const QRectF r(center.x() - w / 2, center.y() - height / 2, w, height);
	p.setPen(QPen(QColor(255, 255, 255, 70), 1));
	p.setBrush(fill);
	p.drawRoundedRect(r, height / 2, height / 2);
	p.setPen(textColor);
	p.drawText(r, Qt::AlignCenter, text);
}

// Half extent of a w x h rectangle along the unit vector u.
qreal extent(const QPointF &u, qreal w, qreal h)
{
	return std::abs(u.x()) * w / 2 + std::abs(u.y()) * h / 2;
}
}

PokerTableView::PokerTableView(QWidget *parent)
    : QWidget(parent)
{
	setAttribute(Qt::WA_OpaquePaintEvent);
	loadTableLook();
	mLook = tableLook();
	mPulse.setInterval(90);
	connect(&mPulse, &QTimer::timeout, this, [this] { mPulsePhase = (mPulsePhase + 1) % 40; update(); });
}

void PokerTableView::reloadLook()
{
	mLook = tableLook();
	layout();
	update();
}

void PokerTableView::setView(const TableView &view, const QVector<QPixmap> &avatars, const QStringList &names)
{
	const bool resize = view.players.size() != mView.players.size() || view.me != mView.me;
	mView = view;
	mAvatars = avatars;
	mNames = names;
	if (resize) layout();
	if (view.betting() && view.turn >= 0) { if (!mPulse.isActive()) mPulse.start(); }
	else mPulse.stop();
	update();
}

void PokerTableView::setClock(double fraction)
{
	mClock = fraction;
}

void PokerTableView::clear()
{
	mView = TableView();
	mPulse.stop();
	update();
}

void PokerTableView::resizeEvent(QResizeEvent *)
{
	layout();
}

/* ------------------------------------------------------------------------ */
/* Geometry                                                                  */

void PokerTableView::layout()
{
	const qreal W = width(), H = height();
	Geometry g;
	qreal seatRx, seatRy;
	if (flat()) {
		// PokerTH: seat boxes (avatar + 2 cards, name, chips) on a full cloth.
		g.topBar = std::min<qreal>(std::max<qreal>(H * 0.06, 26), 44);
		g.boxW = std::min<qreal>(std::max<qreal>(W * 0.105, 112), 180);
		const qreal pad = g.boxW * 0.04, s = g.boxW * 0.36;
		g.line = g.boxW * 0.15;
		g.boxH = pad + s + pad * 0.6 + 2 * g.line + pad * 0.6 + (mLook.betInside ? g.line : 0);
		const qreal feltH = H - g.topBar;
		g.center = QPointF(W / 2, g.topBar + feltH / 2);
		const qreal puck = std::min<qreal>(std::max<qreal>(g.boxH * 0.3, 18), 40);
		seatRx = (W - g.boxW) / 2 - puck * 1.3 - 4;
		seatRy = (feltH - g.boxH) / 2 - 6;
		g.rx = std::max<qreal>(40, seatRx * 0.8);
		g.ry = std::max<qreal>(40, seatRy * 0.8);
		g.cardW = s * 0.72;
		g.boardW = std::min<qreal>(std::max<qreal>(std::min(W * 0.05, feltH * 0.12), 30), 92);
	} else {
		g.boxW = std::min<qreal>(std::max<qreal>(W * 0.14, 104), 168);
		g.boxH = g.boxW * 0.42;
		g.rail = std::min<qreal>(std::max<qreal>(std::min(W, H) * 0.032, 10), 24);
		seatRx = (W - g.boxW) / 2 - 8;
		seatRy = (H - g.boxH) / 2 - 8 - g.boxH * 0.2;
		g.center = QPointF(W / 2, H / 2 - g.boxH * 0.05);
		g.rx = std::max<qreal>(40, seatRx - g.rail * 0.5);
		g.ry = std::max<qreal>(40, seatRy - g.rail * 0.5 - g.boxH * 0.1);
		g.cardW = g.boxW * 0.30;
		g.boardW = std::min<qreal>(std::min(g.rx * 0.14, g.ry * 0.22), 72);
	}
	mG = g;

	// PokerTH layout: the cloth is drawn once per size.
	mBackground = QPixmap();
	if (flat() && pc::style().table == pc::Style::GreenFelt && W > 0 && H > 0) {
		mBackground = pokerThCloth(int(W), int(H));   // other cloths: Appearance dialog
	}

	// Seats evenly spread along the ellipse (by length, not by angle, so the
	// wide sides are not crowded), the local player at the bottom.
	const int n = std::max(2, int(mView.players.size()));
	const int samples = 720;
	QVector<QPointF> pts(samples + 1);
	QVector<qreal> len(samples + 1, 0);
	for (int i = 0; i <= samples; ++i) {
		const qreal a = M_PI / 2 + 2 * M_PI * i / samples;
		pts[i] = QPointF(g.center.x() + seatRx * std::cos(a), g.center.y() + seatRy * std::sin(a));
		if (i > 0) len[i] = len[i - 1] + std::hypot(pts[i].x() - pts[i - 1].x(), pts[i].y() - pts[i - 1].y());
	}
	mSeatPoints.clear();
	for (int k = 0; k < n; ++k) {
		const qreal target = len[samples] * k / n;
		const int i = int(std::lower_bound(len.begin(), len.end(), target) - len.begin());
		mSeatPoints.push_back(pts[std::min(i, samples)]);
	}
}

QPointF PokerTableView::seatPoint(int displayIndex) const
{
	return displayIndex >= 0 && displayIndex < mSeatPoints.size() ? mSeatPoints.at(displayIndex) : mG.center;
}

int PokerTableView::seatOfDisplay(int displayIndex) const
{
	const int n = mView.players.size();
	return n ? (mView.me + displayIndex) % n : 0;
}

/* ------------------------------------------------------------------------ */
/* Painting                                                                  */

void PokerTableView::paintEvent(QPaintEvent *)
{
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	p.setRenderHint(QPainter::TextAntialiasing);
	if (flat()) {
		paintFlatBackground(p);
		paintFlatTopBar(p);
	} else {
		paintRoom(p);
		paintTableTop(p);
	}
	if (!mView.valid) {
		QFont f = font();
		f.setPixelSize(int(std::max<qreal>(14, mG.boardW * 0.32)));
		p.setFont(f);
		p.setPen(QColor(255, 255, 255, 170));
		p.drawText(QRectF(mG.center.x() - mG.rx, mG.center.y() - 20, 2 * mG.rx, 40), Qt::AlignCenter,
		           tr("Waiting for the host to deal…"));
		return;
	}
	paintBoard(p);
	const int n = mView.players.size();
	// Seats from the back (top) to the front so the bottom ones overlap nicely.
	QVector<int> order;
	for (int d = 0; d < n; ++d) order << d;
	std::sort(order.begin(), order.end(), [this](int a, int b) { return seatPoint(a).y() < seatPoint(b).y(); });
	if (flat()) {
		for (int d : order) paintFlatBet(p, seatOfDisplay(d), seatPoint(d));
		for (int d : order) paintFlatSeat(p, seatOfDisplay(d), seatPoint(d));
		for (int d : order) paintPucks(p, seatOfDisplay(d), seatPoint(d));
		return;
	}
	for (int d : order) paintBet(p, seatOfDisplay(d), seatPoint(d));
	for (int d : order) paintSeatCards(p, seatOfDisplay(d), seatPoint(d));
	for (int d : order) paintSeat(p, seatOfDisplay(d), seatPoint(d));
	for (int d = 0; d < n; ++d)
		if (seatOfDisplay(d) == mView.dealer && !mView.players.at(mView.dealer).out) paintDealer(p, seatPoint(d));
}

void PokerTableView::paintRoom(QPainter &p)
{
	QRadialGradient bg(rect().center(), std::max(width(), height()) * 0.75);
	bg.setColorAt(0, QColor(38, 44, 58));
	bg.setColorAt(1, QColor(10, 12, 17));
	p.fillRect(rect(), bg);
}

void PokerTableView::paintTableTop(QPainter &p)
{
	const QPointF c = mG.center;
	const qreal rx = mG.rx, ry = mG.ry, rail = mG.rail;
	const QRectF outer(c.x() - rx - rail, c.y() - ry - rail, 2 * (rx + rail), 2 * (ry + rail));
	const QRectF inner(c.x() - rx, c.y() - ry, 2 * rx, 2 * ry);

	// Shadow under the table.
	p.save();
	QRadialGradient shadow(c + QPointF(0, rail), rx + rail * 2.5);
	shadow.setColorAt(0.85, QColor(0, 0, 0, 160));
	shadow.setColorAt(1, QColor(0, 0, 0, 0));
	p.setPen(Qt::NoPen);
	p.setBrush(shadow);
	p.drawEllipse(outer.adjusted(-rail, -rail * 0.4, rail, rail * 1.8));
	p.restore();

	// Wooden rail.
	QPainterPath ring;
	ring.addEllipse(outer);
	ring.addEllipse(inner);
	QLinearGradient wood(outer.topLeft(), outer.bottomLeft());
	wood.setColorAt(0, QColor(130, 78, 40));
	wood.setColorAt(0.5, QColor(92, 52, 24));
	wood.setColorAt(1, QColor(62, 33, 14));
	p.setPen(QPen(QColor(25, 12, 4), 2));
	p.setBrush(wood);
	p.drawPath(ring);
	p.setPen(QPen(QColor(255, 220, 170, 60), 1.5));
	p.setBrush(Qt::NoBrush);
	p.drawEllipse(outer.adjusted(rail * 0.3, rail * 0.3, -rail * 0.3, -rail * 0.3));

	// Felt in the colour chosen in the Appearance dialog.
	p.save();
	QPainterPath feltPath;
	feltPath.addEllipse(inner);
	p.setClipPath(feltPath);
	pc::paintTable(p, inner, pc::style().table);
	QRadialGradient light(c - QPointF(0, ry * 0.25), std::max(rx, ry) * 1.05);
	light.setColorAt(0, QColor(255, 255, 255, 34));
	light.setColorAt(0.6, QColor(0, 0, 0, 0));
	light.setColorAt(1, QColor(0, 0, 0, 120));
	p.fillRect(inner, light);
	p.restore();
	p.setPen(QPen(QColor(0, 0, 0, 120), 3));
	p.drawEllipse(inner);

	// Betting line.
	p.setPen(QPen(QColor(255, 255, 255, 38), 1.6));
	p.drawEllipse(QRectF(c.x() - rx * 0.78, c.y() - ry * 0.70, rx * 1.56, ry * 1.40));
}

void PokerTableView::paintBoard(QPainter &p)
{
	const QPointF c = mG.center;
	const qreal w = mG.boardW, h = w * 1.4, gap = w * 0.12;
	const qreal total = 5 * w + 4 * gap;
	qreal x = c.x() - total / 2;
	const qreal y = c.y() - h / 2;
	const bool over = mView.phase == Engine::HandOver || mView.phase == Engine::GameOver;
	for (int i = 0; i < 5; ++i, x += w + gap) {
		const QRectF r(x, y, w, h);
		if (i < mView.board.size()) {
			p.save();
			p.setPen(Qt::NoPen);
			p.setBrush(QColor(0, 0, 0, 70));
			p.drawRoundedRect(r.translated(2, 3), w * 0.08, w * 0.08);
			p.restore();
			pc::paintFace(p, r, mView.board.at(i));
		} else {
			p.setPen(QPen(QColor(255, 255, 255, 45), 1.4, Qt::DashLine));
			p.setBrush(QColor(0, 0, 0, 25));
			p.drawRoundedRect(r, w * 0.08, w * 0.08);
		}
	}

	// Pot above, street below.
	if (mView.pot > 0) {
		const QPointF potAt(c.x(), y - h * 0.32);
		paintChipStack(p, potAt + QPointF(-h * 0.62, h * 0.12), mView.pot, h * 0.22);
		pill(p, potAt + QPointF(h * 0.18, 0), tr("Pot %1").arg(chipText(mView.pot)), QColor(0, 0, 0, 150), h * 0.26, kGold);
	}
	QString street;
	switch (mView.phase) {
	case Engine::Preflop: street = tr("Pre-Flop"); break;
	case Engine::Flop: street = tr("Flop"); break;
	case Engine::Turn: street = tr("Turn"); break;
	case Engine::River: street = tr("River"); break;
	case Engine::HandOver: street = tr("Showdown"); break;
	case Engine::GameOver: street = tr("Game over"); break;
	}
	if (!street.isEmpty() && !flat()) {
		QFont f = font();
		f.setPixelSize(std::max(10, int(h * 0.17)));
		f.setBold(true);
		f.setCapitalization(QFont::AllUppercase);
		f.setLetterSpacing(QFont::PercentageSpacing, 115);
		p.setFont(f);
		p.setPen(over ? kGold : QColor(255, 255, 255, 120));
		p.drawText(QRectF(c.x() - total / 2, y + h + 2, total, h * 0.3), Qt::AlignCenter, street);
	}
}

void PokerTableView::paintSeat(QPainter &p, int seat, const QPointF &pos)
{
	const PlayerView &pl = mView.players.at(seat);
	const qreal bw = mG.boxW, bh = mG.boxH;
	const QRectF box(pos.x() - bw / 2, pos.y() - bh / 2, bw, bh);
	const bool turn = mView.betting() && mView.turn == seat;
	const bool winner = pl.won > 0;
	const bool dim = pl.out || (pl.folded && pl.inHand);

	p.save();
	if (dim) p.setOpacity(0.5);

	// Glow for the player to act / the winner.
	if (turn || winner) {
		const qreal pulse = turn ? 0.5 + 0.5 * std::sin(mPulsePhase * M_PI / 20) : 1.0;
		for (int i = 4; i >= 1; --i) {
			QColor g = kGold;
			g.setAlpha(int((18 + 22 * pulse) / i));
			p.setPen(Qt::NoPen);
			p.setBrush(g);
			p.drawRoundedRect(box.adjusted(-i * 2.5, -i * 2.5, i * 2.5, i * 2.5), bh * 0.3 + i * 2, bh * 0.3 + i * 2);
		}
	}

	QLinearGradient bg(box.topLeft(), box.bottomLeft());
	bg.setColorAt(0, QColor(48, 52, 62, 240));
	bg.setColorAt(1, QColor(18, 20, 26, 245));
	p.setPen(QPen(turn || winner ? kGold : QColor(255, 255, 255, 70), turn || winner ? 2.2 : 1.2));
	p.setBrush(bg);
	p.drawRoundedRect(box, bh * 0.3, bh * 0.3);

	// Avatar
	const qreal av = bh - 8;
	const QRectF avRect(box.left() + 4, box.top() + 4, av, av);
	if (seat < mAvatars.size() && !mAvatars.at(seat).isNull()) {
		p.save();
		QPainterPath clip;
		clip.addEllipse(avRect);
		p.setClipPath(clip);
		p.drawPixmap(avRect.toRect(), mAvatars.at(seat));
		p.restore();
	}
	p.setPen(QPen(QColor(255, 255, 255, 110), 1.2));
	p.setBrush(Qt::NoBrush);
	p.drawEllipse(avRect);
	if (!pl.connected && !pl.bot) {
		p.setPen(QPen(Qt::white, 1));
		p.setBrush(QColor(220, 50, 50));
		p.drawEllipse(QRectF(avRect.right() - av * 0.3, avRect.top(), av * 0.3, av * 0.3));
	}

	// Name and chips
	const QRectF text(avRect.right() + 6, box.top() + 3, box.right() - avRect.right() - 10, bh - 6);
	QFont f = font();
	f.setPixelSize(std::max(10, int(bh * 0.28)));
	f.setBold(true);
	p.setFont(f);
	const QString name = seat < mNames.size() ? mNames.at(seat) : pl.name;
	p.setPen(Qt::white);
	p.drawText(QRectF(text.left(), text.top(), text.width(), text.height() / 2), Qt::AlignLeft | Qt::AlignVCenter,
	           QFontMetrics(f).elidedText(name, Qt::ElideRight, int(text.width())));
	f.setPixelSize(std::max(9, int(bh * 0.26)));
	f.setBold(!pl.out);
	p.setFont(f);
	QString second;
	if (pl.out) {
		p.setPen(QColor(200, 200, 200));
		second = pl.place > 0 ? tr("Out · place %1").arg(pl.place) : tr("Out");
	} else {
		p.setPen(kGold);
		second = chipText(pl.chips);
	}
	p.drawText(QRectF(text.left(), text.center().y(), text.width(), text.height() / 2), Qt::AlignLeft | Qt::AlignVCenter,
	           QFontMetrics(f).elidedText(second, Qt::ElideRight, int(text.width())));

	// Clock of the player to act.
	if (turn && mClock >= 0) {
		const QRectF bar(box.left() + bh * 0.3, box.bottom() - 4, (bw - bh * 0.6) * mClock, 2.5);
		p.setPen(Qt::NoPen);
		p.setBrush(mClock > 0.33 ? QColor(90, 210, 110) : QColor(235, 70, 60));
		p.drawRoundedRect(bar, 1.2, 1.2);
	}
	p.restore();

	// Badge under the box: winnings, hand shown, or last action.
	const QPointF badgeAt(pos.x(), box.bottom() + bh * 0.06);
	const qreal badgeH = bh * 0.34;
	if (winner) {
		const QString hand = pl.handValue >= 0 ? QStringLiteral(" · ") + handText(pl.handValue) : QString();
		pill(p, badgeAt, tr("+%1").arg(chipText(pl.won)) + hand, QColor(150, 105, 10, 235), badgeH);
	} else if (!pl.cards.isEmpty() && pl.handValue >= 0) {
		pill(p, badgeAt, handText(pl.handValue), QColor(30, 30, 36, 230), badgeH);
	} else if (mView.betting() && pl.lastAction >= 0 && !pl.out) {
		pill(p, badgeAt, actionText(pl.lastAction, pl.lastAmount), actionColor(pl.lastAction), badgeH);
	}
}

void PokerTableView::paintSeatCards(QPainter &p, int seat, const QPointF &pos)
{
	const PlayerView &pl = mView.players.at(seat);
	const bool mine = seat == mView.me;
	if (!pl.inHand || pl.out) return;
	if (pl.folded && !mine) return;
	const QVector<int> cards = mine ? mView.hole : pl.cards;
	if (mine && cards.isEmpty()) return;

	const qreal cw = mine ? mG.boxW * 0.42 : mG.cardW, ch = cw * 1.4;
	const qreal spread = cw * 0.62;
	const QPointF toCenter = mG.center - pos;
	const qreal len = std::hypot(toCenter.x(), toCenter.y());
	const QPointF u = len > 0 ? toCenter / len : QPointF(0, -1);
	const QPointF at = pos + u * (extent(u, mG.boxW, mG.boxH) + extent(u, cw + spread, ch) + 3);

	const bool over = mView.phase == Engine::HandOver || mView.phase == Engine::GameOver;
	for (int i = 0; i < 2; ++i) {
		p.save();
		p.translate(at + QPointF((i - 0.5) * spread, 0));
		p.rotate((i - 0.5) * 9);
		const QRectF r(-cw / 2, -ch / 2, cw, ch);
		p.setPen(Qt::NoPen);
		p.setBrush(QColor(0, 0, 0, 70));
		p.drawRoundedRect(r.translated(2, 2), cw * 0.08, cw * 0.08);
		if (i < cards.size()) pc::paintFace(p, r, cards.at(i), mine && pl.folded, over && pl.won > 0);
		else pc::paintBack(p, r);
		p.restore();
	}
}

void PokerTableView::paintBet(QPainter &p, int seat, const QPointF &pos)
{
	const PlayerView &pl = mView.players.at(seat);
	if (pl.bet <= 0) return;
	const bool mine = seat == mView.me;
	const qreal cw = mine ? mG.boxW * 0.42 : mG.cardW, ch = cw * 1.4;
	const QPointF toCenter = mG.center - pos;
	const qreal len = std::hypot(toCenter.x(), toCenter.y());
	const QPointF u = len > 0 ? toCenter / len : QPointF(0, -1);
	const qreal chip = std::max<qreal>(12, mG.boxH * 0.36);
	qreal dist = extent(u, mG.boxW, mG.boxH) + 2 * extent(u, cw * 1.62, ch) + chip * 0.9;
	dist = std::min(dist, len * 0.72);
	const QPointF at = pos + u * dist;
	paintChipStack(p, at + QPointF(-chip * 0.6, chip * 0.35), pl.bet, chip);
	pill(p, at + QPointF(chip * 0.9, 0), chipText(pl.bet), QColor(0, 0, 0, 150), chip * 0.75);
}

void PokerTableView::paintChipStack(QPainter &p, const QPointF &bottom, int amount, qreal size)
{
	static const QColor colors[] = { QColor(235, 235, 235), QColor(205, 45, 45), QColor(40, 120, 200),
	                                 QColor(40, 150, 70), QColor(30, 30, 30), QColor(140, 70, 180) };
	int count = 1;
	for (int a = amount; a >= 50 && count < 7; a /= 3) ++count;
	const qreal w = size, h = size * 0.34, step = size * 0.17;
	p.save();
	for (int i = 0; i < count; ++i) {
		const QColor c = colors[(i + amount / 100) % 6];
		const QRectF r(bottom.x() - w / 2, bottom.y() - h - i * step, w, h);
		p.setPen(QPen(c.darker(170), 1));
		p.setBrush(c.darker(125));
		p.drawEllipse(r.translated(0, step * 0.5));
		p.setBrush(c);
		p.drawEllipse(r);
		p.setPen(QPen(QColor(255, 255, 255, 150), 1.2, Qt::DashLine));
		p.setBrush(Qt::NoBrush);
		p.drawEllipse(r.adjusted(w * 0.16, h * 0.16, -w * 0.16, -h * 0.16));
	}
	p.restore();
}

void PokerTableView::paintDealer(QPainter &p, const QPointF &pos)
{
	const QPointF toCenter = mG.center - pos;
	const qreal len = std::hypot(toCenter.x(), toCenter.y());
	const QPointF u = len > 0 ? toCenter / len : QPointF(0, -1);
	const QPointF perp(-u.y(), u.x());
	const qreal d = std::max<qreal>(16, mG.boxH * 0.5);
	const QPointF at = pos + u * (extent(u, mG.boxW, mG.boxH) + d * 0.7) + perp * (mG.boxW * 0.42);
	const QRectF r(at.x() - d / 2, at.y() - d / 2, d, d);
	p.save();
	p.setPen(Qt::NoPen);
	p.setBrush(QColor(0, 0, 0, 90));
	p.drawEllipse(r.translated(1.5, 2));
	QRadialGradient g(r.center() - QPointF(d * 0.15, d * 0.15), d * 0.7);
	g.setColorAt(0, Qt::white);
	g.setColorAt(1, QColor(205, 205, 205));
	p.setPen(QPen(QColor(90, 90, 90), 1));
	p.setBrush(g);
	p.drawEllipse(r);
	QFont f = font();
	f.setPixelSize(int(d * 0.58));
	f.setBold(true);
	p.setFont(f);
	p.setPen(QColor(30, 30, 30));
	p.drawText(r, Qt::AlignCenter, QStringLiteral("D"));
	p.restore();
}

/* ------------------------------------------------------------------------ */
/* PokerTH layout                                                            */

QRectF PokerTableView::seatBox(const QPointF &pos) const
{
	return QRectF(pos.x() - mG.boxW / 2, pos.y() - mG.boxH / 2, mG.boxW, mG.boxH);
}

// The green of PokerTH's default table: #1a6c00 in the middle, #0e3a00 at
// the edges, a fine cloth grain, and the wooden rail of the big table showing
// in the bottom corners.
QPixmap PokerTableView::pokerThCloth(int w, int h) const
{
	QImage img(w, h, QImage::Format_RGB32);
	img.fill(QColor(42, 42, 42));
	QPainter p(&img);
	p.setRenderHint(QPainter::Antialiasing);

	const QPointF c(w * 0.5, h * 0.45);
	const QRectF inner(c.x() - w * 0.98, c.y() - h * 0.55, w * 1.96, h * 1.10);
	const qreal rail = std::max<qreal>(8, h * 0.035);
	// Rail: a band just outside the cloth ellipse.
	QLinearGradient wood(0, inner.bottom() - h * 0.12, 0, inner.bottom() + rail);
	wood.setColorAt(0, QColor(122, 50, 8));
	wood.setColorAt(0.5, QColor(108, 40, 0));
	wood.setColorAt(1, QColor(70, 26, 0));
	p.setPen(QPen(QColor(40, 14, 0), 1.5));
	p.setBrush(wood);
	p.drawEllipse(inner.adjusted(-rail, -rail, rail, rail));
	p.setPen(QPen(QColor(255, 210, 160, 50), 1.2));
	p.setBrush(Qt::NoBrush);
	p.drawEllipse(inner.adjusted(-rail * 0.45, -rail * 0.45, rail * 0.45, rail * 0.45));

	// Cloth
	p.save();
	QPainterPath cloth;
	cloth.addEllipse(inner);
	p.setClipPath(cloth);
	p.translate(c);
	p.scale(1.0, std::max<qreal>(0.3, qreal(h) / std::max(1, w)) * 1.15);
	QRadialGradient g(QPointF(0, h * 0.08), w * 0.62);
	g.setColorAt(0.0, QColor(26, 110, 0));
	g.setColorAt(0.35, QColor(23, 98, 0));
	g.setColorAt(0.65, QColor(19, 82, 0));
	g.setColorAt(1.0, QColor(13, 56, 0));
	p.fillRect(QRectF(-w * 2, -h * 4, w * 4, h * 8), g);
	p.restore();
	p.setPen(QPen(QColor(0, 0, 0, 110), 2.5));
	p.drawEllipse(inner);
	p.end();

	// Fine grain (deterministic, so it does not flicker on resize).
	quint32 seed = 0x9e3779b9u;
	for (int y = 0; y < h; ++y) {
		QRgb *line = reinterpret_cast<QRgb *>(img.scanLine(y));
		for (int x = 0; x < w; ++x) {
			seed = seed * 1664525u + 1013904223u;
			const int n = int((seed >> 24) & 7) - 3;   // -3..4
			const QRgb px = line[x];
			line[x] = qRgb(qBound(0, qRed(px) + n / 2, 255), qBound(0, qGreen(px) + n, 255), qBlue(px));
		}
	}
	return QPixmap::fromImage(img);
}

void PokerTableView::paintFlatBackground(QPainter &p)
{
	if (!mBackground.isNull()) {
		p.drawPixmap(0, 0, mBackground);
		return;
	}
	pc::paintTable(p, rect(), pc::style().table);
	// Lighter oval in the middle, darker edges – like a lamp over the table.
	const QPointF c = mG.center;
	QRadialGradient light(c, std::max(width(), height()) * 0.55);
	light.setColorAt(0, QColor(255, 255, 255, 46));
	light.setColorAt(0.45, QColor(255, 255, 255, 14));
	light.setColorAt(1, QColor(0, 0, 0, 110));
	p.save();
	p.translate(c);
	p.scale(1.0, std::max<qreal>(0.4, (height() - mG.topBar) / qreal(std::max(1, width()))) * 1.25);
	p.translate(-c);
	p.fillRect(QRectF(-width(), -height(), width() * 3, height() * 4), light);
	p.restore();
}

void PokerTableView::paintFlatTopBar(QPainter &p)
{
	const QRectF bar(0, 0, width(), mG.topBar);
	p.fillRect(bar, QColor(26, 30, 38, 240));
	p.setPen(QColor(255, 255, 255, 30));
	p.drawLine(bar.bottomLeft(), bar.bottomRight());
	if (!mView.valid) return;

	int bets = 0;
	for (const PlayerView &pl : mView.players) bets += pl.bet;
	const qreal h = mG.topBar;
	QFont big = font(), small = font();
	big.setPixelSize(std::max(10, int(h * 0.36)));
	big.setBold(true);
	small.setPixelSize(std::max(9, int(h * 0.28)));
	const QRectF top(12, h * 0.08, width() - 24, h * 0.46), bottom(12, h * 0.52, width() - 24, h * 0.42);

	// Left: total and bets
	p.setFont(big);
	p.setPen(QColor(220, 225, 232));
	const QString total = tr("Total: ");
	p.drawText(top, Qt::AlignLeft | Qt::AlignVCenter, total);
	p.setPen(QColor(120, 220, 90));
	p.drawText(top.adjusted(QFontMetricsF(big).horizontalAdvance(total), 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter,
	           chipText(mView.pot));
	p.setFont(small);
	p.setPen(QColor(170, 178, 190));
	p.drawText(bottom, Qt::AlignLeft | Qt::AlignVCenter, tr("Bets: %1").arg(chipText(bets)));

	// Right: street and hand
	QString street;
	switch (mView.phase) {
	case Engine::Preflop: street = tr("Preflop"); break;
	case Engine::Flop: street = tr("Flop"); break;
	case Engine::Turn: street = tr("Turn"); break;
	case Engine::River: street = tr("River"); break;
	case Engine::HandOver: street = tr("Showdown"); break;
	case Engine::GameOver: street = tr("Game over"); break;
	}
	p.setFont(big);
	p.setPen(Qt::white);
	p.drawText(top, Qt::AlignRight | Qt::AlignVCenter, street);
	p.setFont(small);
	p.setPen(QColor(170, 178, 190));
	p.drawText(bottom, Qt::AlignRight | Qt::AlignVCenter,
	           tr("Blinds: %1/%2   Hand: %3").arg(chipText(mView.smallBlind), chipText(mView.bigBlind)).arg(mView.hand));
}

void PokerTableView::paintFlatSeat(QPainter &p, int seat, const QPointF &pos)
{
	const PlayerView &pl = mView.players.at(seat);
	const QRectF box = seatBox(pos);
	const qreal bw = mG.boxW, pad = bw * 0.04, s = bw * 0.36, line = mG.line, radius = bw * 0.035;
	const bool mine = seat == mView.me;
	const bool turn = mView.betting() && mView.turn == seat;
	const bool winner = pl.won > 0;
	const bool over = mView.phase == Engine::HandOver || mView.phase == Engine::GameOver;

	p.save();
	if (pl.out) p.setOpacity(0.45);
	else if (pl.folded && pl.inHand) p.setOpacity(0.6);

	// Shadow, glow, box
	p.setPen(Qt::NoPen);
	p.setBrush(QColor(0, 0, 0, 80));
	p.drawRoundedRect(box.translated(2, 3), radius, radius);
	if (turn || winner) {
		const qreal pulse = turn ? 0.5 + 0.5 * std::sin(mPulsePhase * M_PI / 20) : 1.0;
		for (int i = 4; i >= 1; --i) {
			QColor g = kGold;
			g.setAlpha(int((16 + 24 * pulse) / i));
			p.setBrush(g);
			p.drawRoundedRect(box.adjusted(-i * 2.5, -i * 2.5, i * 2.5, i * 2.5), radius + i * 2, radius + i * 2);
		}
	}
	QLinearGradient bg(box.topLeft(), box.bottomLeft());
	bg.setColorAt(0, QColor(46, 62, 58, 238));
	bg.setColorAt(1, QColor(24, 33, 34, 245));
	p.setBrush(bg);
	p.setPen(turn || winner ? QPen(kGold, 2.6) : QPen(QColor(255, 255, 255, 38), 1));
	p.drawRoundedRect(box, radius, radius);

	// Avatar
	const QRectF av(box.left() + pad, box.top() + pad, s, s);
	if (seat < mAvatars.size() && !mAvatars.at(seat).isNull())
		p.drawPixmap(av.toRect(), mAvatars.at(seat));
	p.setPen(QPen(QColor(255, 255, 255, 170), 1));
	p.setBrush(Qt::NoBrush);
	p.drawRect(av);
	if (!pl.connected && !pl.bot) {
		p.setPen(QPen(Qt::white, 1));
		p.setBrush(QColor(220, 50, 50));
		p.drawEllipse(QRectF(av.right() - s * 0.28, av.top() - s * 0.06, s * 0.3, s * 0.3));
	}

	// Two cards next to the avatar
	const qreal cw = mG.cardW, gap = pad * 0.5;
	const qreal cx = av.right() + pad * 0.7;
	const QVector<int> cards = mine ? mView.hole : pl.cards;
	const bool holding = pl.inHand && !pl.out && (!pl.folded || mine);
	for (int i = 0; i < 2; ++i) {
		const QRectF r(cx + i * (cw + gap), av.top(), cw, s);
		if (holding) {
			if (i < cards.size()) pc::paintFace(p, r, cards.at(i), pl.folded, over && winner);
			else pc::paintBack(p, r);
		} else if (pl.inHand && pl.folded) {
			p.save();
			p.setOpacity(p.opacity() * 0.45);
			pc::paintBack(p, r);
			p.restore();
		} else {
			p.setPen(QPen(QColor(255, 255, 255, 35), 1));
			p.setBrush(QColor(0, 0, 0, 40));
			p.drawRoundedRect(r, cw * 0.08, cw * 0.08);
		}
	}

	// Action / result label on the cards
	const QPointF onCards(cx + cw + gap / 2, av.center().y());
	const qreal pillH = line * 0.95;
	if (winner)
		pill(p, onCards, tr("+%1").arg(chipText(pl.won)), QColor(150, 105, 10, 240), pillH);
	else if (over && pl.handValue >= 0 && !pl.cards.isEmpty())
		pill(p, onCards, handText(pl.handValue), QColor(25, 28, 34, 235), pillH);
	else if (mView.betting() && pl.lastAction >= 0 && !pl.out)
		pill(p, onCards, actionText(pl.lastAction, pl.lastAmount), actionColor(pl.lastAction).darker(135), pillH);

	// Name and chips
	QFont f = font();
	f.setPixelSize(std::max(10, int(line * 0.8)));
	p.setFont(f);
	p.setPen(Qt::white);
	const qreal textW = bw - 2 * pad;
	const QString name = seat < mNames.size() ? mNames.at(seat) : pl.name;
	const QRectF nameRect(box.left() + pad, av.bottom() + pad * 0.6, textW, line);
	p.drawText(nameRect, Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics(f).elidedText(name, Qt::ElideRight, int(textW)));
	f.setBold(true);
	f.setPixelSize(std::max(10, int(line * 0.86)));
	p.setFont(f);
	const QRectF chipRect(box.left() + pad, nameRect.bottom(), textW, line);
	if (pl.out) {
		p.setPen(QColor(200, 200, 200));
		p.drawText(chipRect, Qt::AlignRight | Qt::AlignVCenter, pl.place > 0 ? tr("Out · place %1").arg(pl.place) : tr("Out"));
	} else {
		p.setPen(kGold);
		p.drawText(chipRect, Qt::AlignRight | Qt::AlignVCenter, chipText(pl.chips));
		if (winner && pl.handValue >= 0) {
			f.setBold(false);
			f.setPixelSize(std::max(9, int(line * 0.7)));
			p.setFont(f);
			p.setPen(QColor(230, 230, 230));
			p.drawText(chipRect, Qt::AlignLeft | Qt::AlignVCenter, handText(pl.handValue));
		}
	}

	// Bet strip inside the box
	if (mLook.betInside) {
		const QRectF strip(box.left(), box.bottom() - line, bw, line);
		p.save();
		QPainterPath clip;
		clip.addRoundedRect(box, radius, radius);
		p.setClipPath(clip);
		p.fillRect(strip, QColor(0, 0, 0, 120));
		p.restore();
		if (pl.bet > 0) {
			const qreal chip = line * 0.7;
			f.setBold(true);
			f.setPixelSize(std::max(9, int(line * 0.72)));
			p.setFont(f);
			const QString text = chipText(pl.bet);
			const qreal tw = QFontMetricsF(f).horizontalAdvance(text);
			const qreal x = strip.center().x() - (tw + chip * 1.3) / 2;
			paintChipStack(p, QPointF(x + chip / 2, strip.center().y() + chip * 0.3), pl.bet, chip);
			p.setPen(Qt::white);
			p.drawText(QRectF(x + chip * 1.3, strip.top(), tw + 2, line), Qt::AlignLeft | Qt::AlignVCenter, text);
		}
	}

	// Clock of the player to act
	if (turn && mClock >= 0) {
		const qreal y = mLook.betInside ? box.bottom() - line - 3 : box.bottom() - 4;
		p.setPen(Qt::NoPen);
		p.setBrush(mClock > 0.33 ? QColor(90, 210, 110) : QColor(235, 70, 60));
		p.drawRoundedRect(QRectF(box.left() + pad, y, (bw - 2 * pad) * mClock, 2.5), 1.2, 1.2);
	}
	p.restore();
}

void PokerTableView::paintFlatBet(QPainter &p, int seat, const QPointF &pos)
{
	const PlayerView &pl = mView.players.at(seat);
	if (mLook.betInside || pl.bet <= 0) return;
	const QPointF toCenter = mG.center - pos;
	const qreal len = std::hypot(toCenter.x(), toCenter.y());
	const QPointF u = len > 0 ? toCenter / len : QPointF(0, -1);
	const qreal chip = std::max<qreal>(12, mG.line * 0.85);
	const qreal dist = std::min(extent(u, mG.boxW, mG.boxH) + chip * 1.6, len * 0.62);
	const QPointF at = pos + u * dist;
	paintChipStack(p, at + QPointF(-chip * 0.8, chip * 0.3), pl.bet, chip);
	pill(p, at + QPointF(chip * 0.7, 0), chipText(pl.bet), QColor(0, 0, 0, 160), chip * 0.95);
}

void PokerTableView::paintPuck(QPainter &p, const QRectF &r, const QColor &color, const QString &text)
{
	p.save();
	p.setPen(Qt::NoPen);
	p.setBrush(QColor(0, 0, 0, 90));
	p.drawEllipse(r.translated(1.5, 2));
	QRadialGradient g(r.center() - QPointF(r.width() * 0.15, r.height() * 0.15), r.width() * 0.7);
	g.setColorAt(0, color.lighter(140));
	g.setColorAt(1, color);
	p.setPen(QPen(color.darker(150), 1));
	p.setBrush(g);
	p.drawEllipse(r);
	p.setPen(QPen(QColor(255, 255, 255, color.lightness() > 200 ? 0 : 90), 1.2));
	p.setBrush(Qt::NoBrush);
	p.drawEllipse(r.adjusted(r.width() * 0.08, r.width() * 0.08, -r.width() * 0.08, -r.width() * 0.08));
	QFont f = font();
	f.setPixelSize(int(r.height() * (text.size() > 1 ? 0.42 : 0.56)));
	f.setBold(true);
	p.setFont(f);
	p.setPen(color.lightness() > 200 ? QColor(40, 40, 40) : QColor(Qt::white));
	p.drawText(r, Qt::AlignCenter, text);
	p.restore();
}

void PokerTableView::paintPucks(QPainter &p, int seat, const QPointF &pos)
{
	if (mView.players.at(seat).out) return;
	const QRectF box = seatBox(pos);
	const qreal d = std::min<qreal>(std::max<qreal>(mG.boxH * 0.3, 18), 40);
	const qreal y = box.center().y() - d / 2;
	if (seat == mView.dealer)
		paintPuck(p, QRectF(box.right() + d * 0.25, y, d, d), QColor(235, 235, 235), QStringLiteral("D"));
	if (!mView.betting()) return;
	if (seat == mView.bbSeat)
		paintPuck(p, QRectF(box.left() - d * 1.25, y, d, d), QColor(200, 40, 40), tr("BB"));
	else if (seat == mView.sbSeat)
		paintPuck(p, QRectF(box.left() - d * 1.25, y, d, d), QColor(40, 70, 200), tr("SB"));
}

} // namespace poker
