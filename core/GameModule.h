/*******************************************************************************
 * core/GameModule.h                                                           *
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

// The only interface a game sees of RetroGames.
//
// The core (core/) handles identities, GXS tunnels, invitations, seats and
// the lobby. A game (games/<name>/) only implements GameModule and
// GameInstance below and talks to the other seats through GameSessionApi
// with JSON messages. It never touches RetroShare tunnels itself.
//
// Network model: one player hosts the table and is authoritative. Guests
// send their actions to the host (sendToHost), the host sends each seat what
// that seat may see (sendToSeat). Bots run on the host, inside the game.
//
// Adding a game: see README.md ("Adding a game").

#pragma once

#include <QIcon>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>

class QWidget;

struct GameSeat
{
	enum Kind {
		Local,  // this computer's player
		Remote, // a human on another node
		Bot     // computer player, run by the host's game instance
	};
	Kind kind = Bot;
	QString name;
	QString gxsId;          // empty for bots
	bool connected = true;  // false while the tunnel of a remote seat is down
};

class GameSessionApi
{
public:
	virtual ~GameSessionApi() = default;

	virtual QString sessionId() const = 0;
	virtual QString gameId() const = 0;
	virtual bool isHost() const = 0;
	// Seat index of this computer's player. The host is always seat 0.
	virtual int localSeat() const = 0;
	// Every seat of the table, in seat order. Fixed once the game started;
	// only kind/name/connected change (a leaving human becomes a bot).
	virtual QVector<GameSeat> seats() const = 0;

	// Host only: send to the player of a Remote seat. Ignored for Local and
	// Bot seats, so a game can simply loop over all seats.
	virtual void sendToSeat(int seat, const QJsonObject &message) = 0;
	// Guest only: send to the host.
	virtual void sendToHost(const QJsonObject &message) = 0;
	// Leaves the table (guest) or closes it for everybody (host).
	virtual void leaveTable() = 0;
};

class GameInstance : public QObject
{
	Q_OBJECT
public:
	explicit GameInstance(GameSessionApi *session, QObject *parent = nullptr)
	    : QObject(parent), mSession(session) {}
	~GameInstance() override = default;

	// Creates the game's widget, once. The core puts it in the table window.
	virtual QWidget *createWidget(QWidget *parent) = 0;
	// The table is complete: host deals / sets up, guest waits for the host.
	// Called again on a guest when the connection to the host came back: it
	// must only ask the host for the current state ("sync").
	virtual void start() = 0;
	// Host: message from a guest at fromSeat. Guest: message from the host
	// (fromSeat is 0).
	virtual void receive(int fromSeat, const QJsonObject &message) = 0;
	// A seat changed: a guest left and is now played by a bot, or a
	// connection went down or came back. Host: bots must take over.
	virtual void seatsChanged() {}
	// The table is over (host closed it, connection lost...). The widget
	// stays visible until the user closes the window.
	virtual void sessionEnded(const QString &reason) { Q_UNUSED(reason) }

	// Debug window of the table (gui/GameTableDebugDialog): the last game
	// state this seat showed, as the games pass it to setDebugState().
	QJsonObject debugState() const { return mDebugState; }
	// Keys of that state only this seat gets (its own cards, rack...): left
	// out of the state hash, so all seats of a table show the same hash.
	virtual QStringList debugPrivateKeys() const { return QStringList(); }

signals:
	// Short text shown in the status bar of the table window.
	void statusMessage(const QString &text);
	// The state of the debug window changed (see setDebugState()).
	void debugStateChanged();

protected:
	GameSessionApi *session() const { return mSession; }
	// Games call this with every state they show (host: the view of its own
	// seat; guest: each state received from the host).
	void setDebugState(const QJsonObject &state)
	{
		mDebugState = state;
		emit debugStateChanged();
	}

private:
	GameSessionApi *mSession;
	QJsonObject mDebugState;
};

class GameModule
{
public:
	virtual ~GameModule() = default;

	// Stable id used on the wire, e.g. "onecard". Never change it.
	virtual QString id() const = 0;
	virtual QString name() const = 0;
	virtual QString description() const = 0;
	virtual QIcon icon() const = 0;
	virtual int minPlayers() const = 0;
	virtual int maxPlayers() const = 0;
	// Whether empty seats may be filled with bots.
	virtual bool supportsBots() const { return true; }
	// Settings key of the game's sound switch (see GameSettings::sound), shown
	// in the Settings dialog. Empty: the game has no sounds.
	virtual QString soundSetting() const { return QString(); }
	// Bump when game messages change incompatibly; invitations from a host
	// with another version are declined automatically.
	virtual int protocolVersion() const { return 1; }

	virtual GameInstance *createInstance(GameSessionApi *session, QObject *parent) const = 0;
};
