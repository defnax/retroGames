/*******************************************************************************
 * gui/PlayerItemDelegate.cpp                                                  *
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

#include "gui/PlayerItemDelegate.h"

#include <QAbstractItemModel>
#include <QApplication>
#include <QIcon>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

namespace {
constexpr int kRowHeight = 56;
constexpr int kTick = 20;
constexpr int kAvatar = 40;

// The same colour, see-through. Rows are painted as translucent tints over
// whatever the list's background is: RetroShare's dark and light styles are
// style sheets, so the palette's Base colour is not the colour on screen
// (it stays white under the dark style).
QColor alpha(QColor c, qreal a)
{
	c.setAlphaF(a);
	return c;
}
}

QSize PlayerItemDelegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &) const
{
	return QSize(option.rect.width(), kRowHeight);
}

void PlayerItemDelegate::paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
	p->save();
	p->setRenderHint(QPainter::Antialiasing);
	p->setRenderHint(QPainter::TextAntialiasing);

	const QPalette &pal = option.palette;
	// Fonts may be set in pixels (pointSizeF() == -1).
	const qreal pt = option.font.pointSizeF() > 0 ? option.font.pointSizeF() : 9.0;
	const QColor text = pal.color(QPalette::Text); // follows the style sheet
	const QColor accent(0x2f, 0xa8, 0x4f);
	const bool checked = index.data(Qt::CheckStateRole).toInt() == Qt::Checked;
	const bool hover = option.state & QStyle::State_MouseOver;
	const bool selected = option.state & QStyle::State_Selected;

	// Row background: soft card when hovered / selected / ticked.
	const QRectF row = QRectF(option.rect).adjusted(3, 2, -3, -2);
	p->setPen(checked ? QPen(alpha(accent, 0.55), 1) : Qt::NoPen);
	if (checked) {
		p->setBrush(alpha(accent, 0.16));
		p->drawRoundedRect(row, 10, 10);
	}
	if (selected || hover) {
		p->setPen(Qt::NoPen);
		p->setBrush(selected ? alpha(pal.color(QPalette::Highlight), 0.22) : alpha(text, 0.07));
		p->drawRoundedRect(row, 10, 10);
	}

	// Tick circle
	const QRectF tick(row.left() + 10, row.center().y() - kTick / 2.0, kTick, kTick);
	if (checked) {
		p->setPen(Qt::NoPen);
		p->setBrush(accent);
		p->drawEllipse(tick);
		QPainterPath mark;
		mark.moveTo(tick.left() + kTick * 0.27, tick.top() + kTick * 0.52);
		mark.lineTo(tick.left() + kTick * 0.44, tick.top() + kTick * 0.68);
		mark.lineTo(tick.left() + kTick * 0.74, tick.top() + kTick * 0.34);
		p->setPen(QPen(Qt::white, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
		p->setBrush(Qt::NoBrush);
		p->drawPath(mark);
	} else {
		p->setPen(QPen(alpha(text, hover ? 0.6 : 0.4), 1.6));
		p->setBrush(Qt::NoBrush);
		p->drawEllipse(tick);
	}

	// Avatar (already round, see GameAvatar)
	const QRectF av(tick.right() + 12, row.center().y() - kAvatar / 2.0, kAvatar, kAvatar);
	const QIcon icon = qvariant_cast<QIcon>(index.data(Qt::DecorationRole));
	if (!icon.isNull()) p->drawPixmap(av.toRect(), icon.pixmap(kAvatar * 2, kAvatar * 2));

	// Right side: connection pill and saved star
	qreal right = row.right() - 10;
	const int connection = index.data(PlayerRoles::Connection).toInt();
	QFont small = option.font;
	small.setPointSizeF(std::max(7.0, pt - 1));
	if (connection > 0) {
		const QString label = connection == 2 ? tr("Ready") : tr("Connecting…");
		small.setBold(true);
		const QFontMetrics fm(small);
		const qreal w = fm.horizontalAdvance(label) + 20, h = fm.height() + 6;
		const QRectF pill(right - w, row.center().y() - h / 2, w, h);
		p->setPen(Qt::NoPen);
		p->setBrush(connection == 2 ? QColor(0xdf, 0xf5, 0xe6) : QColor(0xe3, 0xee, 0xfc));
		p->drawRoundedRect(pill, h / 2, h / 2);
		p->setFont(small);
		p->setPen(connection == 2 ? QColor(0x1d, 0x7a, 0x3d) : QColor(0x23, 0x5f, 0xae));
		p->drawText(pill, Qt::AlignCenter, label);
		right = pill.left() - 8;
		small.setBold(false);
	}
	if (index.data(PlayerRoles::Saved).toBool()) {
		QFont star = option.font;
		star.setPointSizeF(pt + 3);
		p->setFont(star);
		p->setPen(QColor(0xe0, 0xa8, 0x00));
		const QRectF r(right - 20, row.top(), 20, row.height());
		p->drawText(r, Qt::AlignCenter, QStringLiteral("★"));
		right = r.left() - 4;
	}

	// Name and second line
	const qreal x = av.right() + 12;
	const QRectF textRect(x, row.top() + 6, std::max<qreal>(10, right - x), row.height() - 12);
	QFont nameFont = option.font;
	nameFont.setBold(true);
	nameFont.setPointSizeF(pt + 0.5);
	const bool dim = index.data(PlayerRoles::Dim).toBool();
	p->setFont(nameFont);
	p->setPen(dim ? alpha(text, 0.55) : text);
	const QFontMetrics nfm(nameFont);
	const QString name = nfm.elidedText(index.data(Qt::DisplayRole).toString(), Qt::ElideRight, int(textRect.width()));
	p->drawText(QRectF(textRect.left(), textRect.top(), textRect.width(), textRect.height() / 2),
	            Qt::AlignLeft | Qt::AlignBottom, name);

	p->setFont(small);
	p->setPen(alpha(text, 0.6));
	const QFontMetrics sfm(small);
	const QString sub = sfm.elidedText(index.data(PlayerRoles::Subtitle).toString(), Qt::ElideRight, int(textRect.width()));
	p->drawText(QRectF(textRect.left(), textRect.center().y() + 1, textRect.width(), textRect.height() / 2),
	            Qt::AlignLeft | Qt::AlignTop, sub);
	p->restore();
}

bool PlayerItemDelegate::editorEvent(QEvent *event, QAbstractItemModel *model,
                                     const QStyleOptionViewItem &option, const QModelIndex &index)
{
	if (!(index.flags() & Qt::ItemIsUserCheckable) || !(index.flags() & Qt::ItemIsEnabled))
		return QStyledItemDelegate::editorEvent(event, model, option, index);

	if (event->type() == QEvent::MouseButtonDblClick) {
		mSkipRelease = true; // the first click already toggled it
		return true;
	}
	if (event->type() == QEvent::MouseButtonRelease) {
		auto *me = static_cast<QMouseEvent *>(event);
		if (me->button() != Qt::LeftButton || !option.rect.contains(me->pos())) return false;
		if (mSkipRelease) { mSkipRelease = false; return true; }
		const bool checked = index.data(Qt::CheckStateRole).toInt() == Qt::Checked;
		return model->setData(index, checked ? Qt::Unchecked : Qt::Checked, Qt::CheckStateRole);
	}
	return QStyledItemDelegate::editorEvent(event, model, option, index);
}
