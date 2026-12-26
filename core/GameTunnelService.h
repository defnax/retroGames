/*******************************************************************************
 * core/GameTunnelService.h                                                    *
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

// The plugin's single GXS tunnel client. Every game of RetroGames shares it;
// packets carry a session id (see GameProtocol.h) so one tunnel between two
// identities can serve several tables.
//
// Threading: GxsTunnel calls notifyTunnelStatus()/receiveData() on its own
// threads. They copy what they need and continue on the GUI thread, where the
// listener (GameManager) lives. Everything else is called on the GUI thread.
//
// Lifetime: GxsTunnel cannot unregister a client, so the object is never
// deleted. After shutdown() it ignores every callback.

#pragma once

#include <atomic>
#include <map>

#include <QJsonObject>
#include <QString>

#include <retroshare/rsgxstunnel.h>

class GameTunnelListener
{
public:
	virtual ~GameTunnelListener() = default;
	// peer = remote identity, own = our identity on this tunnel.
	virtual void tunnelPacket(const RsGxsTunnelId &tunnel, const RsGxsId &peer,
	                          const RsGxsId &own, const QJsonObject &packet) = 0;
	virtual void tunnelStatus(const RsGxsTunnelId &tunnel, RsGxsTunnelService::GxsTunnelStatus status) = 0;
};

class GameTunnelService : public RsGxsTunnelService::RsGxsTunnelClientService
{
public:
	static GameTunnelService &instance();

	// RsGxsTunnelClientService
	void connectToGxsTunnelService(RsGxsTunnelService *service) override;
	// Packets are filtered in receiveData(). Called with the GxsTunnel mutex
	// held: never call the tunnel service from here.
	bool acceptDataFromPeer(const RsGxsId &) override { return true; }
	void notifyTunnelStatus(const RsGxsTunnelId &tunnel, RsGxsTunnelService::GxsTunnelStatus status) override;
	void receiveData(const RsGxsTunnelId &tunnel, unsigned char *data, uint32_t size) override;

	bool available() const { return mNet != nullptr && !mShutDown; }
	void setListener(GameTunnelListener *listener) { mListener = listener; }
	void shutdown();

	// Opens (or reuses) the tunnel from our identity `own` to `peer`. Packets
	// sent before it can talk are queued by the core.
	bool openTunnel(const RsGxsId &peer, const RsGxsId &own, RsGxsTunnelId &tunnel, QString *error = nullptr);
	// Makes sure that we requested the tunnel to peer ourselves, and that it
	// still exists. A tunnel only the peer requested is dropped by RetroShare
	// after 20 s of silence, with the packets still waiting in it and without
	// telling us. One we requested is kept and dug again. Does nothing when
	// `old` is such a tunnel already: asking again would delay the digging.
	bool reconnect(const RsGxsTunnelId &old, const RsGxsId &peer, const RsGxsId &own, RsGxsTunnelId &tunnel);
	bool send(const RsGxsTunnelId &tunnel, const QJsonObject &packet);
	bool tunnelInfo(const RsGxsTunnelId &tunnel, RsGxsTunnelService::GxsTunnelInfo &info) const;

	// Tunnels are reference counted by the sessions and invitations using
	// them. When nobody uses a tunnel any more it is closed, once the core
	// has delivered what is still pending (a final "leave", say).
	void retain(const RsGxsTunnelId &tunnel);
	void release(const RsGxsTunnelId &tunnel);

	// Same rules as RetroChess: never our own identity, never a banned one,
	// and only on one of our own identities.
	static bool allowedPeer(const RsGxsId &peer, const RsGxsId &own);
	// Why allowedPeer() says no (empty when allowed), for the debug window.
	static QString refusal(const RsGxsId &peer, const RsGxsId &own);

	// Debug window
	bool allTunnels(std::vector<RsGxsTunnelService::GxsTunnelInfo> &infos) const;
	int refs(const RsGxsTunnelId &tunnel) const { auto it = mRefs.find(tunnel); return it == mRefs.end() ? 0 : it->second; }

private:
	GameTunnelService() = default;
	bool requestedByUs(const RsGxsTunnelId &tunnel) const;
	void closeWhenFlushed(const RsGxsTunnelId &tunnel, int retries);
	void handlePacket(const RsGxsTunnelId &tunnel, const QByteArray &bytes);

	RsGxsTunnelService *mNet = nullptr;
	std::atomic<bool> mShutDown{false};
	GameTunnelListener *mListener = nullptr; // GUI thread only
	std::map<RsGxsTunnelId, int> mRefs;      // GUI thread only
};
