/*******************************************************************************
 * games/poker/PokerStyle.cpp                                                  *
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

#include "PokerStyle.h"

#include "gui/settings/rsharesettings.h"

#include <QString>

namespace poker {

namespace {
const QString kGroup = QStringLiteral("RetroGames");
}

TableLook &tableLook()
{
	static TableLook look;
	return look;
}

void loadTableLook()
{
	TableLook &l = tableLook();
	l.layout = Settings->valueFromGroup(kGroup, QStringLiteral("PokerTableLayout"), int(TableLook::PokerTH)).toInt();
	if (l.layout != TableLook::Oval) l.layout = TableLook::PokerTH;
	l.betInside = Settings->valueFromGroup(kGroup, QStringLiteral("PokerBetInside"), false).toBool();
}

void saveTableLook()
{
	const TableLook &l = tableLook();
	Settings->setValueToGroup(kGroup, QStringLiteral("PokerTableLayout"), l.layout);
	Settings->setValueToGroup(kGroup, QStringLiteral("PokerBetInside"), l.betInside);
}

} // namespace poker
