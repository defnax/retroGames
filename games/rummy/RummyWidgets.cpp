/*******************************************************************************
 * games/rummy/RummyWidgets.cpp                                                *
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

#include "RummyWidgets.h"

#include "games/common/PlayingCards.h"

#include <QMouseEvent>
#include <QPainter>
#include <QtMath>

#include <algorithm>

namespace rummy {

namespace pc = playingcards;

namespace {
const QColor kOwnerColors[4] = { QColor(0xff, 0xc9, 0x3c), QColor(0x5d, 0xb7, 0xff), QColor(0xff, 0x7a, 0x8a), QColor(0x8b, 0xe0, 0x8b) };

void glowRect(QPainter &p, const QRectF &r, const QColor &c, qreal strength)
{
	p.save();
	p.setBrush(Qt::NoBrush);
	for (int i = 3; i >= 1; --i) {
		QColor col = c;
		col.setAlphaF(std::min<qreal>(1.0, 0.22 * i * strength));
		p.setPen(QPen(col, 3.0 * (4 - i)));
		p.drawRoundedRect(r, 10, 10);
	}
	p.restore();
}
}

/* ======================================================================== */
/* Piles                                                                     */

RummyPiles::RummyPiles(QWidget *parent) : QWidget(parent)
{
	setMouseTracking(true);
	mAnim.setInterval(33);
	connect(&mAnim, &QTimer::timeout, this, [this] { update(); });
	mAnim.start();
	mDrop.start();
}

void RummyPiles::setState(int stock, int top, int discards, bool canDrawStock, bool canDrawDiscard, bool discardTarget)
{
	if (top != mTop) mDrop.restart();
	mStock = stock;
	mTop = top;
	mDiscards = discards;
	mCanDrawStock = canDrawStock;
	mCanDrawDiscard = canDrawDiscard;
	mDiscardTarget = discardTarget;
	update();
}

QRectF RummyPiles::stockRect() const
{
	const qreal h = std::min<qreal>(height() - 34, 140), w = h * 0.7;
	const QPointF c = rect().center();
	return QRectF(c.x() - w - 16, (height() - 22 - h) / 2, w, h);
}

QRectF RummyPiles::discardRect() const
{
	const QRectF s = stockRect();
	return QRectF(rect().center().x() + 16, s.top(), s.width(), s.height());
}

void RummyPiles::paintEvent(QPaintEvent *)
{
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	const qreal pulse = 0.55 + 0.45 * std::sin(mDrop.elapsed() / 220.0);
	const QRectF sr = stockRect(), dr = discardRect();

	// Deck
	const int layers = mStock > 20 ? 3 : (mStock > 5 ? 2 : (mStock > 0 ? 1 : 0));
	for (int i = layers - 1; i >= 0; --i) pc::paintBack(p, sr.translated(-i * 3, -i * 3));
	if (!layers) {
		p.setPen(QPen(QColor(255, 255, 255, 80), 2, Qt::DashLine));
		p.setBrush(Qt::NoBrush);
		p.drawRoundedRect(sr, 10, 10);
	}
	if (mCanDrawStock) glowRect(p, sr.adjusted(-4, -4, 4, 4), QColor(255, 215, 64), mHover == 1 ? 1.4 : pulse);

	// Discard pile
	if (mTop >= 0) {
		if (mDiscards > 1) {
			// Edge of the cards underneath
			p.setPen(QPen(QColor(0, 0, 0, 90), 1));
			p.setBrush(QColor(0xee, 0xec, 0xe4));
			p.drawRoundedRect(dr.translated(-4, -3), dr.width() * 0.08, dr.width() * 0.08);
		}
		const qreal t = std::min<qreal>(1.0, mDrop.elapsed() / 240.0);
		p.save();
		p.setOpacity(0.35 + 0.65 * t);
		p.translate(dr.center());
		p.scale(1 + 0.2 * (1 - t), 1 + 0.2 * (1 - t));
		pc::paintFace(p, QRectF(-dr.width() / 2, -dr.height() / 2, dr.width(), dr.height()), mTop);
		p.restore();
	} else {
		p.setPen(QPen(QColor(255, 255, 255, 80), 2, Qt::DashLine));
		p.setBrush(Qt::NoBrush);
		p.drawRoundedRect(dr, 10, 10);
	}
	if (mCanDrawDiscard) glowRect(p, dr.adjusted(-4, -4, 4, 4), QColor(255, 215, 64), mHover == 2 ? 1.4 : pulse);
	if (mDiscardTarget) glowRect(p, dr.adjusted(-4, -4, 4, 4), QColor(255, 110, 90), mHover == 2 ? 1.4 : pulse);

	QFont f = font();
	f.setBold(true);
	f.setPixelSize(12);
	p.setFont(f);
	p.setPen(Qt::white);
	p.drawText(QRectF(sr.left() - 20, sr.bottom() + 4, sr.width() + 40, 18), Qt::AlignCenter, tr("Deck (%1)").arg(mStock));
	p.drawText(QRectF(dr.left() - 20, dr.bottom() + 4, dr.width() + 40, 18), Qt::AlignCenter,
	           mDiscardTarget ? tr("Discard here") : tr("Discard pile"));
}

