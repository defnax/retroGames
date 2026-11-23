/*******************************************************************************
 * games/onecard/OneCardWidgets.cpp                                            *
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

#include "OneCardWidgets.h"
#include "OneCardEngine.h"

#include <QCursor>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QRandomGenerator>
#include <QtMath>

#include <algorithm>

namespace onecard {

/* ======================================================================== */
/* Card painting                                                             */

namespace CardPainter {

QColor color(int c)
{
	switch (c) {
	case Red:    return QColor(0xe0, 0x35, 0x2b);
	case Yellow: return QColor(0xf2, 0xc2, 0x0f);
	case Green:  return QColor(0x2f, 0xa8, 0x4f);
	case Blue:   return QColor(0x2f, 0x7d, 0xe1);
	}
	return QColor(0x1b, 0x1b, 0x1b);
}

static void outlinedText(QPainter &p, const QRectF &rect, const QString &text,
                         const QColor &fill, const QColor &outline, qreal heightFactor = 0.8)
{
	QFont f = p.font();
	f.setBold(true);
	f.setFamily(QStringLiteral("Arial"));
	f.setPixelSize(qMax(6, int(rect.height() * heightFactor)));
	QPainterPath path;
	path.addText(0, 0, f, text);
	const QRectF b = path.boundingRect();
	// Squeeze wide texts ("+4") into the rect.
	const qreal scale = b.width() > rect.width() * 0.95 ? rect.width() * 0.95 / b.width() : 1.0;
	p.save();
	p.translate(rect.center());
	p.scale(scale, scale);
	p.translate(-b.center());
	p.setPen(QPen(outline, qMax(1.0, rect.height() * 0.06), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.setBrush(Qt::NoBrush);
	p.drawPath(path);
	p.setPen(Qt::NoPen);
	p.setBrush(fill);
	p.drawPath(path);
	p.restore();
}

// The symbol of a card inside rect: number, +2, +4, skip or reverse icon.
static void paintSymbol(QPainter &p, const QRectF &rect, const Card &c,
                        const QColor &fill, const QColor &outline, bool big)
{
	switch (c.kind) {
	case Number: {
		outlinedText(p, rect, QString::number(c.number), fill, outline, big ? 0.82 : 0.75);
		if (big && (c.number == 6 || c.number == 9)) {
			// Underline so 6 and 9 can be told apart.
			const QRectF u(rect.center().x() - rect.width() * 0.18, rect.bottom() - rect.height() * 0.06,
			               rect.width() * 0.36, rect.height() * 0.06);
			p.setPen(Qt::NoPen);
			p.setBrush(fill);
			p.drawRoundedRect(u, 2, 2);
		}
		return;
	}
	case DrawTwo:
		outlinedText(p, rect, QStringLiteral("+2"), fill, outline, big ? 0.62 : 0.6);
		return;
	case WildDrawFour:
		outlinedText(p, rect, QStringLiteral("+4"), fill, outline, big ? 0.62 : 0.6);
		return;
	case Wild:
		if (!big) outlinedText(p, rect, QStringLiteral("W"), fill, outline, 0.6);
		return;
	case Skip: {
		const QRectF r = rect.adjusted(rect.width() * 0.18, rect.height() * 0.18, -rect.width() * 0.18, -rect.height() * 0.18);
		const qreal pw = r.width() * 0.17;
		const QPointF a(r.center().x() + r.width() * 0.33, r.center().y() - r.height() * 0.33);
		const QPointF b(r.center().x() - r.width() * 0.33, r.center().y() + r.height() * 0.33);
		for (int pass = 0; pass < 2; ++pass) {
			p.setPen(QPen(pass == 0 ? outline : fill, pass == 0 ? pw * 1.6 : pw, Qt::SolidLine, Qt::RoundCap));
			p.setBrush(Qt::NoBrush);
			p.drawEllipse(r);
			p.drawLine(a, b);
		}
		return;
	}
	case Reverse: {
		const QRectF r = rect.adjusted(rect.width() * 0.16, rect.height() * 0.16, -rect.width() * 0.16, -rect.height() * 0.16);
		const qreal pw = r.width() * 0.15;
		auto arrow = [&](const QPointF &from, const QPointF &to) {
			const QPointF d = to - from;
			const qreal len = std::hypot(d.x(), d.y());
			const QPointF u = d / len, n(-u.y(), u.x());
			const qreal head = r.width() * 0.26;
			QPolygonF tip;
			tip << to + u * head * 0.2 << to - u * head + n * head * 0.6 << to - u * head - n * head * 0.6;
			for (int pass = 0; pass < 2; ++pass) {
				const QColor c2 = pass == 0 ? outline : fill;
				p.setPen(QPen(c2, pass == 0 ? pw * 1.6 : pw, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
				p.setBrush(c2);
				p.drawLine(from, to - u * head * 0.7);
				p.drawPolygon(tip);
			}
		};
		const qreal o = r.width() * 0.16;
		arrow(QPointF(r.left() + o, r.bottom() - o * 2.2), QPointF(r.right() - o * 0.4, r.top() + o * 0.8));
		arrow(QPointF(r.right() - o, r.top() + o * 2.2), QPointF(r.left() + o * 0.4, r.bottom() - o * 0.8));
		return;
	}
	}
}

void paintFace(QPainter &p, const QRectF &r, int cardId, bool dim, bool glow)
{
	const Card c = cardFromId(cardId);
	if (!c.valid()) { paintBack(p, r); return; }

	p.save();
	p.setRenderHint(QPainter::Antialiasing);
	p.setRenderHint(QPainter::TextAntialiasing);
	const qreal w = r.width();
	const qreal radius = w * 0.11;

	// Shadow
	p.setPen(Qt::NoPen);
	p.setBrush(QColor(0, 0, 0, 70));
	p.drawRoundedRect(r.translated(w * 0.03, w * 0.045), radius, radius);

	if (glow) {
		for (int i = 3; i >= 1; --i) {
			p.setPen(QPen(QColor(255, 225, 80, 50 * i), w * 0.035 * (4 - i)));
			p.setBrush(Qt::NoBrush);
			p.drawRoundedRect(r, radius, radius);
		}
	}

	// White border and coloured face
	p.setPen(QPen(QColor(0, 0, 0, 90), 1));
	p.setBrush(Qt::white);
	p.drawRoundedRect(r, radius, radius);

	const QRectF inner = r.adjusted(w * 0.07, w * 0.07, -w * 0.07, -w * 0.07);
	const QColor base = color(c.isWild() ? NoColor : c.color);
	QLinearGradient g(inner.topLeft(), inner.bottomRight());
	g.setColorAt(0, base.lighter(118));
	g.setColorAt(1, base.darker(112));
	p.setPen(Qt::NoPen);
	p.setBrush(g);
	p.drawRoundedRect(inner, radius * 0.7, radius * 0.7);

	// Tilted oval in the middle
	QPainterPath clip;
	clip.addRoundedRect(inner, radius * 0.7, radius * 0.7);
	p.save();
	p.setClipPath(clip);
	p.translate(inner.center());
	p.rotate(28);
	const QRectF oval(-inner.width() * 0.40, -inner.height() * 0.43, inner.width() * 0.80, inner.height() * 0.86);
	if (c.isWild()) {
		QPainterPath ovalPath;
		ovalPath.addEllipse(oval);
		p.setClipPath(ovalPath, Qt::IntersectClip);
		const QColor quad[4] = { color(Red), color(Blue), color(Yellow), color(Green) };
		for (int i = 0; i < 4; ++i) {
			p.setBrush(quad[i]);
			p.drawPie(oval.adjusted(-oval.width(), -oval.height(), oval.width(), oval.height()), i * 90 * 16, 90 * 16);
		}
		p.setClipping(false);
		p.setPen(QPen(Qt::white, w * 0.03));
		p.setBrush(Qt::NoBrush);
		p.drawEllipse(oval);
	} else {
		p.setBrush(Qt::white);
		p.drawEllipse(oval);
	}
	p.restore();

	// Big symbol
	const qreal s = inner.width() * 0.66;
	const QRectF sym(inner.center().x() - s / 2, inner.center().y() - s / 2, s, s);
	if (c.isWild())
		paintSymbol(p, sym, c, Qt::white, QColor(20, 20, 20), true);
	else
		paintSymbol(p, sym, c, base, QColor(255, 255, 255, 0), true);

	// Corner symbols
	const qreal cs = w * 0.24;
	const QRectF corner(inner.left() + w * 0.01, inner.top() + w * 0.01, cs, cs);
	paintSymbol(p, corner, c, Qt::white, QColor(0, 0, 0, 120), false);
	p.save();
	p.translate(inner.center());
	p.rotate(180);
	p.translate(-inner.center());
	paintSymbol(p, corner, c, Qt::white, QColor(0, 0, 0, 120), false);
	p.restore();

	if (dim) {
		p.setPen(Qt::NoPen);
		p.setBrush(QColor(15, 25, 20, 140));
		p.drawRoundedRect(r, radius, radius);
	}
	p.restore();
}

void paintBack(QPainter &p, const QRectF &r)
{
	p.save();
	p.setRenderHint(QPainter::Antialiasing);
	const qreal w = r.width();
	const qreal radius = w * 0.11;
	p.setPen(Qt::NoPen);
	p.setBrush(QColor(0, 0, 0, 60));
	p.drawRoundedRect(r.translated(w * 0.03, w * 0.04), radius, radius);
	p.setPen(QPen(QColor(0, 0, 0, 110), 1));
	p.setBrush(Qt::white);
	p.drawRoundedRect(r, radius, radius);
	const QRectF inner = r.adjusted(w * 0.07, w * 0.07, -w * 0.07, -w * 0.07);
	p.setPen(Qt::NoPen);
	p.setBrush(QColor(0x1b, 0x1b, 0x1b));
	p.drawRoundedRect(inner, radius * 0.7, radius * 0.7);

	QPainterPath clip;
	clip.addRoundedRect(inner, radius * 0.7, radius * 0.7);
	p.setClipPath(clip);
	p.translate(inner.center());
	p.rotate(28);
	const QRectF oval(-inner.width() * 0.40, -inner.height() * 0.43, inner.width() * 0.80, inner.height() * 0.86);
	p.setBrush(color(Red));
	p.drawEllipse(oval);
	p.rotate(-58);
	if (w >= 28)
		outlinedText(p, QRectF(-inner.width() * 0.45, -inner.width() * 0.25, inner.width() * 0.9, inner.width() * 0.5),
		             QStringLiteral("ONE"), color(Yellow), QColor(20, 20, 20), 0.8);
	p.restore();
}

QPixmap facePixmap(int cardId, const QSize &size)
{
	QPixmap pm(size);
	pm.fill(Qt::transparent);
	QPainter p(&pm);
	paintFace(p, QRectF(2, 2, size.width() - 6, size.height() - 6), cardId);
	return pm;
}

} // namespace CardPainter

/* ======================================================================== */
/* Felt                                                                      */

OneCardFelt::OneCardFelt(QWidget *parent) : QWidget(parent)
{
	setAttribute(Qt::WA_OpaquePaintEvent);
}

void OneCardFelt::setAccent(int color)
{
	if (color == mAccent) return;
	mAccent = color;
	update();
}

void OneCardFelt::paintEvent(QPaintEvent *)
{
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	const QRectF r = rect();
	QRadialGradient g(r.center(), std::max(r.width(), r.height()) * 0.75);
	g.setColorAt(0, QColor(0x22, 0x84, 0x52));
	g.setColorAt(0.65, QColor(0x15, 0x5c, 0x37));
	g.setColorAt(1, QColor(0x09, 0x2b, 0x1a));
	p.fillRect(r, g);

	if (mAccent >= Red && mAccent <= Blue) {
		QColor a = CardPainter::color(mAccent);
		QRadialGradient tint(r.center(), std::min(r.width(), r.height()) * 0.55);
		a.setAlpha(55);
		tint.setColorAt(0, a);
		a.setAlpha(0);
		tint.setColorAt(1, a);
		p.fillRect(r, tint);
	}

	// Printed line on the cloth
	p.setPen(QPen(QColor(255, 255, 255, 28), 2));
	p.setBrush(Qt::NoBrush);
	p.drawRoundedRect(r.adjusted(r.width() * 0.05, r.height() * 0.06, -r.width() * 0.05, -r.height() * 0.06),
	                  r.height() * 0.2, r.height() * 0.2);
}

/* ======================================================================== */
/* Hand                                                                      */

namespace {
constexpr qreal kMaxLift = 24;

bool handOrder(int a, int b)
{
	const Card ca = cardFromId(a), cb = cardFromId(b);
	const int ka = ca.isWild() ? 4 : ca.color, kb = cb.isWild() ? 4 : cb.color;
	if (ka != kb) return ka < kb;
	if (ca.kind != cb.kind) return ca.kind < cb.kind;
	if (ca.number != cb.number) return ca.number < cb.number;
	return a < b;
}
}

HandWidget::HandWidget(QWidget *parent) : QWidget(parent)
{
	setMouseTracking(true);
	mAnim.setInterval(16);
	connect(&mAnim, &QTimer::timeout, this, &HandWidget::animate);
}

void HandWidget::setCards(const QVector<int> &cards, const QVector<int> &playable, bool active, int justDrawn)
{
	QVector<int> sorted = cards;
	std::sort(sorted.begin(), sorted.end(), handOrder);
	QVector<qreal> lift(sorted.size(), 0);
	for (int i = 0; i < sorted.size(); ++i) {
		const int old = mCards.indexOf(sorted[i]);
		if (old >= 0 && old < mLift.size()) lift[i] = mLift[old];
	}
	mCards = sorted;
	mLift = lift;
	mPlayable.clear();
	for (int id : playable) mPlayable.insert(id);
	mActive = active;
	mJustDrawn = justDrawn;
	mHover = indexAt(mapFromGlobal(QCursor::pos()));
	setCursor(Qt::ArrowCursor);
	mAnim.start();
	update();
}

QRectF HandWidget::cardRect(int index, qreal lift) const
{
	const qreal h = std::min<qreal>(height() - kMaxLift - 6, 175);
	const qreal w = h * 0.68;
	const int n = mCards.size();
	const qreal avail = width() - 16;
	const qreal step = n > 1 ? std::min<qreal>(w * 0.9, (avail - w) / (n - 1)) : 0;
	const qreal total = w + step * (n - 1);
	const qreal x0 = (width() - total) / 2;
	return QRectF(x0 + index * step, kMaxLift + 2 - lift, w, h);
}

int HandWidget::indexAt(const QPoint &pos) const
{
	for (int i = mCards.size() - 1; i >= 0; --i) {
		const qreal lift = i < mLift.size() ? mLift[i] : 0;
		QRectF r = cardRect(i, lift);
		r.setBottom(height()); // the gap under a lifted card still belongs to it
		if (r.contains(pos)) return i;
	}
	return -1;
}

void HandWidget::animate()
{
	bool moving = false;
	for (int i = 0; i < mCards.size(); ++i) {
		const bool playable = mPlayable.contains(mCards[i]);
		qreal target = 0;
		if (mActive && playable) target = (i == mHover) ? kMaxLift : 9;
		else if (i == mHover) target = 4;
		qreal &l = mLift[i];
		if (std::abs(target - l) > 0.4) { l += (target - l) * 0.3; moving = true; }
		else l = target;
	}
	update();
	if (!moving) mAnim.stop();
}

void HandWidget::paintEvent(QPaintEvent *)
{
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	for (int i = 0; i < mCards.size(); ++i) {
		const int id = mCards[i];
		const bool playable = mPlayable.contains(id);
		const bool dim = mActive && !playable;
		const bool glow = mActive && playable && (i == mHover || id == mJustDrawn);
		CardPainter::paintFace(p, cardRect(i, mLift.value(i)), id, dim, glow);
	}
}

void HandWidget::mouseMoveEvent(QMouseEvent *e)
{
	const int idx = indexAt(e->pos());
	if (idx != mHover) {
		mHover = idx;
		const bool clickable = idx >= 0 && mActive && mPlayable.contains(mCards[idx]);
		setCursor(clickable ? Qt::PointingHandCursor : Qt::ArrowCursor);
		setToolTip(QString());
		mAnim.start();
	}
}

void HandWidget::mousePressEvent(QMouseEvent *e)
{
	if (e->button() != Qt::LeftButton) return;
	const int idx = indexAt(e->pos());
	if (idx >= 0 && mActive && mPlayable.contains(mCards[idx])) emit cardClicked(mCards[idx]);
}

void HandWidget::leaveEvent(QEvent *)
{
	mHover = -1;
	mAnim.start();
}

void HandWidget::resizeEvent(QResizeEvent *)
{
	update();
}

/* ======================================================================== */
/* Piles                                                                     */

PileWidget::PileWidget(QWidget *parent) : QWidget(parent)
{
	setMouseTracking(true);
	mAnim.setInterval(33);
	connect(&mAnim, &QTimer::timeout, this, [this] {
		mSpin -= mDirection * 0.5;
		update();
	});
	mAnim.start();
	mDropClock.start();
}

void PileWidget::setState(int topCard, int color, int direction, int drawPile, bool canDraw)
{
	if (topCard < 0) mDiscards.clear();
	else if (mDiscards.isEmpty() || mDiscards.last().card != topCard) {
		QRandomGenerator *rng = QRandomGenerator::global();
		mDiscards.push_back({ topCard, rng->bounded(-14, 15) * 1.0,
		                      QPointF(rng->bounded(-6, 7), rng->bounded(-5, 6)) });
		while (mDiscards.size() > 5) mDiscards.removeFirst();
		mDropClock.restart();
	}
	mColor = color;
	mDirection = direction < 0 ? -1 : 1;
	mDrawPile = drawPile;
	mCanDraw = canDraw;
	setCursor(mCanDraw && mHoverDraw ? Qt::PointingHandCursor : Qt::ArrowCursor);
	update();
}

QRectF PileWidget::drawRect() const
{
	const qreal h = std::min<qreal>(height() * 0.66, 150);
	const qreal w = h * 0.68;
	const QPointF c = rect().center();
	return QRectF(c.x() - w - 20, c.y() - h / 2, w, h);
}

QRectF PileWidget::discardRect() const
{
	const QRectF d = drawRect();
	return QRectF(rect().center().x() + 20, d.top(), d.width(), d.height());
}

void PileWidget::paintEvent(QPaintEvent *)
{
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	const QRectF dr = drawRect(), xr = discardRect();
	const QPointF c = rect().center();

	// Colour ring with direction arrows
	const qreal a = (xr.right() - dr.left()) / 2 + 34;
	const qreal b = dr.height() / 2 + 22;
	const QRectF ring(c.x() - a, c.y() - b, 2 * a, 2 * b);
	QColor ringColor = CardPainter::color(mColor);
	if (mColor == NoColor) ringColor = QColor(255, 255, 255, 60);
	ringColor.setAlpha(210);
	p.setPen(QPen(ringColor, 5, Qt::SolidLine, Qt::RoundCap));
	p.setBrush(Qt::NoBrush);
	const qreal arcLen = 55;
	for (int k = 0; k < 4; ++k) {
		const qreal start = mSpin + k * 90;
		p.drawArc(ring, int(start * 16), int(arcLen * 16));
		// Arrow head at the end the arrows travel to.
		const qreal endDeg = mDirection > 0 ? start : start + arcLen;
		const qreal t = qDegreesToRadians(endDeg);
		const QPointF pt(c.x() + a * std::cos(t), c.y() - b * std::sin(t));
		// Tangent for growing angle is (-a sin t, -b cos t); clockwise is the opposite.
		QPointF tan(-a * std::sin(t), -b * std::cos(t));
		if (mDirection > 0) tan = -tan;
		const qreal len = std::hypot(tan.x(), tan.y());
		const QPointF u = tan / len, n(-u.y(), u.x());
		QPolygonF head;
		head << pt + u * 12 << pt - u * 2 + n * 8 << pt - u * 2 - n * 8;
		p.setBrush(ringColor);
		p.setPen(Qt::NoPen);
		p.drawPolygon(head);
		p.setPen(QPen(ringColor, 5, Qt::SolidLine, Qt::RoundCap));
		p.setBrush(Qt::NoBrush);
	}

	// Draw pile
	const int layers = mDrawPile > 20 ? 3 : (mDrawPile > 5 ? 2 : (mDrawPile > 0 ? 1 : 0));
	for (int i = layers - 1; i >= 0; --i)
		CardPainter::paintBack(p, dr.translated(-i * 3, -i * 3));
	if (layers == 0) {
		p.setPen(QPen(QColor(255, 255, 255, 80), 2, Qt::DashLine));
		p.drawRoundedRect(dr, 10, 10);
	}
	if (mCanDraw) {
		const qreal pulse = 0.5 + 0.5 * std::sin(mSpin * 0.25);
		p.setPen(QPen(QColor(255, 225, 80, int(120 + 120 * (mHoverDraw ? 1.0 : pulse))), mHoverDraw ? 5 : 3));
		p.setBrush(Qt::NoBrush);
		p.drawRoundedRect(dr.adjusted(-4, -4, 4, 4), 12, 12);
	}
	QFont f = font();
	f.setBold(true);
	f.setPixelSize(13);
	p.setFont(f);
	p.setPen(Qt::white);
	p.drawText(QRectF(dr.left() - 10, dr.bottom() + 4, dr.width() + 20, 20), Qt::AlignCenter,
	           mCanDraw ? tr("Draw (%1)").arg(mDrawPile) : QString::number(mDrawPile));

	// Discard pile, newest on top with a short drop animation
	for (int i = 0; i < mDiscards.size(); ++i) {
		const Discard &d = mDiscards[i];
		p.save();
		p.translate(xr.center() + d.offset);
		p.rotate(d.angle);
		if (i == mDiscards.size() - 1) {
			const qreal t = std::min<qreal>(1.0, mDropClock.elapsed() / 260.0);
			const qreal scale = 1.0 + 0.3 * (1 - t) * (1 - t);
			p.scale(scale, scale);
			p.setOpacity(0.35 + 0.65 * t);
		}
		CardPainter::paintFace(p, QRectF(-xr.width() / 2, -xr.height() / 2, xr.width(), xr.height()), d.card);
		p.restore();
	}
}

void PileWidget::mouseMoveEvent(QMouseEvent *e)
{
	const bool over = drawRect().adjusted(-8, -8, 8, 8).contains(e->pos());
	if (over != mHoverDraw) {
		mHoverDraw = over;
		setCursor(mCanDraw && over ? Qt::PointingHandCursor : Qt::ArrowCursor);
		update();
	}
}

void PileWidget::mousePressEvent(QMouseEvent *e)
{
	if (e->button() == Qt::LeftButton && mCanDraw && drawRect().adjusted(-8, -8, 8, 8).contains(e->pos()))
		emit drawClicked();
}

void PileWidget::leaveEvent(QEvent *)
{
	mHoverDraw = false;
	update();
}

/* ======================================================================== */
/* Opponent                                                                  */

OpponentWidget::OpponentWidget(QWidget *parent) : QWidget(parent)
{
	mPulse.setInterval(50);
	connect(&mPulse, &QTimer::timeout, this, [this] { ++mPulsePhase; update(); });
}

QSize OpponentWidget::sizeHint() const
{
	return mSide == Top ? QSize(380, 150) : QSize(180, 300);
}

QSize OpponentWidget::minimumSizeHint() const
{
	return mSide == Top ? QSize(240, 120) : QSize(140, 220);
}

void OpponentWidget::setPlayer(const QString &name, int cards, bool turn, bool calledOne,
                               int score, bool bot, bool connected, bool canCatch)
{
	mPresent = true;
	mName = name;
	mCards = cards;
	mTurn = turn;
	mCalledOne = calledOne;
	mScore = score;
	mBot = bot;
	mConnected = connected;
	mCanCatch = canCatch;
	setCursor(canCatch ? Qt::PointingHandCursor : Qt::ArrowCursor);
	setToolTip(canCatch ? tr("%1 forgot to call ONE – click to catch!").arg(name) : QString());
	if (turn || canCatch) mPulse.start(); else mPulse.stop();
	update();
}

void OpponentWidget::clearPlayer()
{
	mPresent = false;
	mPulse.stop();
	update();
}

QRectF OpponentWidget::plateRect() const
{
	const qreal w = std::min<qreal>(width() - 8, 210);
	return QRectF((width() - w) / 2, 4, w, 52);
}

void OpponentWidget::paintEvent(QPaintEvent *)
{
	if (!mPresent) return;
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	const qreal pulse = 0.5 + 0.5 * std::sin(mPulsePhase * 0.2);
	if (!mConnected) p.setOpacity(0.5);

	// Card backs
	const QRectF plate = plateRect();
	const int shown = std::min(mCards, 15);
	if (mSide == Top) {
		const qreal h = std::min<qreal>(height() - plate.bottom() - 10, 86);
		const qreal w = h * 0.68;
		const qreal step = shown > 1 ? std::min<qreal>(w * 0.45, (width() - 20 - w) / (shown - 1)) : 0;
		const qreal total = w + step * std::max(0, shown - 1);
		qreal x = (width() - total) / 2;
		for (int i = 0; i < shown; ++i, x += step)
			CardPainter::paintBack(p, QRectF(x, plate.bottom() + 6, w, h));
	} else {
		// Sideways cards, stacked vertically
		const qreal cw = std::min<qreal>(width() * 0.42, 64);  // card height once rotated
		const qreal ch = cw * 0.68;
		const qreal top = plate.bottom() + 10;
		const qreal step = shown > 1 ? std::min<qreal>(ch * 0.45, (height() - top - 10 - ch) / (shown - 1)) : 0;
		const qreal x = width() / 2.0;
		for (int i = 0; i < shown; ++i) {
			p.save();
			p.translate(x, top + ch / 2 + i * step);
			p.rotate(mSide == Left ? 90 : -90);
			CardPainter::paintBack(p, QRectF(-ch / 2, -cw / 2, ch, cw));
			p.restore();
		}
	}

	// Name plate
	QColor border = mTurn ? QColor(255, 215, 70, int(160 + 95 * pulse)) : QColor(255, 255, 255, 50);
	if (mCanCatch) border = QColor(230, 60, 50, int(150 + 105 * pulse));
	p.setPen(QPen(border, mTurn || mCanCatch ? 3 : 1));
	p.setBrush(QColor(10, 20, 15, 200));
	p.drawRoundedRect(plate, 12, 12);

	// Avatar
	const QRectF av(plate.left() + 8, plate.top() + 8, 36, 36);
	QFont f = font();
	f.setBold(true);
	if (!mAvatar.isNull()) {
		p.drawPixmap(av.toRect(), mAvatar);
		p.setPen(QPen(QColor(255, 255, 255, 160), 1.5));
		p.setBrush(Qt::NoBrush);
		p.drawEllipse(av);
	} else {
		const QColor avColor = QColor::fromHsv(int(qHash(mName) % 360), 140, 200);
		p.setPen(Qt::NoPen);
		p.setBrush(avColor);
		p.drawEllipse(av);
		f.setPixelSize(17);
		p.setFont(f);
		p.setPen(Qt::white);
		p.drawText(av, Qt::AlignCenter, mName.left(1).toUpper());
	}
	p.setPen(Qt::white);

	const QRectF text(av.right() + 8, plate.top() + 6, plate.right() - av.right() - 14, 20);
	f.setPixelSize(13);
	p.setFont(f);
	p.drawText(text, Qt::AlignLeft | Qt::AlignVCenter, p.fontMetrics().elidedText(mName, Qt::ElideRight, int(text.width())));
	f.setBold(false);
	f.setPixelSize(11);
	p.setFont(f);
	p.setPen(QColor(220, 230, 225));
	QString info = tr("%n card(s)", "", mCards) + QStringLiteral(" · ") + tr("%1 pts").arg(mScore);
	if (mBot) info += QStringLiteral(" · ") + tr("bot");
	if (!mConnected) info += QStringLiteral(" · ") + tr("offline");
	p.drawText(text.translated(0, 20), Qt::AlignLeft | Qt::AlignVCenter, info);

	// ONE bubble / catch badge
	if (mCards == 1 && (mCalledOne || mCanCatch)) {
		const QRectF bubble(plate.right() - 58, plate.bottom() - 6, 62, 26);
		p.setPen(QPen(QColor(20, 20, 20), 2));
		p.setBrush(mCanCatch ? QColor(230, 60, 50) : QColor(0xf2, 0xc2, 0x0f));
		p.drawRoundedRect(bubble, 12, 12);
		f.setBold(true);
		f.setPixelSize(13);
		p.setFont(f);
		p.setPen(mCanCatch ? Qt::white : QColor(20, 20, 20));
		p.drawText(bubble, Qt::AlignCenter, mCanCatch ? tr("Catch!") : tr("ONE!"));
	}
}

void OpponentWidget::mousePressEvent(QMouseEvent *e)
{
	if (e->button() == Qt::LeftButton && mCanCatch) emit catchClicked();
}

} // namespace onecard
