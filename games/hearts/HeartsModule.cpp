/*******************************************************************************
 * games/hearts/HeartsModule.cpp                                               *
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

// Registers Hearts with RetroGames. The only link between the game and the core.

#include "core/GameModule.h"
#include "core/GameRegistry.h"

#include "HeartsEngine.h"
#include "HeartsGame.h"

#include <QCoreApplication>

static void initHeartsResources()
{
	// Outside any namespace: Q_INIT_RESOURCE declares a global function.
	Q_INIT_RESOURCE(RetroGames_hearts);
}

class HeartsModule : public GameModule
{
public:
	QString id() const override { return QStringLiteral("hearts"); }
	QString name() const override { return QCoreApplication::translate("Hearts", "Hearts"); }
	QString description() const override
	{
		return QCoreApplication::translate("Hearts",
		        "The classic trick-taking card game for 4 players. Pass three cards, "
		        "avoid hearts and the queen of spades – or take them all and shoot "
		        "the moon! Lowest score wins.");
	}
	QIcon icon() const override
	{
		initHeartsResources();
		return QIcon(QStringLiteral(":/games/hearts/images/hearts.svg"));
	}
	int minPlayers() const override { return hearts::kPlayers; }
	int maxPlayers() const override { return hearts::kPlayers; }
	bool supportsBots() const override { return true; }
	QString soundSetting() const override { return QStringLiteral("HeartsSound"); }
	int protocolVersion() const override { return 1; }

	GameInstance *createInstance(GameSessionApi *session, QObject *parent) const override
	{
		return new hearts::HeartsGame(session, parent);
	}
};

RETROGAMES_REGISTER_GAME(HeartsModule)
