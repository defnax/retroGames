/*******************************************************************************
 * games/common/PlayingCards.cpp                                               *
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

#include "games/common/PlayingCards.h"

#include "gui/settings/rsharesettings.h"

#include <QCursor>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QtMath>

#include <algorithm>

namespace playingcards {

QString cardName(int card)
{
	static const char *const ranks[13] = { "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K", "A" };
	static const char *const suits[4] = { "♣", "♦", "♠", "♥" };
	if (!validCard(card)) return QString();
	return QString::fromUtf8(ranks[rankOf(card)]) + QString::fromUtf8(suits[suitOf(card)]);
}

/* ======================================================================== */
/* Style and painting                                                        */


namespace {
const QString kGroup = QStringLiteral("RetroGames");

QPainterPath unitSuit(int suit)
{
	QPainterPath p;
	switch (suit) {
	case Hearts:
		p.moveTo(0.5, 0.95);
		p.cubicTo(0.05, 0.62, -0.02, 0.30, 0.18, 0.14);
		p.cubicTo(0.33, 0.02, 0.47, 0.10, 0.5, 0.26);
		p.cubicTo(0.53, 0.10, 0.67, 0.02, 0.82, 0.14);
		p.cubicTo(1.02, 0.30, 0.95, 0.62, 0.5, 0.95);
		break;
	case Diamonds:
		p.moveTo(0.5, 0.0);
		p.quadTo(0.66, 0.30, 0.90, 0.5);
		p.quadTo(0.66, 0.70, 0.5, 1.0);
		p.quadTo(0.34, 0.70, 0.10, 0.5);
		p.quadTo(0.34, 0.30, 0.5, 0.0);
		break;
	case Spades:
		p.moveTo(0.5, 0.02);
		p.cubicTo(0.95, 0.38, 1.02, 0.62, 0.80, 0.74);
		p.cubicTo(0.66, 0.82, 0.55, 0.77, 0.52, 0.68);
		p.quadTo(0.54, 0.90, 0.70, 1.0);
		p.lineTo(0.30, 1.0);
		p.quadTo(0.46, 0.90, 0.48, 0.68);
		p.cubicTo(0.45, 0.77, 0.34, 0.82, 0.20, 0.74);
		p.cubicTo(-0.02, 0.62, 0.05, 0.38, 0.5, 0.02);
		break;
	case Clubs:
		p.addEllipse(QPointF(0.5, 0.26), 0.21, 0.21);
		p.addEllipse(QPointF(0.26, 0.58), 0.21, 0.21);
		p.addEllipse(QPointF(0.74, 0.58), 0.21, 0.21);
		p.addRect(QRectF(0.40, 0.40, 0.20, 0.22));
		p.moveTo(0.52, 0.58);
		p.quadTo(0.54, 0.90, 0.70, 1.0);
		p.lineTo(0.30, 1.0);
		p.quadTo(0.46, 0.90, 0.48, 0.58);
		p.closeSubpath();
		p.setFillRule(Qt::WindingFill);
		break;
	}
	return p;
}

QString rankText(int rank)
{
	static const char *const r[13] = { "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K", "A" };
	return QString::fromLatin1(r[rank]);
}

QColor mix(const QColor &a, const QColor &b, qreal t)
{
	return QColor::fromRgbF(a.redF() * (1 - t) + b.redF() * t, a.greenF() * (1 - t) + b.greenF() * t,
	                        a.blueF() * (1 - t) + b.blueF() * t, a.alphaF() * (1 - t) + b.alphaF() * t);
}
}

Style &style()
{
	static Style s;
	return s;
}

void loadStyle()
{
	Style &s = playingcards::style();
	s.back = qBound(0, Settings->valueFromGroup(kGroup, QStringLiteral("CardBack"), 0).toInt(), Style::BackCount - 1);
	s.face = qBound(0, Settings->valueFromGroup(kGroup, QStringLiteral("CardFace"), 0).toInt(), Style::FaceCount - 1);
	s.table = qBound(0, Settings->valueFromGroup(kGroup, QStringLiteral("CardTable"), 0).toInt(), Style::TableCount - 1);
}

