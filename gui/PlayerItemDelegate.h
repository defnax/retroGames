/*******************************************************************************
 * gui/PlayerItemDelegate.h                                                    *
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

// Two-line player rows for the lobby lists:
//   [tick] (avatar)  Name                         ★  [Ready]
//                    12 games · last played 2 days ago
// A click anywhere on the row ticks or unticks the player for the invitation.

#pragma once

#include <QStyledItemDelegate>

namespace PlayerRoles {
enum {
	Id = Qt::UserRole + 1,   // QString gxs id
	Subtitle,                // QString second line
	Connection,              // int: 0 none, 1 connecting, 2 ready
	Saved,                   // bool: in "My players" (star)
	Dim                      // bool: not a contact (greyed name)
};
}

class PlayerItemDelegate : public QStyledItemDelegate
{
	Q_OBJECT
public:
	explicit PlayerItemDelegate(QObject *parent = nullptr) : QStyledItemDelegate(parent) {}

	void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
	QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override;

protected:
	bool editorEvent(QEvent *event, QAbstractItemModel *model, const QStyleOptionViewItem &option,
	                 const QModelIndex &index) override;

private:
	bool mSkipRelease = false;
};
