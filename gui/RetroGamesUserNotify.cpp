/*******************************************************************************
 * gui/RetroGamesUserNotify.cpp                                                *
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

#include "gui/RetroGamesUserNotify.h"

#include "gui/RetroGamesPage.h"
#include "gui/MainWindow.h"

RetroGamesUserNotify::RetroGamesUserNotify(RetroGamesPage *page, QObject *parent)
	: UserNotify(parent), mPage(page)
{
	connect(page, &RetroGamesPage::notifyCountChanged, this, &UserNotify::updateIcon);
}

// Tray / notify menu entry: the amber "something new" logo, as RetroChess does.
QIcon RetroGamesUserNotify::getIcon()
{
	return QIcon(QStringLiteral(":/retrogames/images/retrogames-notify.svg"));
}

// Toolbar button: amber while invitations are pending, the normal logo otherwise.
QIcon RetroGamesUserNotify::getMainIcon(bool hasNew)
{
	return QIcon(hasNew ? QStringLiteral(":/retrogames/images/retrogames-notify.svg")
	                    : QStringLiteral(":/retrogames/images/retrogames.svg"));
}

unsigned int RetroGamesUserNotify::getNewCount()
{
	return mPage ? mPage->notifyCount() : 0;
}

void RetroGamesUserNotify::iconClicked()
{
	MainWindow::showWindow(mPage);
}