void saveStyle()
{
	Settings->setValueToGroup(kGroup, QStringLiteral("CardBack"), playingcards::style().back);
	Settings->setValueToGroup(kGroup, QStringLiteral("CardFace"), playingcards::style().face);
	Settings->setValueToGroup(kGroup, QStringLiteral("CardTable"), playingcards::style().table);
}

QString backName(int back)
{
	switch (back) {
	case Style::BlueLattice: return QObject::tr("Blue lattice");
	case Style::RedLattice: return QObject::tr("Red lattice");
	case Style::GreenRings: return QObject::tr("Green rings");
	case Style::Sunset: return QObject::tr("Sunset");
	case Style::Night: return QObject::tr("Starry night");
	}
	return QString();
}

QString faceName(int face)
{
	switch (face) {
	case Style::Classic: return QObject::tr("Classic");
	case Style::LargeIndex: return QObject::tr("Large index");
	case Style::FourColor: return QObject::tr("Four colours");
	}
	return QString();
}

QString tableName(int table)
{
	switch (table) {
	case Style::GreenFelt: return QObject::tr("Green felt");
	case Style::BlueFelt: return QObject::tr("Blue felt");
	case Style::RedFelt: return QObject::tr("Red felt");
	case Style::DarkWood: return QObject::tr("Dark wood");
	}
	return QString();
}

QColor suitColor(int suit)
{
	if (playingcards::style().face == Style::FourColor) {
		switch (suit) {
		case Clubs: return QColor(0x1b, 0x8a, 0x3a);
		case Diamonds: return QColor(0x1f, 0x5f, 0xbf);
		case Hearts: return QColor(0xc8, 0x10, 0x2e);
		default: return QColor(0x15, 0x15, 0x15);
		}
	}
	return (suit == Hearts || suit == Diamonds) ? QColor(0xc8, 0x10, 0x2e) : QColor(0x15, 0x15, 0x15);
}

void paintSuit(QPainter &p, const QRectF &r, int suit, const QColor &color)
{
	p.save();
	p.translate(r.topLeft());
	p.scale(r.width(), r.height());
	p.setPen(Qt::NoPen);
	p.setBrush(color);
	p.drawPath(unitSuit(suit));
	p.restore();
}

void paintTable(QPainter &p, const QRectF &r, int table)
{
	p.save();
	if (table == Style::DarkWood) {
		QLinearGradient g(r.topLeft(), r.bottomRight());
		g.setColorAt(0, QColor(0x5a, 0x37, 0x22));
		g.setColorAt(1, QColor(0x2c, 0x18, 0x0d));
		p.fillRect(r, g);
		// Wood grain
		p.setRenderHint(QPainter::Antialiasing);
		for (int i = 0; i < 40; ++i) {
			const qreal y = r.top() + r.height() * i / 40.0;
			QPainterPath grain;
			grain.moveTo(r.left(), y);
			for (int x = 0; x <= 20; ++x)
				grain.lineTo(r.left() + r.width() * x / 20.0, y + 6 * std::sin(x * 0.7 + i * 1.3));
			p.setPen(QPen(QColor(0, 0, 0, i % 3 ? 22 : 40), 1.2));
			p.drawPath(grain);
		}
		QRadialGradient light(r.center(), std::max(r.width(), r.height()) * 0.7);
		light.setColorAt(0, QColor(255, 220, 170, 40));
		light.setColorAt(1, QColor(0, 0, 0, 90));
		p.fillRect(r, light);
	} else {
		QColor c0, c1, c2;
		switch (table) {
		case Style::BlueFelt: c0 = QColor(0x2a, 0x6f, 0xb0); c1 = QColor(0x17, 0x4a, 0x80); c2 = QColor(0x0b, 0x22, 0x40); break;
		case Style::RedFelt: c0 = QColor(0xa8, 0x32, 0x3a); c1 = QColor(0x6e, 0x1d, 0x24); c2 = QColor(0x33, 0x09, 0x0d); break;
		default: c0 = QColor(0x22, 0x84, 0x4f); c1 = QColor(0x15, 0x5c, 0x37); c2 = QColor(0x0a, 0x2c, 0x1b); break;
		}
		QRadialGradient g(r.center(), std::max(r.width(), r.height()) * 0.75);
		g.setColorAt(0, c0);
		g.setColorAt(0.65, c1);
		g.setColorAt(1, c2);
		p.fillRect(r, g);
	}
	p.restore();
}

