/*******************************************************************************
 * core/GameSession.h                                                          *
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

// One table: its seats, the tunnels to the other players, the waiting room
// and, once started, the game instance. Hosted tables talk to every guest;
// joined tables talk to the host only.

#pragma once

#include <QDateTime>
#include <QJsonArray>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QVector>

#include <retroshare/rsgxstunnel.h>

#include "core/GameDebug.h"
#include "core/GameModule.h"

class GameTableDebugDialog;
class GameWindow;

struct GameInvitation
{
	QString sessionId;
	QString gameId;
	int gameVersion = 0;
	QString hostName;
	RsGxsId hostId;
	RsGxsId ownId;          // our identity the host invited
	RsGxsTunnelId tunnel;
	int seat = -1;
	QJsonArray seats;
	QDateTime received;
};

class GameSession : public QObject, public GameSessionApi
{
	Q_OBJECT
public:
	enum Phase { Waiting, Playing, Ended };
	enum SeatState { SeatHost, SeatInvited, SeatJoined, SeatDeclined, SeatLeft, SeatBot };

	struct SeatRecord
	{
		GameSeat seat;
		SeatState state = SeatBot;
		RsGxsId gxs;
		RsGxsTunnelId tunnel;
		QDateTime invitedAt;
		int downEpoch = 0;
		// Host, game running: a bot plays this seat, but the identity invited
		// to it has not answered yet. If it accepts, it takes the seat over.
		RsGxsId reservedFor;
		QString invitedName;
		bool tunnelUp = false;  // invited seats: the tunnel can talk
		bool seen = false;      // invited seats: the invitation arrived
	};

	// Hosts a new table: seat 0 is us, then the invited identities, then
	// bots up to seatCount.
	static GameSession *host(const GameModule *module, const RsGxsId &own,
	                         const QList<RsGxsId> &invitees, int seatCount, QObject *parent);
	// Joins a table we were invited to (sends the acceptance).
	static GameSession *join(const GameModule *module, const GameInvitation &invitation, QObject *parent);
	~GameSession() override;

	// GameSessionApi
	QString sessionId() const override { return mId; }
	QString gameId() const override;
	bool isHost() const override { return mHost; }
	int localSeat() const override { return mLocalSeat; }
	QVector<GameSeat> seats() const override;
	void sendToSeat(int seat, const QJsonObject &message) override;
	void sendToHost(const QJsonObject &message) override;
	void leaveTable() override;

	const GameModule *module() const { return mModule; }
	Phase phase() const { return mPhase; }
	QString statusText() const;
	QString title() const;
	const QVector<SeatRecord> &seatRecords() const { return mSeats; }
	// Debug window
	RsGxsId ownId() const { return mOwnId; }
	RsGxsId hostId() const { return mHost ? mOwnId : mHostId; }
	RsGxsTunnelId hostTunnel() const { return mHostTunnel; }
	bool confirmedByHost() const { return mHost || hostConfirmedUs(); }
	QString seatStateText(const SeatRecord &seat) const;
	// Per-table debug window (gui/GameTableDebugDialog)
	GameInstance *gameInstance() const { return mInstance; }
	// Every state this seat showed: "seq N, hash H" (last 1000).
	const QVector<GameDebugEntry> &stateLog() const { return mStateLog; }
	void showDebugWindow();
	bool canStart() const;
	void startGame();
	void showWindow();

	// From GameManager, already filtered by session id.
	void handlePacket(const RsGxsTunnelId &tunnel, const RsGxsId &peer, const QJsonObject &packet);
	void handleTunnelStatus(const RsGxsTunnelId &tunnel, RsGxsTunnelService::GxsTunnelStatus status);
	bool usesTunnel(const RsGxsTunnelId &tunnel) const;
	// Guest: the host invited us again (our acceptance may have been lost).
	// Answers on the tunnel the invitation came on.
	void inviteRepeated(const RsGxsTunnelId &tunnel, const RsGxsId &peer);
	void resendAccept();

signals:
	void changed();
	// Ended and its window closed: the manager may delete it.
	void finished();
	// A new entry in stateLog().
	void stateLogged(const GameDebugEntry &entry);

private:
	GameSession(const GameModule *module, const QString &id, bool host, QObject *parent);

	QJsonObject packet(const char *type) const;
	bool sendTo(const SeatRecord &seat, const QJsonObject &packet);
	QJsonArray seatsJson() const;
	void applySeatsJson(const QJsonArray &seats);
	void broadcastSeats(const char *type);
	void sendInvite(int index);
	void resendInvites();
	void seatLeft(int index, const QString &reason);
	int reservedSeatOf(const RsGxsId &peer) const;
	void lateJoin(int index, const RsGxsTunnelId &tunnel);
	void dropReservation(int index, bool notify);
	void endSession(const QString &reason);
	void createWindow();
	void createInstance();
	void recordPlayers();
	void updateWindow();
	int seatOf(const RsGxsId &peer) const;
	// Guest: talk to the host over this tunnel from now on.
	void useHostTunnel(const RsGxsTunnelId &tunnel);
	// Guest: until the host confirms us, repeat the acceptance.
	void retryAccept();
	// Every few seconds: a tunnel in use that RetroShare dropped without a
	// notification counts as down and is requested again.
	void checkLinks();
	// Requests the tunnel of a seat (host) or to the host (guest) if we did
	// not do that yet or if it is gone.
	void ensureHostTunnel();
	void ensureTunnel(SeatRecord &seat, const RsGxsId &peer);
	bool hostConfirmedUs() const;
	void logState();

	const GameModule *mModule;
	QString mId;
	bool mHost;
	Phase mPhase = Waiting;
	int mLocalSeat = 0;
	RsGxsId mOwnId;
	RsGxsId mHostId;            // guest only
	RsGxsTunnelId mHostTunnel;  // guest only
	int mHostDownEpoch = 0;     // guest only
	int mRetryTick = 0;         // guest only, see retryAccept()
	QVector<SeatRecord> mSeats;
	QString mEndReason;
	QTimer mInviteTimer;
	QTimer mLinkTimer;          // see checkLinks()
	bool mResync = false;       // guest: ask for the state once the host is back
	GameInstance *mInstance = nullptr;
	QPointer<GameWindow> mWindow;
	bool mWindowClosed = false;
	QVector<GameDebugEntry> mStateLog;
	QPointer<GameTableDebugDialog> mDebugDialog;
};
