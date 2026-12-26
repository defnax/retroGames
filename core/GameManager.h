/*******************************************************************************
 * core/GameManager.h                                                          *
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

// Owns the tables and pending invitations, and dispatches tunnel packets to
// them. Lives on the GUI thread.

#pragma once

#include <QList>
#include <QMap>
#include <QObject>
#include <QTimer>

#include "core/GameSession.h"
#include "core/GameTunnelService.h"

class GameManager : public QObject, public GameTunnelListener
{
	Q_OBJECT
public:
	// Created on first call; must be called on the GUI thread.
	static GameManager *instance();
	// Leaves every table and stops listening. Called when the plugin stops.
	static void shutdown();

	QList<GameInvitation> invitations() const { return mInvitations.values(); }
	bool invitation(const QString &sessionId, GameInvitation &out) const;
	QList<GameSession *> sessions() const { return mSessions.values(); }

	GameSession *hostTable(const GameModule *module, const RsGxsId &own,
	                       const QList<RsGxsId> &invitees, int seatCount, QString *error);
	GameSession *acceptInvitation(const QString &sessionId, QString *error = nullptr);
	void declineInvitation(const QString &sessionId);

	// GameTunnelListener
	void tunnelPacket(const RsGxsTunnelId &tunnel, const RsGxsId &peer,
	                  const RsGxsId &own, const QJsonObject &packet) override;
	void tunnelStatus(const RsGxsTunnelId &tunnel, RsGxsTunnelService::GxsTunnelStatus status) override;

signals:
	void invitationsChanged();
	void invitationReceived(const QString &sessionId);
	void sessionsChanged();

private:
	GameManager();
	~GameManager() override;
	void handleInvite(const RsGxsTunnelId &tunnel, const RsGxsId &peer,
	                  const RsGxsId &own, const QJsonObject &packet);
	void addSession(GameSession *session);
	void removeInvitation(const QString &sessionId, bool releaseTunnel);
	void sendSeen(const RsGxsTunnelId &tunnel, const QString &sessionId);
	void expireInvitations();

	QMap<QString, GameSession *> mSessions;
	QMap<QString, GameInvitation> mInvitations;
	QTimer mExpiryTimer;
};