void paintBack(QPainter &p, const QRectF &r)
{
	paintBack(p, r, playingcards::style().back);
}

void paintBack(QPainter &p, const QRectF &r, int back)
{
	p.save();
	p.setRenderHint(QPainter::Antialiasing);
	const qreal w = r.width();
	const qreal radius = w * 0.08;
	p.setPen(Qt::NoPen);
	p.setBrush(QColor(0, 0, 0, 60));
	p.drawRoundedRect(r.translated(w * 0.025, w * 0.035), radius, radius);
	p.setPen(QPen(QColor(0, 0, 0, 110), 1));
	p.setBrush(Qt::white);
	p.drawRoundedRect(r, radius, radius);

	const QRectF in = r.adjusted(w * 0.07, w * 0.07, -w * 0.07, -w * 0.07);
	QPainterPath clip;
	clip.addRoundedRect(in, radius * 0.6, radius * 0.6);
	p.setClipPath(clip);
	p.setPen(Qt::NoPen);

	auto lattice = [&](const QColor &base) {
		p.fillRect(in, base);
		const qreal step = std::max<qreal>(4, w * 0.11);
		p.setPen(QPen(QColor(255, 255, 255, 70), std::max<qreal>(1, w * 0.012)));
		for (qreal x = in.left() - in.height(); x < in.right() + in.height(); x += step) {
			p.drawLine(QPointF(x, in.top()), QPointF(x + in.height(), in.bottom()));
			p.drawLine(QPointF(x, in.bottom()), QPointF(x + in.height(), in.top()));
		}
		// Emblem
		p.setPen(QPen(QColor(255, 255, 255, 200), std::max<qreal>(1, w * 0.02)));
		p.setBrush(base.darker(115));
		const QRectF em(in.center().x() - w * 0.2, in.center().y() - w * 0.2, w * 0.4, w * 0.4);
		p.drawEllipse(em);
		paintSuit(p, em.adjusted(w * 0.09, w * 0.09, -w * 0.09, -w * 0.09), Hearts, QColor(255, 255, 255, 230));
	};

	switch (back) {
	case Style::RedLattice:
		lattice(QColor(0xa3, 0x20, 0x1e));
		break;
	case Style::GreenRings: {
		p.fillRect(in, QColor(0x1f, 0x7a, 0x46));
		p.setBrush(Qt::NoBrush);
		p.setPen(QPen(QColor(255, 255, 255, 60), std::max<qreal>(1, w * 0.015)));
		const qreal step = std::max<qreal>(5, w * 0.16);
		for (qreal y = in.top(); y < in.bottom() + step; y += step)
			for (qreal x = in.left(); x < in.right() + step; x += step)
				p.drawEllipse(QPointF(x, y), step * 0.62, step * 0.62);
		break;
	}
	case Style::Sunset: {
		QLinearGradient g(in.topLeft(), in.bottomLeft());
		g.setColorAt(0, QColor(0xff, 0xa2, 0x45));
		g.setColorAt(0.55, QColor(0xe2, 0x4b, 0x63));
		g.setColorAt(1, QColor(0x5a, 0x23, 0x7a));
		p.fillRect(in, g);
		p.setBrush(QColor(255, 236, 170));
		p.drawEllipse(QPointF(in.center().x(), in.top() + in.height() * 0.45), w * 0.2, w * 0.2);
		p.setBrush(QColor(0x5a, 0x23, 0x7a, 200));
		for (int i = 0; i < 5; ++i) {
			const qreal y = in.top() + in.height() * (0.5 + i * 0.1);
			p.drawRect(QRectF(in.left(), y, in.width(), in.height() * 0.03 + i * w * 0.008));
		}
		break;
	}
	case Style::Night: {
		QLinearGradient g(in.topLeft(), in.bottomLeft());
		g.setColorAt(0, QColor(0x0d, 0x16, 0x36));
		g.setColorAt(1, QColor(0x1d, 0x2f, 0x63));
		p.fillRect(in, g);
		// Fixed pseudo-random stars so every card looks the same.
		uint32_t seed = 12345;
		auto rnd = [&seed]() { seed = seed * 1103515245u + 12345u; return (seed >> 16) / 65535.0; };
		p.setBrush(QColor(255, 255, 255, 220));
		for (int i = 0; i < 40; ++i) {
			const QPointF pt(in.left() + rnd() * in.width(), in.top() + rnd() * in.height());
			p.drawEllipse(pt, w * 0.008 + rnd() * w * 0.012, w * 0.008 + rnd() * w * 0.012);
		}
		const QPointF moon(in.center().x() + w * 0.08, in.center().y() - w * 0.1);
		p.setBrush(QColor(255, 244, 200));
		p.drawEllipse(moon, w * 0.16, w * 0.16);
		p.setBrush(QColor(0x13, 0x1f, 0x48));
		p.drawEllipse(moon + QPointF(w * 0.07, -w * 0.04), w * 0.14, w * 0.14);
		break;
	}
	default:
		lattice(QColor(0x1e, 0x4f, 0xa3));
		break;
	}
	p.restore();
}

