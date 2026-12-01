/*******************************************************************************
 * games/tilerummy/TileModule.cpp                                              *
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

// Registers Tile Rummy with RetroGames. The only link between the game and the core.

#include "core/GameModule.h"
#include "core/GameRegistry.h"

#include "TileEngine.h"
#include "TileGame.h"

#include <QCoreApplication>

static void initTileRummyResources()
{
	// Outside any namespace: Q_INIT_RESOURCE declares a global function.
	Q_INIT_RESOURCE(RetroGames_tilerummy);
}

class TileRummyModule : public GameModule
{
public:
	QString id() const override { return QStringLiteral("tilerummy"); }
	QString name() const override { return QCoreApplication::translate("TileRummy", "Tile Rummy"); }
	QString description() const override
	{
		return QCoreApplication::translate("TileRummy",
		        "The rummy game with numbered tiles for 2 to 4 players. Build groups and "
		        "runs, come out with 30 points, then rearrange the whole table to get rid "
		        "of your tiles. First with an empty rack wins the round.");
	}
	QIcon icon() const override
	{
		initTileRummyResources();
		return QIcon(QStringLiteral(":/games/tilerummy/images/tilerummy.svg"));
	}
	int minPlayers() const override { return tilerummy::kMinPlayers; }
	int maxPlayers() const override { return tilerummy::kMaxPlayers; }
	bool supportsBots() const override { return true; }
	QString soundSetting() const override { return QStringLiteral("TileRummySound"); }
	int protocolVersion() const override { return 1; }

	GameInstance *createInstance(GameSessionApi *session, QObject *parent) const override
	{
		return new tilerummy::TileGame(session, parent);
	}
};

RETROGAMES_REGISTER_GAME(TileRummyModule)
