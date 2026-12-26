/*******************************************************************************
 * core/GameManager.cpp                                                        *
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

#include "core/GameManager.h"
#include "core/GameSettings.h"
#include "core/GamePlayers.h"
#include "core/GameDebug.h"
#include "core/GameIdentity.h"
#include "core/GameProtocol.h"
#include "core/GameRegistry.h"

namespace {
constexpr int kInvitationLifetimeSecs = 900; // matches the host's seat reservation
constexpr int kMaxPendingInvitations = 20;
GameManager *sInstance = nullptr;
}

GameManager *GameManager::instance()
{
	if (!sInstance) sInstance = new GameManager;
	return sInstance;
}

void GameManager::shutdown()
{
	if (!sInstance) return;
	GameTunnelService::instance().setListener(nullptr);
	delete sInstance;
	sInstance = nullptr;
	GameTunnelService::instance().shutdown();
}

GameManager::GameManager()
{
	GameTunnelService::instance().setListener(this);
	mExpiryTimer.setInterval(15000);
	connect(&mExpiryTimer, &QTimer::timeout, this, &GameManager::expireInvitations);
	mExpiryTimer.start();
}

GameManager::~GameManager()
{
	for (const QString &sid : mInvitations.keys()) declineInvitation(sid);
	const QList<GameSession *> sessions = mSessions.values();
	mSessions.clear();
	for (GameSession *s : sessions) {
		disconnect(s, nullptr, this, nullptr);
		s->leaveTable();
		delete s;
	}
}

bool GameManager::invitation(const QString &sessionId, GameInvitation &out) const
{
	auto it = mInvitations.constFind(sessionId);
	if (it == mInvitations.constEnd()) return false;
	out = it.value();
	return true;
}

void GameManager::addSession(GameSession *session)
{
	mSessions.insert(session->sessionId(), session);
	connect(session, &GameSession::changed, this, &GameManager::sessionsChanged);
	connect(session, &GameSession::finished, this, [this, session] {
		mSessions.remove(session->sessionId());
		session->deleteLater();
		emit sessionsChanged();
	});
	emit sessionsChanged();
}

GameSession *GameManager::hostTable(const GameModule *module, const RsGxsId &own,
                                    const QList<RsGxsId> &invitees, int seatCount, QString *error)
{
	if (!module) return nullptr;
	if (!GameTunnelService::instance().available() && !invitees.isEmpty()) {
		if (error) *error = tr("GXS tunnels are not available yet.");
		return nullptr;
	}
	if (own.isNull() || !rsIdentity || !rsIdentity->isOwnId(own)) {
		if (error) *error = tr("Please choose one of your identities.");
		return nullptr;
	}
	if (invitees.size() + 1 > module->maxPlayers()) {
		if (error) *error = tr("%1 allows at most %2 players.").arg(module->name()).arg(module->maxPlayers());
		return nullptr;
	}
	if (!module->supportsBots() && invitees.size() + 1 < module->minPlayers()) {
		if (error) *error = tr("Invite at least %1 players.").arg(module->minPlayers() - 1);
		return nullptr;
	}
	GameSession *s = GameSession::host(module, own, invitees, seatCount, this);
	addSession(s);
	return s;
}

GameSession *GameManager::acceptInvitation(const QString &sessionId, QString *error)
{
	auto it = mInvitations.find(sessionId);
	if (it == mInvitations.end()) {
		if (error) *error = tr("This invitation is no longer valid.");
		return nullptr;
	}
	const GameInvitation inv = it.value();
	const GameModule *module = GameRegistry::instance().find(inv.gameId);
	if (!module) {
		if (error) *error = tr("This game is not available.");
		return nullptr;
	}
	GameSession *s = GameSession::join(module, inv, this); // retains the tunnel itself
	removeInvitation(sessionId, true);
	addSession(s);
	return s;
}

void GameManager::declineInvitation(const QString &sessionId)
{
	auto it = mInvitations.find(sessionId);
	if (it == mInvitations.end()) return;
	QJsonObject p;
	p.insert(QStringLiteral("sid"), sessionId);
	p.insert(QStringLiteral("t"), QLatin1String(GameProtocol::Type::Decline));
	p.insert(QStringLiteral("why"), QStringLiteral("declined"));
	GameTunnelService::instance().send(it->tunnel, p);
	removeInvitation(sessionId, true);
}

void GameManager::removeInvitation(const QString &sessionId, bool releaseTunnel)
{
	auto it = mInvitations.find(sessionId);
	if (it == mInvitations.end()) return;
	if (releaseTunnel) GameTunnelService::instance().release(it->tunnel);
	mInvitations.erase(it);
	emit invitationsChanged();
}

void GameManager::expireInvitations()
{
	const QDateTime now = QDateTime::currentDateTime();
	for (const QString &sid : mInvitations.keys())
		if (mInvitations.value(sid).received.secsTo(now) > kInvitationLifetimeSecs)
			removeInvitation(sid, true);
}

void GameManager::tunnelPacket(const RsGxsTunnelId &tunnel, const RsGxsId &peer,
                               const RsGxsId &own, const QJsonObject &packet)
{
	const QString sid = packet.value(QStringLiteral("sid")).toString();
	const QString type = packet.value(QStringLiteral("t")).toString();

	if (GameSession *s = mSessions.value(sid)) {
		if (type == QLatin1String(GameProtocol::Type::Invite)) {
			if (!s->isHost()) {
				GameDebug::instance().note(sid, tr("the host invited us again – answering on this tunnel"), peer, tunnel);
				s->inviteRepeated(tunnel, peer); // our acceptance got lost
			}
			return;
		}
		s->handlePacket(tunnel, peer, packet);
		return;
	}

	auto inv = mInvitations.find(sid);
	if (inv != mInvitations.end()) {
		if (peer != inv->hostId) {
			GameDebug::instance().note(sid, tr("ignored: invitation is from another identity"), peer, tunnel, true);
			return;
		}
		if (type == QLatin1String(GameProtocol::Type::Leave)) removeInvitation(sid, true);
		else if (type == QLatin1String(GameProtocol::Type::Invite)) {
			// Repeated invite: our receipt may have been lost. Keep the newest
			// seat list (a game may have started meanwhile), checked like the first.
			const QJsonArray seats = packet.value(QStringLiteral("seats")).toArray();
			const GameModule *module = GameRegistry::instance().find(inv->gameId);
			if (module && inv->seat < seats.size() && seats.size() <= module->maxPlayers())
				inv->seats = seats;
			sendSeen(tunnel, sid);
		}
		return;
	}

	if (type == QLatin1String(GameProtocol::Type::Invite)) {
		handleInvite(tunnel, peer, own, packet);
		return;
	}
	GameDebug::instance().note(sid, tr("no table or invitation with this id here (%1)").arg(type), peer, tunnel, true);
	// A packet for a table we do not know (any more): tell the sender, once
	// per packet type that expects an answer.
	if (type == QLatin1String(GameProtocol::Type::Lobby) || type == QLatin1String(GameProtocol::Type::Start)
	        || type == QLatin1String(GameProtocol::Type::Game)) {
		QJsonObject reply;
		reply.insert(QStringLiteral("sid"), sid);
		reply.insert(QStringLiteral("t"), QLatin1String(GameProtocol::Type::Leave));
		reply.insert(QStringLiteral("why"), QStringLiteral("gone"));
		GameTunnelService::instance().send(tunnel, reply);
	}
}

void GameManager::handleInvite(const RsGxsTunnelId &tunnel, const RsGxsId &peer,
                               const RsGxsId &own, const QJsonObject &packet)
{
	GameInvitation inv;
	inv.sessionId = packet.value(QStringLiteral("sid")).toString().left(64);
	inv.gameId = packet.value(QStringLiteral("g")).toString();
	inv.gameVersion = packet.value(QStringLiteral("gv")).toInt();
	inv.hostName = GameIdentity::displayName(peer);
	inv.hostId = peer;
	inv.ownId = own;
	inv.tunnel = tunnel;
	inv.seat = packet.value(QStringLiteral("seat")).toInt(-1);
	inv.seats = packet.value(QStringLiteral("seats")).toArray();
	inv.received = QDateTime::currentDateTime();

	const GameModule *module = GameRegistry::instance().find(inv.gameId);
	QString why;
	if (!module) why = QStringLiteral("unsupported");
	else if (module->protocolVersion() != inv.gameVersion) why = QStringLiteral("version");
	else if (inv.seat <= 0 || inv.seat >= inv.seats.size() || inv.seats.size() > module->maxPlayers())
		why = QStringLiteral("invalid");
	else if (mInvitations.size() >= kMaxPendingInvitations) why = QStringLiteral("busy");
	else if (GameSettings::onlyMyPlayers() && !GamePlayers::instance().contains(GameIdentity::toString(peer)))
		why = QStringLiteral("unknown");   // Settings: only invitations from "My players"

	if (!why.isEmpty()) {
		GameDebug::instance().note(inv.sessionId, tr("invitation declined automatically: %1").arg(why), peer, tunnel, true);
		QJsonObject reply;
		reply.insert(QStringLiteral("sid"), inv.sessionId);
		reply.insert(QStringLiteral("t"), QLatin1String(GameProtocol::Type::Decline));
		reply.insert(QStringLiteral("why"), why);
		GameTunnelService::instance().send(tunnel, reply);
		return;
	}

	GameDebug::instance().note(inv.sessionId, tr("invitation to %1 received").arg(module->name()), peer, tunnel);
	GameTunnelService::instance().retain(tunnel);
	mInvitations.insert(inv.sessionId, inv);
	sendSeen(tunnel, inv.sessionId);
	emit invitationsChanged();
	emit invitationReceived(inv.sessionId);
}

void GameManager::sendSeen(const RsGxsTunnelId &tunnel, const QString &sessionId)
{
	QJsonObject p;
	p.insert(QStringLiteral("sid"), sessionId);
	p.insert(QStringLiteral("t"), QLatin1String(GameProtocol::Type::Seen));
	GameTunnelService::instance().send(tunnel, p);
}

void GameManager::tunnelStatus(const RsGxsTunnelId &tunnel, RsGxsTunnelService::GxsTunnelStatus status)
{
	for (GameSession *s : mSessions.values())
		if (s->usesTunnel(tunnel)) s->handleTunnelStatus(tunnel, status);

	if (status == RsGxsTunnelService::GxsTunnelStatus::REMOTELY_CLOSED
	        || status == RsGxsTunnelService::GxsTunnelStatus::SERVICE_REJECTED) {
		for (const QString &sid : mInvitations.keys())
			if (mInvitations.value(sid).tunnel == tunnel) removeInvitation(sid, true);
	}
}