void paintFace(QPainter &p, const QRectF &r, int card, bool dim, bool glow)
{
	if (!validCard(card)) { paintBack(p, r); return; }
	p.save();
	p.setRenderHint(QPainter::Antialiasing);
	p.setRenderHint(QPainter::TextAntialiasing);
	const qreal w = r.width(), h = r.height();
	const qreal radius = w * 0.08;
	const int suit = suitOf(card), rank = rankOf(card);
	const QColor color = suitColor(suit);

	p.setPen(Qt::NoPen);
	p.setBrush(QColor(0, 0, 0, 60));
	p.drawRoundedRect(r.translated(w * 0.025, w * 0.035), radius, radius);
	if (glow) {
		for (int i = 3; i >= 1; --i) {
			p.setPen(QPen(QColor(255, 215, 64, 55 * i), w * 0.03 * (4 - i)));
			p.setBrush(Qt::NoBrush);
			p.drawRoundedRect(r, radius, radius);
		}
	}
	QLinearGradient body(r.topLeft(), r.bottomRight());
	body.setColorAt(0, Qt::white);
	body.setColorAt(1, QColor(0xf3, 0xf2, 0xec));
	p.setPen(QPen(QColor(0x8c, 0x8c, 0x8c), 1));
	p.setBrush(body);
	p.drawRoundedRect(r, radius, radius);

	// Corner index (top-left, and turned around bottom-right)
	const bool large = playingcards::style().face == Style::LargeIndex;
	QFont f(QStringLiteral("Georgia"));
	f.setBold(true);
	f.setPixelSize(std::max(7, int(h * (large ? 0.2 : 0.135))));
	const qreal idxW = w * (large ? 0.36 : 0.26);
	const QRectF rankRect(r.left() + w * 0.03, r.top() + h * 0.02, idxW, f.pixelSize() * 1.1);
	const qreal pipS = w * (large ? 0.2 : 0.14);
	const QRectF pipRect(rankRect.center().x() - pipS / 2, rankRect.bottom(), pipS, pipS * 1.05);
	for (int corner = 0; corner < 2; ++corner) {
		p.save();
		if (corner == 1) { p.translate(r.center()); p.rotate(180); p.translate(-r.center()); }
		p.setFont(f);
		p.setPen(color);
		p.drawText(rankRect, Qt::AlignCenter, rankText(rank));
		paintSuit(p, pipRect, suit, color);
		p.restore();
	}

	// Centre
	if (w >= 36) {
		const qreal cx = r.center().x(), cy = r.center().y();
		if (rank == 12) {
			const qreal s = w * (suit == Spades ? 0.5 : 0.42);
			paintSuit(p, QRectF(cx - s / 2, cy - s / 2, s, s * 1.05), suit, color);
			if (suit == Spades) {
				p.setPen(QPen(color, w * 0.015));
				p.setBrush(Qt::NoBrush);
				p.drawEllipse(QPointF(cx, cy + s * 0.03), s * 0.68, s * 0.68);
			}
		} else if (rank >= 9) {
			// Court card: framed panel with a big letter and the suit.
			const QRectF frame(r.left() + w * (large ? 0.33 : 0.22), r.top() + h * 0.12,
			                   w * (large ? 0.45 : 0.56), h * 0.76);
			QLinearGradient g(frame.topLeft(), frame.bottomLeft());
			QColor tint = color;
			tint.setAlpha(28);
			g.setColorAt(0, mix(QColor(0xfb, 0xf6, 0xe4), tint, 0.5));
			g.setColorAt(1, QColor(0xf6, 0xee, 0xd2));
			p.setPen(QPen(color, std::max<qreal>(1, w * 0.012)));
			p.setBrush(g);
			p.drawRoundedRect(frame, w * 0.03, w * 0.03);
			// little corner diamonds
			for (const QPointF &c : { frame.topLeft(), frame.topRight(), frame.bottomLeft(), frame.bottomRight() }) {
				const QPointF in = c + QPointF(c.x() < frame.center().x() ? w * 0.05 : -w * 0.05,
				                               c.y() < frame.center().y() ? w * 0.05 : -w * 0.05);
				paintSuit(p, QRectF(in.x() - w * 0.025, in.y() - w * 0.025, w * 0.05, w * 0.05), Diamonds, color);
			}
			// Crown for kings and queens
			if (rank >= 10) {
				const qreal cw = frame.width() * 0.5, ch = frame.height() * 0.11;
				const qreal x0 = frame.center().x() - cw / 2, y0 = frame.top() + frame.height() * 0.08;
				QPolygonF crown;
				crown << QPointF(x0, y0 + ch) << QPointF(x0, y0 + ch * 0.25) << QPointF(x0 + cw * 0.25, y0 + ch * 0.65)
				      << QPointF(x0 + cw * 0.5, y0) << QPointF(x0 + cw * 0.75, y0 + ch * 0.65)
				      << QPointF(x0 + cw, y0 + ch * 0.25) << QPointF(x0 + cw, y0 + ch);
				p.setPen(QPen(color.darker(120), 1));
				p.setBrush(rank == 11 ? QColor(0xe6, 0xb8, 0x2e) : QColor(0xf0, 0xcf, 0x63));
				p.drawPolygon(crown);
			}
			QFont big(QStringLiteral("Georgia"));
			big.setBold(true);
			big.setPixelSize(std::max(8, int(frame.height() * 0.36)));
			p.setFont(big);
			p.setPen(color);
			p.drawText(QRectF(frame.left(), frame.top() + frame.height() * 0.16, frame.width(), frame.height() * 0.42),
			           Qt::AlignCenter, rankText(rank));
			const qreal s = frame.width() * 0.42;
			paintSuit(p, QRectF(frame.center().x() - s / 2, frame.top() + frame.height() * 0.6, s, s * 1.05), suit, color);
		} else {
			// Number card pips (2..10)
			static const QVector<QVector<QPointF>> layouts = {
				{ {0.5, 0}, {0.5, 1} },
				{ {0.5, 0}, {0.5, 0.5}, {0.5, 1} },
				{ {0, 0}, {1, 0}, {0, 1}, {1, 1} },
				{ {0, 0}, {1, 0}, {0.5, 0.5}, {0, 1}, {1, 1} },
				{ {0, 0}, {1, 0}, {0, 0.5}, {1, 0.5}, {0, 1}, {1, 1} },
				{ {0, 0}, {1, 0}, {0.5, 0.25}, {0, 0.5}, {1, 0.5}, {0, 1}, {1, 1} },
				{ {0, 0}, {1, 0}, {0.5, 0.25}, {0, 0.5}, {1, 0.5}, {0.5, 0.75}, {0, 1}, {1, 1} },
				{ {0, 0}, {1, 0}, {0, 1.0 / 3}, {1, 1.0 / 3}, {0.5, 0.5}, {0, 2.0 / 3}, {1, 2.0 / 3}, {0, 1}, {1, 1} },
				{ {0, 0}, {1, 0}, {0.5, 1.0 / 6}, {0, 1.0 / 3}, {1, 1.0 / 3}, {0, 2.0 / 3}, {1, 2.0 / 3}, {0.5, 5.0 / 6}, {0, 1}, {1, 1} },
			};
			const qreal s = w * (large ? 0.17 : 0.19);
			const QRectF area(r.left() + w * (large ? 0.40 : 0.30), r.top() + h * 0.17,
			                  w * (large ? 0.30 : 0.40), h * 0.66 - s);
			for (const QPointF &pt : layouts[rank]) {
				const QPointF c(area.left() + pt.x() * area.width(), area.top() + pt.y() * area.height() + s / 2);
				p.save();
				p.translate(c);
				if (pt.y() > 0.5) p.rotate(180);
				paintSuit(p, QRectF(-s / 2, -s / 2, s, s * 1.05), suit, color);
				p.restore();
			}
		}
	}

	if (dim) {
		p.setPen(Qt::NoPen);
		p.setBrush(QColor(20, 30, 25, 120));
		p.drawRoundedRect(r, radius, radius);
	}
	p.restore();
}