void RummyPiles::mouseMoveEvent(QMouseEvent *e)
{
	const int h = stockRect().adjusted(-6, -6, 6, 6).contains(e->pos()) ? 1
	            : discardRect().adjusted(-6, -6, 6, 6).contains(e->pos()) ? 2 : 0;
	if (h == mHover) return;
	mHover = h;
	const bool clickable = (h == 1 && mCanDrawStock) || (h == 2 && (mCanDrawDiscard || mDiscardTarget));
	setCursor(clickable ? Qt::PointingHandCursor : Qt::ArrowCursor);
	update();
}

void RummyPiles::mousePressEvent(QMouseEvent *e)
{
	if (e->button() != Qt::LeftButton) return;
	if (stockRect().adjusted(-6, -6, 6, 6).contains(e->pos()) && mCanDrawStock) emit stockClicked();
	else if (discardRect().adjusted(-6, -6, 6, 6).contains(e->pos()) && (mCanDrawDiscard || mDiscardTarget))
		emit discardClicked();
}

void RummyPiles::leaveEvent(QEvent *)
{
	mHover = 0;
	update();
}

/* ======================================================================== */
/* Melds                                                                     */

MeldArea::MeldArea(QWidget *parent) : QWidget(parent)
{
	setMouseTracking(true);
	mAnim.setInterval(16);
	connect(&mAnim, &QTimer::timeout, this, [this] {
		update();
		if (mAppear.elapsed() > 320 && mTargets.isEmpty()) mAnim.stop();
	});
	mAppear.start();
}

void MeldArea::setMelds(const QVector<QVector<int>> &melds, const QVector<int> &owners,
                        const QStringList &ownerNames, const QSet<int> &targets)
{
	if (melds.size() > mMelds.size()) { mNewest = melds.size() - 1; mAppear.restart(); }
	else if (melds.size() < mMelds.size()) mNewest = -1;   // new round
	else {
		// A card was laid off: let that meld pop.
		for (int i = 0; i < melds.size(); ++i)
			if (melds[i].size() != mMelds[i].size()) { mNewest = i; mAppear.restart(); }
	}
	mMelds = melds;
	mOwners = owners;
	mOwnerNames = ownerNames;
	mTargets = targets;
	layoutMelds();
	setCursor(Qt::ArrowCursor);
	mAnim.start();
	update();
}

void MeldArea::resizeEvent(QResizeEvent *)
{
	layoutMelds();
}

