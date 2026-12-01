/*******************************************************************************
 * games/poker/PokerModule.cpp                                                 *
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

// Registers Texas Hold'em with RetroGames. The only link between the game and the core.

#include "core/GameModule.h"
#include "core/GameRegistry.h"

#include "PokerEngine.h"
#include "PokerGame.h"

#include <QCoreApplication>

static void initPokerResources()
{
	// Outside any namespace: Q_INIT_RESOURCE declares a global function.
	Q_INIT_RESOURCE(RetroGames_poker);
}

class PokerModule : public GameModule
{
public:
	QString id() const override { return QStringLiteral("poker"); }
	QString name() const override { return QCoreApplication::translate("Poker", "Texas Hold'em Poker"); }
	QString description() const override
	{
		return QCoreApplication::translate("Poker",
		        "No-limit Texas Hold'em tournament for 2 to 10 players, with a table "
		        "in the style of PokerTH. Everybody starts with 5,000 chips, the "
		        "blinds go up every 10 hands – the last player with chips wins.");
	}
	QIcon icon() const override
	{
		initPokerResources();
		return QIcon(QStringLiteral(":/games/poker/images/poker.svg"));
	}
	int minPlayers() const override { return poker::kMinPlayers; }
	int maxPlayers() const override { return poker::kMaxPlayers; }
	bool supportsBots() const override { return true; }
	QString soundSetting() const override { return QStringLiteral("PokerSound"); }
	int protocolVersion() const override { return 1; }

	GameInstance *createInstance(GameSessionApi *session, QObject *parent) const override
	{
		return new poker::PokerGame(session, parent);
	}
};

RETROGAMES_REGISTER_GAME(PokerModule)
