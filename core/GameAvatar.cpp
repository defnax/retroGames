/*******************************************************************************
 * core/GameAvatar.cpp                                                         *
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

#include "core/GameAvatar.h"

#include "gui/gxs/GxsIdDetails.h"

#include <QPainter>
#include <QPainterPath>

#include <retroshare/rsidentity.h>

namespace GameAvatar {

QPixmap round(const QPixmap &pixmap, int size)
{
	QPixmap out(size, size);
	out.fill(Qt::transparent);
	if (pixmap.isNull()) return out;
	const QPixmap scaled = pixmap.scaled(size, size, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
	QPainter p(&out);
	p.setRenderHint(QPainter::Antialiasing);
	p.setRenderHint(QPainter::SmoothPixmapTransform);
	QPainterPath clip;
	clip.addEllipse(QRectF(0, 0, size, size));
	p.setClipPath(clip);
	p.drawPixmap((size - scaled.width()) / 2, (size - scaled.height()) / 2, scaled);
	return out;
}

QPixmap bot(int size)
{
	QPixmap out(size, size);
	out.fill(Qt::transparent);
	QPainter p(&out);
	p.setRenderHint(QPainter::Antialiasing);
	const qreal s = size;
	p.setPen(Qt::NoPen);
	p.setBrush(QColor(0x5b, 0x6b, 0x8c));
	p.drawEllipse(QRectF(0, 0, s, s));
	// Head with antenna, two eyes and a mouth grille.
	p.setBrush(QColor(0xe8, 0xec, 0xf4));
	p.drawRoundedRect(QRectF(s * 0.22, s * 0.30, s * 0.56, s * 0.46), s * 0.1, s * 0.1);
	p.drawRect(QRectF(s * 0.48, s * 0.16, s * 0.04, s * 0.14));
	p.drawEllipse(QRectF(s * 0.44, s * 0.10, s * 0.12, s * 0.12));
	p.setBrush(QColor(0x2f, 0x7d, 0xe1));
	p.drawEllipse(QRectF(s * 0.31, s * 0.40, s * 0.12, s * 0.12));
	p.drawEllipse(QRectF(s * 0.57, s * 0.40, s * 0.12, s * 0.12));
	p.setBrush(QColor(0x5b, 0x6b, 0x8c));
	p.drawRoundedRect(QRectF(s * 0.34, s * 0.60, s * 0.32, s * 0.07), s * 0.03, s * 0.03);
	return out;
}

QPixmap forId(const QString &gxsId, int size)
{
	if (gxsId.isEmpty()) return bot(size);
	const RsGxsId id(gxsId.toStdString());
	if (id.isNull()) return bot(size);

	QPixmap pix;
	RsIdentityDetails details;
	if (rsIdentity && rsIdentity->getIdDetails(id, details) && details.mAvatar.mSize > 0
	        && GxsIdDetails::loadPixmapFromData(details.mAvatar.mData, details.mAvatar.mSize, pix,
	                                            size > 48 ? GxsIdDetails::LARGE : GxsIdDetails::MEDIUM)
	        && !pix.isNull())
		return round(pix, size);
	return round(GxsIdDetails::makeDefaultIcon(id, size > 48 ? GxsIdDetails::LARGE : GxsIdDetails::MEDIUM), size);
}

} // namespace GameAvatar
