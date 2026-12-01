/*******************************************************************************
 * games/rummy/RummyModule.cpp                                                 *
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

// Registers Rummy with RetroGames. The only link between the game and the core.

#include "core/GameModule.h"
#include "core/GameRegistry.h"

#include "RummyEngine.h"
#include "RummyGame.h"

#include <QCoreApplication>

static void initRummyResources()
{
	// Outside any namespace: Q_INIT_RESOURCE declares a global function.
	Q_INIT_RESOURCE(RetroGames_rummy);
}

class RummyModule : public GameModule
{
public:
	QString id() const override { return QStringLiteral("rummy"); }
	QString name() const override { return QCoreApplication::translate("Rummy", "Rummy"); }
	QString description() const override
	{
		return QCoreApplication::translate("Rummy",
		        "Classic Rummy for 2 to 4 players. Draw, build sets and runs, lay off "
		        "on any meld on the table and be the first to empty your hand – "
		        "go out in one turn for a double-scoring \"Rummy!\"");
	}
	QIcon icon() const override
	{
		initRummyResources();
		return QIcon(QStringLiteral(":/games/rummy/images/rummy.svg"));
	}
	int minPlayers() const override { return rummy::kMinPlayers; }
	int maxPlayers() const override { return rummy::kMaxPlayers; }
	bool supportsBots() const override { return true; }
	QString soundSetting() const override { return QStringLiteral("RummySound"); }
	int protocolVersion() const override { return 1; }

	GameInstance *createInstance(GameSessionApi *session, QObject *parent) const override
	{
		return new rummy::RummyGame(session, parent);
	}
};

RETROGAMES_REGISTER_GAME(RummyModule)
