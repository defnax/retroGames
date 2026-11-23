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
#include "core/GameProtocol.h"

#include <QCoreApplication>
#include <QObject>
#include <QTimer>

#include <cstdlib>
#include <iostream>

#include <retroshare/rsidentity.h>
#include <retroshare/rsreputations.h>

namespace {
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

void GameTunnelService::notifyTunnelStatus(const RsGxsTunnelId &tunnel, uint32_t status)
{
	if (mShutDown) return;
	onGuiThread([this, tunnel, status] {
		if (!mShutDown && mListener) mListener->tunnelStatus(tunnel, status);
	});
}

void GameTunnelService::receiveData(const RsGxsTunnelId &tunnel, unsigned char *data, uint32_t size)
{
	QByteArray bytes;
	if (data && size > 0 && size <= uint32_t(GameProtocol::kMaxPacketSize))
		bytes = QByteArray(reinterpret_cast<const char *>(data), int(size));
	free(data); // ownership is transferred to us by the tunnel service
	if (mShutDown || bytes.isEmpty()) return;
	onGuiThread([this, tunnel, bytes] { handlePacket(tunnel, bytes); });
}

void GameTunnelService::handlePacket(const RsGxsTunnelId &tunnel, const QByteArray &bytes)
{
	if (mShutDown || !mListener || !mNet) return;
	QJsonObject packet;
	if (!GameProtocol::decode(bytes, packet)) return;
	RsGxsTunnelService::GxsTunnelInfo info;
	if (!mNet->getTunnelInfo(tunnel, info)) return;
	// destination = the remote identity, source = our own identity.
	if (!allowedPeer(info.destination_gxs_id, info.source_gxs_id)) return;
	mListener->tunnelPacket(tunnel, info.destination_gxs_id, info.source_gxs_id, packet);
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
	uint32_t code = 0;
	if (!mNet->requestSecuredTunnel(peer, own, tunnel, GameProtocol::kTunnelServiceId, code)) {
		if (error) *error = QObject::tr("Could not open a tunnel (error %1)").arg(code);
		return false;
	}
	return true;
}

bool GameTunnelService::send(const RsGxsTunnelId &tunnel, const QJsonObject &packet)
{
	if (!available() || tunnel.isNull()) return false;
	const QByteArray bytes = GameProtocol::encode(packet);
	if (bytes.size() > GameProtocol::kMaxPacketSize) return false;
	return mNet->sendData(tunnel, GameProtocol::kTunnelServiceId,
	                      reinterpret_cast<const uint8_t *>(bytes.constData()), uint32_t(bytes.size()));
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
	// Give the last packets time to arrive; a new table may also reuse it.
	QTimer::singleShot(15000, QCoreApplication::instance(), [this, tunnel] { closeWhenFlushed(tunnel, 60); });
}

void GameTunnelService::closeWhenFlushed(const RsGxsTunnelId &tunnel, int retries)
{
	if (mShutDown || !mNet || mRefs.count(tunnel)) return; // in use again
	RsGxsTunnelService::GxsTunnelInfo info;
	if (!mNet->getTunnelInfo(tunnel, info)) return;         // already gone
	if (info.pending_data_packets > 0 && retries > 0) {
		QTimer::singleShot(1000, QCoreApplication::instance(), [this, tunnel, retries] {
			closeWhenFlushed(tunnel, retries - 1);
		});
		return;
	}
	mNet->closeExistingTunnel(tunnel, GameProtocol::kTunnelServiceId);
}