/* ======================================================================== */
/* Table cloth                                                               */

CardTableFelt::CardTableFelt(QWidget *parent) : QWidget(parent)
{
	setAttribute(Qt::WA_OpaquePaintEvent);
}

void CardTableFelt::paintEvent(QPaintEvent *)
{
	QPainter p(this);
	paintTable(p, rect(), playingcards::style().table);
	p.setRenderHint(QPainter::Antialiasing);
	p.setPen(QPen(QColor(255, 255, 255, 26), 2));
	p.setBrush(Qt::NoBrush);
	const QRectF r = rect();
	p.drawRoundedRect(r.adjusted(r.width() * 0.04, r.height() * 0.05, -r.width() * 0.04, -r.height() * 0.05),
	                  r.height() * 0.18, r.height() * 0.18);
}

/* ======================================================================== */
/* Card preview (Appearance dialog)                                          */

CardPreview::CardPreview(QWidget *parent) : QWidget(parent)
{
	setCursor(Qt::PointingHandCursor);
	setMinimumSize(96, 128);
}

void CardPreview::paintEvent(QPaintEvent *)
{
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	const QRectF tile = QRectF(rect()).adjusted(3, 3, -3, -22);
	if (mSelected) {
		p.setPen(QPen(QColor(0xff, 0xc9, 0x3c), 3));
		p.setBrush(QColor(0xff, 0xc9, 0x3c, 40));
		p.drawRoundedRect(QRectF(rect()).adjusted(1.5, 1.5, -1.5, -1.5), 10, 10);
	}
	const qreal ch = tile.height() * 0.86, cw = ch * 0.7;
	const QRectF card(tile.center().x() - cw / 2, tile.center().y() - ch / 2, cw, ch);
	QString label;
	switch (mKind) {
	case BackPreview:
		paintBack(p, card, mValue);
		label = backName(mValue);
		break;
	case FacePreview: {
		const int saved = playingcards::style().face;
		playingcards::style().face = mValue;
		// Two overlapping cards show colours and index size.
		paintFace(p, card.translated(-cw * 0.22, 0), Diamonds * 13 + 11);
		paintFace(p, card.translated(cw * 0.22, ch * 0.04), Clubs * 13 + 5);
		playingcards::style().face = saved;
		label = faceName(mValue);
		break;
	}
	case TablePreview: {
		QPainterPath clip;
		clip.addRoundedRect(tile.adjusted(4, 8, -4, -8), 8, 8);
		p.save();
		p.setClipPath(clip);
		paintTable(p, tile, mValue);
		p.restore();
		paintFace(p, QRectF(tile.center().x() - cw * 0.3, tile.center().y() - ch * 0.3, cw * 0.6, ch * 0.6),
		                 Hearts * 13 + 12);
		label = tableName(mValue);
		break;
	}
	}
	p.setPen(palette().color(QPalette::WindowText));
	p.drawText(QRectF(0, height() - 20, width(), 18), Qt::AlignCenter, label);
}

