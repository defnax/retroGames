/*******************************************************************************
 * games/onecard/OneCardModule.cpp                                             *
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

// Registers One Card with RetroGames. This file is the only link between the
// game and the core.

#include "core/GameModule.h"
#include "core/GameRegistry.h"

#include "OneCardEngine.h"
#include "OneCardGame.h"

#include <QCoreApplication>

static void initOneCardResources()
{
	// Outside any namespace: Q_INIT_RESOURCE declares a global function.
	Q_INIT_RESOURCE(RetroGames_onecard);
}

class OneCardModule : public GameModule
{
public:
	QString id() const override { return QStringLiteral("onecard"); }
	QString name() const override { return QCoreApplication::translate("OneCard", "One Card"); }
	QString description() const override
	{
		return QCoreApplication::translate("OneCard",
		        "Fast card game for 2 to 4 players. Match the colour or the symbol, "
		        "hit the next player with Skip, Reverse and Draw cards, and don't "
		        "forget to call ONE!");
	}
	QIcon icon() const override
	{
		initOneCardResources();
		return QIcon(QStringLiteral(":/games/onecard/images/onecard.svg"));
	}
	int minPlayers() const override { return onecard::kMinPlayers; }
	int maxPlayers() const override { return onecard::kMaxPlayers; }
	bool supportsBots() const override { return true; }
	QString soundSetting() const override { return QStringLiteral("OneCardSound"); }
	int protocolVersion() const override { return 1; }

	GameInstance *createInstance(GameSessionApi *session, QObject *parent) const override
	{
		return new onecard::OneCardGame(session, parent);
	}
};

RETROGAMES_REGISTER_GAME(OneCardModule)
