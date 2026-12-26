/*******************************************************************************
 * core/GameTunnelService.cpp                                                  *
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

#include "core/GameTunnelService.h"
#include "core/GameDebug.h"
#include "core/GameProtocol.h"

#include <QCoreApplication>
#include <QObject>
#include <QTimer>

#include <cstdlib>
#include <iostream>

#include <retroshare/rsidentity.h>
#include <retroshare/rsreputations.h>

namespace {
// An unused tunnel is closed this long after its last table or invitation.
// Not sooner: the next table between the same two identities often comes a
// moment later and would find its tunnel being closed under it.
constexpr int kCloseDelayMs = 5 * 60 * 1000;

// Runs fn on the GUI thread. qApp is the context object, so the functor is
// queued to the thread qApp lives in, whichever thread calls this.
template <class Fn>
void onGuiThread(Fn fn)
{
	if (QCoreApplication *app = QCoreApplication::instance())
		QTimer::singleShot(0, app, fn);
}
}

GameTunnelService &GameTunnelService::instance()
{
	// Deliberately leaked, see header.
	static GameTunnelService *service = new GameTunnelService;
	return *service;
}

void GameTunnelService::connectToGxsTunnelService(RsGxsTunnelService *service)
{
	if (!service || service == mNet) return;
	if (service->registerClientService(GameProtocol::kTunnelServiceId, this))
		mNet = service;
	else
		std::cerr << "RetroGames: could not register GXS tunnel client service" << std::endl;
}

void GameTunnelService::shutdown()
{
	mShutDown = true;
	mListener = nullptr;
}

bool GameTunnelService::allowedPeer(const RsGxsId &peer, const RsGxsId &own)
{
	if (peer.isNull() || own.isNull() || peer == own) return false;
	if (!rsIdentity || rsIdentity->isOwnId(peer) || !rsIdentity->isOwnId(own)) return false;
	if (rsReputations && rsReputations->isIdentityBanned(peer)) return false;
	return true;
}

void GameTunnelService::notifyTunnelStatus(const RsGxsTunnelId &tunnel, RsGxsTunnelService::GxsTunnelStatus status)
{
	if (mShutDown) return;
	onGuiThread([this, tunnel, status] {
		if (mShutDown) return;
		GameDebug::instance().status(tunnel, status);
		if (mListener) mListener->tunnelStatus(tunnel, status);
	});
}

QString GameTunnelService::refusal(const RsGxsId &peer, const RsGxsId &own)
{
	if (peer.isNull()) return QObject::tr("no remote identity on this tunnel");
	if (own.isNull()) return QObject::tr("no own identity on this tunnel");
	if (peer == own) return QObject::tr("the tunnel leads to ourselves");
	if (!rsIdentity) return QObject::tr("identities are not available yet");
	if (rsIdentity->isOwnId(peer)) return QObject::tr("the other side is one of our own identities");
	if (!rsIdentity->isOwnId(own)) return QObject::tr("our side is not one of our identities");
	if (rsReputations && rsReputations->isIdentityBanned(peer)) return QObject::tr("the other identity is banned");
	return QString();
}

void GameTunnelService::receiveData(const RsGxsTunnelId &tunnel, unsigned char *data, uint32_t size)
{
	QByteArray bytes;
	if (data && size > 0 && size <= uint32_t(GameProtocol::kMaxPacketSize))
		bytes = QByteArray(reinterpret_cast<const char *>(data), int(size));
	free(data); // ownership is transferred to us by the tunnel service
	if (mShutDown) return;
	if (bytes.isEmpty()) {
		onGuiThread([tunnel, size] {
			GameDebug::instance().packet(GameDebugEntry::Drop, tunnel, RsGxsId(), QString(), QString(), int(size),
			                             QObject::tr("empty or too big (limit %1 bytes)").arg(GameProtocol::kMaxPacketSize));
		});
		return;
	}
	onGuiThread([this, tunnel, bytes] { handlePacket(tunnel, bytes); });
}

void GameTunnelService::handlePacket(const RsGxsTunnelId &tunnel, const QByteArray &bytes)
{
	if (mShutDown || !mListener || !mNet) return;
	GameDebug &debug = GameDebug::instance();
	QJsonObject packet;
	if (!GameProtocol::decode(bytes, packet)) {
		debug.packet(GameDebugEntry::Drop, tunnel, RsGxsId(), QString(), QString(), bytes.size(),
		             QObject::tr("not a RetroGames packet, or another protocol version"));
		return;
	}
	const QString sid = packet.value(QStringLiteral("sid")).toString();
	const QString type = GameDebug::packetLabel(packet);
	RsGxsTunnelService::GxsTunnelInfo info;
	if (!mNet->getTunnelInfo(tunnel, info)) {
		debug.packet(GameDebugEntry::Drop, tunnel, RsGxsId(), sid, type, bytes.size(),
		             QObject::tr("RetroShare does not know this tunnel (any more)"));
		return;
	}
	// destination = the remote identity, source = our own identity.
	if (!allowedPeer(info.destination_gxs_id, info.source_gxs_id)) {
		debug.packet(GameDebugEntry::Drop, tunnel, info.destination_gxs_id, sid, type, bytes.size(),
		             refusal(info.destination_gxs_id, info.source_gxs_id));
		return;
	}
	debug.packet(GameDebugEntry::In, tunnel, info.destination_gxs_id, sid, type, bytes.size());
	mListener->tunnelPacket(tunnel, info.destination_gxs_id, info.source_gxs_id, packet);
}

bool GameTunnelService::requestedByUs(const RsGxsTunnelId &tunnel) const
{
	RsGxsTunnelService::GxsTunnelInfo info;
	return tunnelInfo(tunnel, info) && info.client_side_services.count(GameProtocol::kTunnelServiceId) > 0;
}

bool GameTunnelService::allTunnels(std::vector<RsGxsTunnelService::GxsTunnelInfo> &infos) const
{
	if (!mNet || !mNet->getTunnelsInfo(infos)) return false;
	// Only getTunnelInfo() tells which services use a tunnel.
	for (RsGxsTunnelService::GxsTunnelInfo &t : infos) {
		RsGxsTunnelService::GxsTunnelInfo details;
		if (!mNet->getTunnelInfo(t.tunnel_id, details)) continue;
		t.client_side_services = details.client_side_services;
		t.server_side_services = details.server_side_services;
	}
	return true;
}

bool GameTunnelService::openTunnel(const RsGxsId &peer, const RsGxsId &own, RsGxsTunnelId &tunnel, QString *error)
{
	if (!available()) {
		if (error) *error = QObject::tr("GXS tunnels are not available");
		return false;
	}
	if (!allowedPeer(peer, own)) {
		if (error) *error = QObject::tr("This identity cannot be invited");
		return false;
	}
	std::vector<RsGxsTunnelService::GxsTunnelInfo> tunnels;
	mNet->getTunnelsInfo(tunnels);
	for (const RsGxsTunnelService::GxsTunnelInfo &t : tunnels)
		if (t.destination_gxs_id == peer && t.source_gxs_id == own && requestedByUs(t.tunnel_id)) {
			tunnel = t.tunnel_id;
			return true;
		}
	uint32_t code = 0;
	if (!mNet->requestSecuredTunnel(peer, own, tunnel, GameProtocol::kTunnelServiceId, code)) {
		if (error) *error = QObject::tr("Could not open a tunnel (error %1)").arg(code);
		GameDebug::instance().note(QString(), QObject::tr("could not open a tunnel (error %1)").arg(code), peer, tunnel, true);
		return false;
	}
	RsGxsTunnelService::GxsTunnelInfo info;
	const bool known = mNet->getTunnelInfo(tunnel, info);
	GameDebug::instance().note(QString(), known ? QObject::tr("tunnel requested: %1").arg(GameDebug::statusText(info.tunnel_status))
	                                             : QObject::tr("tunnel requested"), peer, tunnel);
	return true;
}

bool GameTunnelService::reconnect(const RsGxsTunnelId &old, const RsGxsId &peer, const RsGxsId &own,
                                  RsGxsTunnelId &tunnel)
{
	if (!available()) return false;
	if (requestedByUs(old)) {
		tunnel = old;   // working, or RetroShare is looking for a route
		return true;
	}
	return openTunnel(peer, own, tunnel);
}

bool GameTunnelService::send(const RsGxsTunnelId &tunnel, const QJsonObject &packet)
{
	const QString sid = packet.value(QStringLiteral("sid")).toString();
	const QString type = GameDebug::packetLabel(packet);
	GameDebug &debug = GameDebug::instance();
	if (!available() || tunnel.isNull()) {
		debug.packet(GameDebugEntry::Out, tunnel, RsGxsId(), sid, type, 0, QObject::tr("not sent: no tunnel"), true);
		return false;
	}
	const QByteArray bytes = GameProtocol::encode(packet);
	RsGxsTunnelService::GxsTunnelInfo info;
	const bool known = mNet->getTunnelInfo(tunnel, info);
	const RsGxsId peer = known ? info.destination_gxs_id : RsGxsId();
	if (bytes.size() > GameProtocol::kMaxPacketSize) {
		debug.packet(GameDebugEntry::Out, tunnel, peer, sid, type, bytes.size(), QObject::tr("not sent: too big"), true);
		return false;
	}
	const bool ok = mNet->sendData(tunnel, GameProtocol::kTunnelServiceId,
	                               reinterpret_cast<const uint8_t *>(bytes.constData()), uint32_t(bytes.size()));
	QString note;
	if (!ok) note = QObject::tr("not sent: RetroShare refused (tunnel unknown)");
	else if (!known) note = QObject::tr("queued, tunnel unknown");
	else if (info.tunnel_status != RsGxsTunnelService::GxsTunnelStatus::CAN_TALK)
		note = QObject::tr("queued until the tunnel can talk (%1)").arg(GameDebug::statusText(info.tunnel_status));
	else if (info.pending_data_packets > 0)
		note = QObject::tr("%n packet(s) not acknowledged yet", "", int(info.pending_data_packets));
	debug.packet(GameDebugEntry::Out, tunnel, peer, sid, type, bytes.size(), note, !ok);
	return ok;
}

bool GameTunnelService::tunnelInfo(const RsGxsTunnelId &tunnel, RsGxsTunnelService::GxsTunnelInfo &info) const
{
	return mNet && !tunnel.isNull() && mNet->getTunnelInfo(tunnel, info);
}

void GameTunnelService::retain(const RsGxsTunnelId &tunnel)
{
	if (!tunnel.isNull()) ++mRefs[tunnel];
}

void GameTunnelService::release(const RsGxsTunnelId &tunnel)
{
	auto it = mRefs.find(tunnel);
	if (it == mRefs.end()) return;
	if (--it->second > 0) return;
	mRefs.erase(it);
	if (mShutDown) return; // exiting: no timer that outlives the plugin
	GameDebug::instance().note(QString(), QObject::tr("tunnel not used any more, closing it in 5 minutes"), RsGxsId(), tunnel);
	// Give the last packets time to arrive; a new table may also reuse it.
	QTimer::singleShot(kCloseDelayMs, QCoreApplication::instance(), [this, tunnel] { closeWhenFlushed(tunnel, 60); });
}

void GameTunnelService::closeWhenFlushed(const RsGxsTunnelId &tunnel, int retries)
{
	if (mShutDown || !mNet || mRefs.count(tunnel)) return; // in use again
	RsGxsTunnelService::GxsTunnelInfo info;
	if (!mNet->getTunnelInfo(tunnel, info)) return;         // already gone
	if (!requestedByUs(tunnel)) return;                     // the peer's: RetroShare drops it itself
	if (info.pending_data_packets > 0 && retries > 0) {
		QTimer::singleShot(1000, QCoreApplication::instance(), [this, tunnel, retries] {
			closeWhenFlushed(tunnel, retries - 1);
		});
		return;
	}
	GameDebug::instance().note(QString(), info.pending_data_packets > 0
	                           ? QObject::tr("closing tunnel (%n packet(s) still not acknowledged)", "", int(info.pending_data_packets))
	                           : QObject::tr("closing tunnel"), info.destination_gxs_id, tunnel);
	mNet->closeExistingTunnel(tunnel, GameProtocol::kTunnelServiceId);
}