void CardPreview::mousePressEvent(QMouseEvent *e)
{
	if (e->button() == Qt::LeftButton) emit clicked();
}

/* ======================================================================== */
/* Hand fan                                                                  */

namespace { constexpr qreal kLiftMax = 28; }

CardFan::CardFan(QWidget *parent) : QWidget(parent)
{
	setMouseTracking(true);
	mAnim.setInterval(16);
	connect(&mAnim, &QTimer::timeout, this, &CardFan::animate);
}

void CardFan::setCards(const QVector<int> &cards, const QSet<int> &clickable, const QSet<int> &selected,
                       const QSet<int> &badged, bool active)
{
	QVector<qreal> lift(cards.size(), 0);
	for (int i = 0; i < cards.size(); ++i) {
		const int old = mCards.indexOf(cards[i]);
		if (old >= 0 && old < mLift.size()) lift[i] = mLift[old];
	}
	mCards = cards;
	mLift = lift;
	mClickable = clickable;
	mSelected = selected;
	mBadged = badged;
	mActive = active;
	mHover = indexAt(mapFromGlobal(QCursor::pos()));
	mAnim.start();
	update();
}

QRectF CardFan::cardRect(int index, qreal lift) const
{
	const qreal h = std::min<qreal>(height() - kLiftMax - 8, 175);
	const qreal w = h * 0.7;
	const int n = mCards.size();
	const qreal step = n > 1 ? std::min<qreal>(w * 0.62, (width() - 20 - w) / (n - 1)) : 0;
	const qreal total = w + step * std::max(0, n - 1);
	return QRectF((width() - total) / 2 + index * step, kLiftMax + 4 - lift, w, h);
}