void MeldArea::layoutMelds()
{
	mRects.clear();
	if (mMelds.isEmpty()) return;
	// Find the biggest card size at which every meld fits.
	for (qreal h = std::min<qreal>(120, height() - 20); h >= 40; h -= 6) {
		const qreal w = h * 0.7, step = w * 0.3, gap = 18, rowH = h + 22;
		QVector<QRectF> rects;
		qreal x = 8, y = 8;
		bool fits = true;
		for (const QVector<int> &m : mMelds) {
			const qreal mw = w + step * std::max(0, int(m.size()) - 1);
			if (x + mw > width() - 8 && x > 8) { x = 8; y += rowH; }
			if (y + rowH > height()) { fits = false; break; }
			rects.push_back(QRectF(x, y, mw, h));
			x += mw + gap;
		}
		if (fits || h - 6 < 40) { mRects = rects; mCardH = h; break; }
	}
	// Centre each row horizontally.
	int start = 0;
	while (start < mRects.size()) {
		int end = start;
		while (end + 1 < mRects.size() && qFuzzyCompare(mRects[end + 1].top(), mRects[start].top())) ++end;
		const qreal used = mRects[end].right() - mRects[start].left();
		const qreal shift = (width() - used) / 2 - mRects[start].left();
		for (int i = start; i <= end; ++i) mRects[i].translate(shift, 0);
		start = end + 1;
	}
}

int MeldArea::meldAt(const QPoint &pos) const
{
	for (int i = 0; i < mRects.size(); ++i)
		if (mRects[i].adjusted(-6, -6, 6, 6).contains(pos)) return i;
	return -1;
}

void MeldArea::paintEvent(QPaintEvent *)
{
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	if (mMelds.isEmpty()) {
		p.setPen(QColor(255, 255, 255, 110));
		QFont f = font();
		f.setPixelSize(14);
		p.setFont(f);
		p.drawText(rect(), Qt::AlignCenter, tr("Melds will appear here"));
		return;
	}
	const qreal pulse = 0.55 + 0.45 * std::sin(mAppear.elapsed() / 220.0);
	for (int i = 0; i < mMelds.size() && i < mRects.size(); ++i) {
		const QRectF r = mRects[i];
		const QVector<int> &m = mMelds[i];
		const qreal w = mCardH * 0.7, step = w * 0.3;
		qreal scale = 1;
		if (i == mNewest) {
			const qreal t = std::min<qreal>(1.0, mAppear.elapsed() / 300.0);
			scale = 1 + 0.12 * (1 - t);
		}
		p.save();
		p.translate(r.center());
		p.scale(scale, scale);
		p.translate(-r.center());
		if (mTargets.contains(i)) glowRect(p, r.adjusted(-6, -6, 6, 6), QColor(80, 230, 120), i == mHover ? 1.5 : pulse);
		for (int k = 0; k < m.size(); ++k)
			pc::paintFace(p, QRectF(r.left() + k * step, r.top(), w, mCardH), m[k]);
		p.restore();

		// Owner mark under the meld
		const int owner = mOwners.value(i, -1);
		if (owner >= 0) {
			QFont f = font();
			f.setPixelSize(11);
			f.setBold(true);
			p.setFont(f);
			p.setPen(Qt::NoPen);
			p.setBrush(kOwnerColors[owner % 4]);
			p.drawEllipse(QPointF(r.left() + 6, r.bottom() + 11), 4, 4);
			p.setPen(QColor(255, 255, 255, 200));
			p.drawText(QRectF(r.left() + 14, r.bottom() + 3, r.width(), 16), Qt::AlignLeft | Qt::AlignVCenter,
			           mOwnerNames.value(owner));
		}
	}
}

void MeldArea::mouseMoveEvent(QMouseEvent *e)
{
	const int m = meldAt(e->pos());
	if (m == mHover) return;
	mHover = m;
	setCursor(m >= 0 && mTargets.contains(m) ? Qt::PointingHandCursor : Qt::ArrowCursor);
	update();
}

void MeldArea::mousePressEvent(QMouseEvent *e)
{
	if (e->button() != Qt::LeftButton) return;
	const int m = meldAt(e->pos());
	if (m >= 0 && mTargets.contains(m)) emit meldClicked(m);
}

void MeldArea::leaveEvent(QEvent *)
{
	mHover = -1;
	update();
}

} // namespace rummy
