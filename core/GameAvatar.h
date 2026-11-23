/*******************************************************************************
 * core/GameAvatar.h                                                           *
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

// Pictures for players, usable by games without touching RetroShare APIs.
// GUI thread only.

#pragma once

#include <QPixmap>
#include <QString>

namespace GameAvatar {

// The identity's avatar, or RetroShare's identicon for it when it has none
// (or is not known yet). An empty id gives the computer player picture.
QPixmap forId(const QString &gxsId, int size);

// Picture used for computer players.
QPixmap bot(int size);

// size x size, cropped to a circle.
QPixmap round(const QPixmap &pixmap, int size);

} // namespace GameAvatar