int CardFan::indexAt(const QPoint &pos) const
{
	for (int i = mCards.size() - 1; i >= 0; --i) {
		QRectF r = cardRect(i, mLift.value(i));
		r.setBottom(height());
		if (r.contains(pos)) return i;
	}
	return -1;
}

void CardFan::animate()
{
	bool moving = false;
	for (int i = 0; i < mCards.size(); ++i) {
		const int c = mCards[i];
		qreal target = 0;
		if (mSelected.contains(c)) target = kLiftMax;
		else if (mActive && mClickable.contains(c)) target = (i == mHover) ? 16 : 4;
		qreal &l = mLift[i];
		if (std::abs(target - l) > 0.4) { l += (target - l) * 0.3; moving = true; }
		else l = target;
	}
	update();
	if (!moving) mAnim.stop();
}

void CardFan::paintEvent(QPaintEvent *)
{
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	for (int i = 0; i < mCards.size(); ++i) {
		const int c = mCards[i];
		const QRectF r = cardRect(i, mLift.value(i));
		const bool clickable = mClickable.contains(c);
		paintFace(p, r, c, mActive && !clickable && !mSelected.contains(c),
		          mSelected.contains(c) || (mActive && clickable && i == mHover));
		if (mBadged.contains(c)) {
			const QRectF badge(r.right() - r.width() * 0.34, r.top() + r.height() * 0.42, r.width() * 0.3, r.width() * 0.16);
			p.setPen(Qt::NoPen);
			p.setBrush(QColor(0xff, 0xc9, 0x3c));
			p.drawRoundedRect(badge, badge.height() / 2, badge.height() / 2);
			QFont f = font();
			f.setBold(true);
			f.setPixelSize(std::max(7, int(badge.height() * 0.7)));
			p.setFont(f);
			p.setPen(QColor(0x3a, 0x2a, 0x00));
			p.drawText(badge, Qt::AlignCenter, tr("NEW"));
		}
	}
}

void CardFan::mouseMoveEvent(QMouseEvent *e)
{
	const int idx = indexAt(e->pos());
	if (idx == mHover) return;
	mHover = idx;
	setCursor(idx >= 0 && mActive && mClickable.contains(mCards[idx]) ? Qt::PointingHandCursor : Qt::ArrowCursor);
	mAnim.start();
}

void CardFan::mousePressEvent(QMouseEvent *e)
{
	if (e->button() != Qt::LeftButton) return;
	const int idx = indexAt(e->pos());
	if (idx >= 0 && mActive && mClickable.contains(mCards[idx])) emit cardClicked(mCards[idx]);
}

void CardFan::mouseDoubleClickEvent(QMouseEvent *e)
{
	if (e->button() != Qt::LeftButton) return;
	const int idx = indexAt(e->pos());
	if (idx >= 0 && mActive && mClickable.contains(mCards[idx])) emit cardDoubleClicked(mCards[idx]);
}

void CardFan::leaveEvent(QEvent *)
{
	mHover = -1;
	mAnim.start();
}

/* ======================================================================== */
/* Player plate                                                              */

PlayerPlate::PlayerPlate(QWidget *parent) : QWidget(parent)
{
	mPulse.setInterval(50);
	connect(&mPulse, &QTimer::timeout, this, [this] { ++mPulsePhase; update(); });
}

QSize PlayerPlate::sizeHint() const { return mSide == Top ? QSize(420, 160) : QSize(190, 320); }
QSize PlayerPlate::minimumSizeHint() const { return mSide == Top ? QSize(260, 130) : QSize(150, 230); }

void PlayerPlate::setPlayer(const QString &name, const QPixmap &avatar, int cards, const QString &info,
                            bool turn, const QString &badge, bool connected)
{
	mPresent = true;
	mName = name;
	mAvatar = avatar;
	mCards = cards;
	mInfo = info;
	mTurn = turn;
	mBadge = badge;
	mConnected = connected;
	if (turn) mPulse.start(); else mPulse.stop();
	update();
}

void PlayerPlate::clearPlayer()
{
	mPresent = false;
	mPulse.stop();
	update();
}

void PlayerPlate::paintEvent(QPaintEvent *)
{
	if (!mPresent) return;
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	if (!mConnected) p.setOpacity(0.5);
	const qreal pulse = 0.5 + 0.5 * std::sin(mPulsePhase * 0.2);
	const qreal pw = std::min<qreal>(width() - 8, 220);
	const QRectF plate((width() - pw) / 2, 4, pw, 54);

	const int shown = std::min(mCards, 16);
	if (mSide == Top) {
		const qreal h = std::min<qreal>(height() - plate.bottom() - 10, 90), w = h * 0.7;
		const qreal step = shown > 1 ? std::min<qreal>(w * 0.35, (width() - 20 - w) / (shown - 1)) : 0;
		qreal x = (width() - (w + step * std::max(0, shown - 1))) / 2;
		for (int i = 0; i < shown; ++i, x += step) paintBack(p, QRectF(x, plate.bottom() + 6, w, h));
	} else {
		const qreal cw = std::min<qreal>(width() * 0.44, 70), ch = cw * 0.7;
		const qreal top = plate.bottom() + 10;
		const qreal step = shown > 1 ? std::min<qreal>(ch * 0.4, (height() - top - 10 - ch) / (shown - 1)) : 0;
		for (int i = 0; i < shown; ++i) {
			p.save();
			p.translate(width() / 2.0, top + ch / 2 + i * step);
			p.rotate(mSide == Left ? 90 : -90);
			paintBack(p, QRectF(-ch / 2, -cw / 2, ch, cw));
			p.restore();
		}
	}

	p.setPen(QPen(mTurn ? QColor(255, 215, 70, int(160 + 95 * pulse)) : QColor(255, 255, 255, 50), mTurn ? 3 : 1));
	p.setBrush(QColor(10, 15, 20, 200));
	p.drawRoundedRect(plate, 12, 12);
	const QRectF av(plate.left() + 8, plate.top() + 7, 40, 40);
	if (!mAvatar.isNull()) p.drawPixmap(av.toRect(), mAvatar);
	p.setPen(QPen(QColor(255, 255, 255, 150), 1.5));
	p.setBrush(Qt::NoBrush);
	p.drawEllipse(av);

	const QRectF text(av.right() + 8, plate.top() + 6, plate.right() - av.right() - 14, 20);
	QFont f = font();
	f.setBold(true);
	f.setPixelSize(13);
	p.setFont(f);
	p.setPen(Qt::white);
	p.drawText(text, Qt::AlignLeft | Qt::AlignVCenter, p.fontMetrics().elidedText(mName, Qt::ElideRight, int(text.width())));
	f.setBold(false);
	f.setPixelSize(11);
	p.setFont(f);
	p.setPen(QColor(220, 228, 224));
	QString info = mInfo;
	if (!mConnected) info += QStringLiteral("  ·  ") + tr("offline");
	p.drawText(text.translated(0, 21), Qt::AlignLeft | Qt::AlignVCenter,
	           p.fontMetrics().elidedText(info, Qt::ElideRight, int(text.width())));

	if (!mBadge.isEmpty()) {
		f.setBold(true);
		p.setFont(f);
		const qreal bw = p.fontMetrics().horizontalAdvance(mBadge) + 20;
		const QRectF badge(plate.right() - bw, plate.bottom() - 8, bw, 22);
		p.setPen(Qt::NoPen);
		p.setBrush(QColor(0x2f, 0xa8, 0x4f));
		p.drawRoundedRect(badge, 11, 11);
		p.setPen(Qt::white);
		p.drawText(badge, Qt::AlignCenter, mBadge);
	}
}

} // namespace playingcards
