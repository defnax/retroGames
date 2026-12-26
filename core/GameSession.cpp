/*******************************************************************************
 * core/GameSession.cpp                                                        *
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

#include "core/GameSession.h"
#include "core/GameDebug.h"
#include "core/GameAvatar.h"
#include "core/GameIdentity.h"
#include "core/GamePlayers.h"
#include "core/GameProtocol.h"
#include "core/GameTunnelService.h"
#include "gui/GameTableDebugDialog.h"
#include "gui/GameWindow.h"

#include <QUuid>

#include <algorithm>

namespace {
constexpr int kInviteResendMs = 10000;   // invitations are repeated until answered
constexpr int kAcceptResendMs = 5000;    // guest: acceptance repeated until confirmed
constexpr int kInviteTimeoutSecs = 300;  // then the seat counts as "no answer"
// Game running: how long a bot keeps an invited player's seat for them. The
// first tunnel to someone can take minutes to be dug.
constexpr int kReserveSecs = 900;
constexpr int kLinkCheckMs = 3000;       // see checkLinks()
constexpr int kLinkGraceMs = 60000;      // a lost tunnel gets this long to come back
constexpr int kWaitGraceMs = 180000;     // in the waiting room (finding a new route takes a while)

const char *const kBotNames[] = { "Ada", "Max", "Zoe", "Kai", "Lou", "Mia", "Rex", "Ivy" };

QString botName(int index)
{
	return QObject::tr("%1 (bot)").arg(QLatin1String(kBotNames[index % 8]));
}

const char *stateString(GameSession::SeatState s)
{
	switch (s) {
	case GameSession::SeatHost:     return "host";
	case GameSession::SeatInvited:  return "invited";
	case GameSession::SeatJoined:   return "joined";
	case GameSession::SeatDeclined: return "declined";
	case GameSession::SeatLeft:     return "left";
	case GameSession::SeatBot:      return "bot";
	}
	return "bot";
}

GameSession::SeatState stateFromString(const QString &s)
{
	if (s == QLatin1String("host")) return GameSession::SeatHost;
	if (s == QLatin1String("invited")) return GameSession::SeatInvited;
	if (s == QLatin1String("joined")) return GameSession::SeatJoined;
	if (s == QLatin1String("declined")) return GameSession::SeatDeclined;
	if (s == QLatin1String("left")) return GameSession::SeatLeft;
	return GameSession::SeatBot;
}

GameTunnelService &net() { return GameTunnelService::instance(); }

// The peer's RetroGames does not use (or accept) the tunnel any more. This is
// an event only: the tunnel itself may still say that it can talk.
bool closedByPeer(RsGxsTunnelService::GxsTunnelStatus status)
{
	return status == RsGxsTunnelService::GxsTunnelStatus::REMOTELY_CLOSED
	       || status == RsGxsTunnelService::GxsTunnelStatus::SERVICE_REJECTED;
}
}

GameSession::GameSession(const GameModule *module, const QString &id, bool host, QObject *parent)
    : QObject(parent), mModule(module), mId(id), mHost(host)
{
	mInviteTimer.setInterval(kInviteResendMs);
	connect(&mInviteTimer, &QTimer::timeout, this, &GameSession::resendInvites);
	mLinkTimer.setInterval(kLinkCheckMs);
	connect(&mLinkTimer, &QTimer::timeout, this, &GameSession::checkLinks);
	mLinkTimer.start();
}

GameSession::~GameSession()
{
	for (SeatRecord &r : mSeats)
		if (!r.tunnel.isNull()) { net().release(r.tunnel); r.tunnel.clear(); }
	if (!mHostTunnel.isNull()) net().release(mHostTunnel);
	if (mWindow) {
		disconnect(mWindow, nullptr, this, nullptr);
		delete mWindow;
	}
}

GameSession *GameSession::host(const GameModule *module, const RsGxsId &own,
                               const QList<RsGxsId> &invitees, int seatCount, QObject *parent)
{
	const QString id = QUuid::createUuid().toString().mid(1, 36);
	auto *s = new GameSession(module, id, true, parent);
	s->mOwnId = own;
	s->mLocalSeat = 0;

	SeatRecord me;
	me.seat.kind = GameSeat::Local;
	me.seat.name = GameIdentity::displayName(own);
	me.seat.gxsId = GameIdentity::toString(own);
	me.state = SeatHost;
	me.gxs = own;
	s->mSeats.push_back(me);

	for (const RsGxsId &peer : invitees) {
		SeatRecord r;
		r.seat.kind = GameSeat::Remote;
		r.seat.name = GameIdentity::displayName(peer);
		r.seat.gxsId = GameIdentity::toString(peer);
		r.gxs = peer;
		r.invitedAt = QDateTime::currentDateTime();
		r.state = SeatInvited;
		if (net().openTunnel(peer, own, r.tunnel)) {
			net().retain(r.tunnel);
			RsGxsTunnelService::GxsTunnelInfo info;
			r.tunnelUp = net().tunnelInfo(r.tunnel, info)
			             && info.tunnel_status == RsGxsTunnelService::GxsTunnelStatus::CAN_TALK;
		}
		else {
			r.state = SeatDeclined;
			r.seat.connected = false;
		}
		s->mSeats.push_back(r);
	}

	if (module->supportsBots()) {
		seatCount = std::max(seatCount, int(s->mSeats.size()));
		seatCount = std::min(std::max(seatCount, module->minPlayers()), module->maxPlayers());
		for (int i = s->mSeats.size(); i < seatCount; ++i) {
			SeatRecord bot;
			bot.seat.kind = GameSeat::Bot;
			bot.seat.name = botName(i);
			bot.state = SeatBot;
			s->mSeats.push_back(bot);
		}
	}

	for (int i = 0; i < s->mSeats.size(); ++i)
		if (s->mSeats[i].state == SeatInvited) s->sendInvite(i);
	s->mInviteTimer.start();
	s->createWindow();
	return s;
}

GameSession *GameSession::join(const GameModule *module, const GameInvitation &invitation, QObject *parent)
{
	auto *s = new GameSession(module, invitation.sessionId, false, parent);
	s->mOwnId = invitation.ownId;
	s->mHostId = invitation.hostId;
	s->mHostTunnel = invitation.tunnel;
	net().retain(s->mHostTunnel);
	// So far only the host requested this tunnel. Request it as well, or
	// RetroShare may drop it during a short interruption.
	s->ensureHostTunnel();
	s->mLocalSeat = invitation.seat;
	s->applySeatsJson(invitation.seats);
	s->resendAccept();
	s->mInviteTimer.setInterval(kAcceptResendMs);   // guest: repeats the acceptance
	s->mInviteTimer.start();
	s->createWindow();
	return s;
}

QString GameSession::gameId() const { return mModule->id(); }

QVector<GameSeat> GameSession::seats() const
{
	QVector<GameSeat> out;
	out.reserve(mSeats.size());
	for (const SeatRecord &r : mSeats) out.push_back(r.seat);
	return out;
}

/* ------------------------------------------------------------------------ */
/* Packets                                                                   */

QJsonObject GameSession::packet(const char *type) const
{
	QJsonObject p;
	p.insert(QStringLiteral("sid"), mId);
	p.insert(QStringLiteral("t"), QLatin1String(type));
	return p;
}

bool GameSession::sendTo(const SeatRecord &seat, const QJsonObject &p)
{
	return !seat.tunnel.isNull() && net().send(seat.tunnel, p);
}

QJsonArray GameSession::seatsJson() const
{
	QJsonArray arr;
	for (const SeatRecord &r : mSeats) {
		QJsonObject o;
		o.insert(QStringLiteral("n"), r.seat.name);
		o.insert(QStringLiteral("k"), r.seat.kind == GameSeat::Bot ? QStringLiteral("bot") : QStringLiteral("human"));
		o.insert(QStringLiteral("s"), QLatin1String(stateString(r.state)));
		o.insert(QStringLiteral("c"), r.seat.connected);
		if (r.seat.kind != GameSeat::Bot && !r.seat.gxsId.isEmpty())
			o.insert(QStringLiteral("i"), r.seat.gxsId); // for avatars
		arr.append(o);
	}
	return arr;
}

void GameSession::applySeatsJson(const QJsonArray &seats)
{
	QVector<SeatRecord> list;
	for (int i = 0; i < seats.size() && i < 16; ++i) {
		const QJsonObject o = seats.at(i).toObject();
		SeatRecord r;
		r.seat.name = o.value(QStringLiteral("n")).toString().left(64);
		r.state = stateFromString(o.value(QStringLiteral("s")).toString());
		r.seat.connected = o.value(QStringLiteral("c")).toBool(true);
		if (i == mLocalSeat) r.seat.kind = GameSeat::Local;
		else if (o.value(QStringLiteral("k")).toString() == QLatin1String("bot")) r.seat.kind = GameSeat::Bot;
		else r.seat.kind = GameSeat::Remote;
		const RsGxsId shown = GameIdentity::fromString(o.value(QStringLiteral("i")).toString().left(64));
		if (r.seat.kind != GameSeat::Bot && !shown.isNull()) r.seat.gxsId = GameIdentity::toString(shown);
		if (i == 0) { r.gxs = mHostId; r.seat.gxsId = GameIdentity::toString(mHostId); }
		if (i == mLocalSeat) r.seat.gxsId = GameIdentity::toString(mOwnId);
		list.push_back(r);
	}
	if (list.isEmpty()) return;
	// Keep the host's connection state, which only we can observe.
	if (!mSeats.isEmpty()) list[0].seat.connected = mSeats[0].seat.connected;
	mSeats = list;
}

void GameSession::broadcastSeats(const char *type)
{
	if (!mHost) return;
	QJsonObject p = packet(type);
	p.insert(QStringLiteral("seats"), seatsJson());
	for (const SeatRecord &r : mSeats)
		if (r.state == SeatJoined) sendTo(r, p);
}

void GameSession::sendInvite(int index)
{
	SeatRecord &r = mSeats[index];
	QJsonObject p = packet(GameProtocol::Type::Invite);
	p.insert(QStringLiteral("g"), mModule->id());
	p.insert(QStringLiteral("gv"), mModule->protocolVersion());
	p.insert(QStringLiteral("host"), mSeats[0].seat.name);
	p.insert(QStringLiteral("seat"), index);
	p.insert(QStringLiteral("seats"), seatsJson());
	sendTo(r, p);
}

void GameSession::resendInvites()
{
	if (mPhase == Ended) { mInviteTimer.stop(); return; }
	if (!mHost) { retryAccept(); return; }
	const QDateTime now = QDateTime::currentDateTime();
	bool changedSeats = false;
	bool pending = false;
	for (int i = 0; i < mSeats.size(); ++i) {
		SeatRecord &r = mSeats[i];
		if (!r.reservedFor.isNull()) {
			// Game running, a bot keeps the seat warm for the invited player.
			if (r.invitedAt.secsTo(now) > kReserveSecs) dropReservation(i, true);
			else { ensureTunnel(r, r.reservedFor); sendInvite(i); pending = true; }
			continue;
		}
		if (r.state != SeatInvited) continue;
		pending = true;
		if (r.invitedAt.secsTo(now) > kInviteTimeoutSecs) {
			// No answer: free the tunnel, the seat will be a bot.
			sendTo(r, [&] { QJsonObject p = packet(GameProtocol::Type::Leave);
			                p.insert(QStringLiteral("why"), QStringLiteral("expired")); return p; }());
			net().release(r.tunnel);
			r.tunnel.clear();
			r.state = SeatDeclined;
			r.seat.connected = false;
			changedSeats = true;
		} else {
			ensureTunnel(r, r.gxs);
			sendInvite(i);
		}
	}
	if (changedSeats) { broadcastSeats(GameProtocol::Type::Lobby); updateWindow(); emit changed(); }
	if (!pending) mInviteTimer.stop();
}

void GameSession::resendAccept()
{
	if (mHost || mPhase != Waiting) return;
	net().send(mHostTunnel, packet(GameProtocol::Type::Accept));
}

void GameSession::inviteRepeated(const RsGxsTunnelId &tunnel, const RsGxsId &peer)
{
	if (mHost || peer != mHostId) return;
	useHostTunnel(tunnel);
	resendAccept();
}

void GameSession::useHostTunnel(const RsGxsTunnelId &tunnel)
{
	if (mHost || tunnel.isNull() || tunnel == mHostTunnel) return;
	GameDebug::instance().note(mId, tr("talking to the host over another tunnel from now on"), mHostId, tunnel);
	net().retain(tunnel);
	if (!mHostTunnel.isNull()) net().release(mHostTunnel);
	mHostTunnel = tunnel;
}

bool GameSession::hostConfirmedUs() const
{
	return mLocalSeat >= 0 && mLocalSeat < mSeats.size() && mSeats[mLocalSeat].state == SeatJoined;
}

void GameSession::retryAccept()
{
	if (mHost || mPhase != Waiting) { mInviteTimer.stop(); return; }
	// Confirmed: a slow check (every 3rd tick) in case the start got lost.
	if (hostConfirmedUs() && ++mRetryTick % 3 != 0) return;
	if (!hostConfirmedUs())
		GameDebug::instance().note(mId, tr("the host has not confirmed us yet – sending accept again"), mHostId, mHostTunnel);
	resendAccept();
}

void GameSession::ensureTunnel(SeatRecord &r, const RsGxsId &peer)
{
	RsGxsTunnelId tunnel;
	if (peer.isNull() || !net().reconnect(r.tunnel, peer, mOwnId, tunnel) || tunnel == r.tunnel) return;
	net().retain(tunnel);
	if (!r.tunnel.isNull()) net().release(r.tunnel);
	r.tunnel = tunnel;
}

void GameSession::ensureHostTunnel()
{
	RsGxsTunnelId tunnel;
	if (net().reconnect(mHostTunnel, mHostId, mOwnId, tunnel)) useHostTunnel(tunnel);
}

void GameSession::checkLinks()
{
	if (mPhase == Ended) { mLinkTimer.stop(); return; }
	RsGxsTunnelService::GxsTunnelInfo info;
	if (!mHost) {
		if (!mHostTunnel.isNull() && !net().tunnelInfo(mHostTunnel, info)) {
			mResync = true;
			handleTunnelStatus(mHostTunnel, RsGxsTunnelService::GxsTunnelStatus::TUNNEL_DN);
		}
		ensureHostTunnel();
		return;
	}
	for (int i = 0; i < mSeats.size(); ++i) {
		const RsGxsTunnelId tunnel = mSeats[i].tunnel;
		if (tunnel.isNull()) continue;
		if (!net().tunnelInfo(tunnel, info))
			handleTunnelStatus(tunnel, RsGxsTunnelService::GxsTunnelStatus::TUNNEL_DN);
		ensureTunnel(mSeats[i], mSeats[i].reservedFor.isNull() ? mSeats[i].gxs : mSeats[i].reservedFor);
	}
}

int GameSession::seatOf(const RsGxsId &peer) const
{
	for (int i = 0; i < mSeats.size(); ++i)
		if (mSeats[i].seat.kind == GameSeat::Remote && mSeats[i].gxs == peer
		        && (mSeats[i].state == SeatInvited || mSeats[i].state == SeatJoined))
			return i;
	return -1;
}

bool GameSession::usesTunnel(const RsGxsTunnelId &tunnel) const
{
	if (!mHost) return tunnel == mHostTunnel;
	for (const SeatRecord &r : mSeats)
		if (r.tunnel == tunnel) return true;
	return false;
}

void GameSession::handlePacket(const RsGxsTunnelId &tunnel, const RsGxsId &peer, const QJsonObject &p)
{
	if (mPhase == Ended) return;
	const QString type = p.value(QStringLiteral("t")).toString();

	if (mHost) {
		if (mPhase == Playing) {
			const int reserved = reservedSeatOf(peer);
			if (reserved >= 0) {
				if (type == QLatin1String(GameProtocol::Type::Seen)) {
					if (!mSeats[reserved].seen) { mSeats[reserved].seen = true; updateWindow(); }
				} else if (type == QLatin1String(GameProtocol::Type::Accept)) {
					GameDebug::instance().note(mId, tr("late join: takes over the bot"), peer, tunnel);
					lateJoin(reserved, tunnel);
				}
				else if (type == QLatin1String(GameProtocol::Type::Decline)
				         || type == QLatin1String(GameProtocol::Type::Leave)) dropReservation(reserved, false);
				return;
			}
		}
		const int idx = seatOf(peer);
		if (idx < 0) {
			GameDebug::instance().note(mId, tr("%1 from an identity not expected at this table").arg(type), peer, tunnel, true);
			// Someone we no longer expect at this table.
			if (type == QLatin1String(GameProtocol::Type::Accept) || type == QLatin1String(GameProtocol::Type::Game)) {
				QJsonObject reply = packet(GameProtocol::Type::Leave);
				reply.insert(QStringLiteral("why"), mPhase == Playing ? QStringLiteral("started") : QStringLiteral("closed"));
				net().send(tunnel, reply);
			}
			return;
		}
		SeatRecord &r = mSeats[idx];
		if (r.tunnel != tunnel) {
			net().retain(tunnel);
			if (!r.tunnel.isNull()) net().release(r.tunnel);
			r.tunnel = tunnel;
		}
		if (!r.seat.connected) {
			r.seat.connected = true; // any packet proves the route works
			if (mPhase == Playing) { broadcastSeats(GameProtocol::Type::Seats); if (mInstance) mInstance->seatsChanged(); }
			updateWindow();
		}

		if (type == QLatin1String(GameProtocol::Type::Seen)) {
			if (!r.seen) { r.seen = true; r.tunnelUp = true; updateWindow(); }
		} else if (type == QLatin1String(GameProtocol::Type::Accept)) {
			if (mPhase == Waiting && r.state == SeatInvited) {
				GameDebug::instance().note(mId, tr("%1 joined the table").arg(r.seat.name), peer, tunnel);
				r.state = SeatJoined;
				broadcastSeats(GameProtocol::Type::Lobby);
				updateWindow();
				emit changed();
			} else if (mPhase == Waiting && r.state == SeatJoined) {
				// Our confirmation got lost: tell this player again.
				GameDebug::instance().note(mId, tr("accept again – confirming once more"), peer, tunnel);
				QJsonObject lobby = packet(GameProtocol::Type::Lobby);
				lobby.insert(QStringLiteral("seats"), seatsJson());
				sendTo(r, lobby);
			} else if (mPhase == Playing && r.state == SeatJoined) {
				// Joined, but the start never arrived.
				GameDebug::instance().note(mId, tr("accept during the game – sending the start again"), peer, tunnel);
				QJsonObject start = packet(GameProtocol::Type::Start);
				start.insert(QStringLiteral("seats"), seatsJson());
				start.insert(QStringLiteral("seat"), idx);
				sendTo(r, start);
			}
		} else if (type == QLatin1String(GameProtocol::Type::Decline)) {
			if (r.state == SeatInvited) {
				net().release(r.tunnel);
				r.tunnel.clear();
				r.state = SeatDeclined;
				r.seat.connected = false;
				broadcastSeats(GameProtocol::Type::Lobby);
				updateWindow();
				emit changed();
			}
		} else if (type == QLatin1String(GameProtocol::Type::Leave)) {
			seatLeft(idx, tr("left the table"));
		} else if (type == QLatin1String(GameProtocol::Type::Game)) {
			if (mPhase == Playing && r.state == SeatJoined && mInstance)
				mInstance->receive(idx, p.value(QStringLiteral("d")).toObject());
		}
		return;
	}

	// Guest: only the host talks to us, on whichever tunnel works.
	if (peer != mHostId) {
		GameDebug::instance().note(mId, tr("%1 not from the host – ignored").arg(type), peer, tunnel, true);
		return;
	}
	useHostTunnel(tunnel);
	if (!mSeats.isEmpty() && !mSeats[0].seat.connected) { mSeats[0].seat.connected = true; updateWindow(); }

	if (type == QLatin1String(GameProtocol::Type::Lobby)) {
		if (mPhase != Waiting) return;
		applySeatsJson(p.value(QStringLiteral("seats")).toArray());
		updateWindow();
		emit changed();
	} else if (type == QLatin1String(GameProtocol::Type::Start)) {
		if (mPhase != Waiting) return;
		GameDebug::instance().note(mId, tr("the game started"), peer, tunnel);
		const int seat = p.value(QStringLiteral("seat")).toInt(-1);
		const QJsonArray seats = p.value(QStringLiteral("seats")).toArray();
		if (seat <= 0 || seat >= seats.size()) return;
		// The game engines expect a seat count the game allows (Hearts: 4).
		if (seats.size() < mModule->minPlayers() || seats.size() > mModule->maxPlayers()) {
			GameDebug::instance().note(mId, tr("start ignored: %1 seats").arg(seats.size()), peer, tunnel, true);
			return;
		}
		mLocalSeat = seat;
		applySeatsJson(seats);
		mPhase = Playing;
		createInstance();
		if (mInstance) mInstance->start();
		recordPlayers();
		updateWindow();
		emit changed();
	} else if (type == QLatin1String(GameProtocol::Type::Seats)) {
		if (mPhase != Playing) return;
		const QVector<SeatRecord> before = mSeats;
		applySeatsJson(p.value(QStringLiteral("seats")).toArray());
		if (mSeats.size() != before.size()) { mSeats = before; return; } // seats are fixed once started
		if (mInstance) mInstance->seatsChanged();
		updateWindow();
	} else if (type == QLatin1String(GameProtocol::Type::Game)) {
		if (mPhase == Playing && mInstance) mInstance->receive(0, p.value(QStringLiteral("d")).toObject());
	} else if (type == QLatin1String(GameProtocol::Type::Leave)) {
		const QString why = p.value(QStringLiteral("why")).toString();
		if (why == QLatin1String("started"))
			endSession(tr("The game started without you."));
		else if (why == QLatin1String("expired"))
			endSession(tr("The invitation expired."));
		else
			endSession(tr("The host closed the table."));
	}
}

void GameSession::handleTunnelStatus(const RsGxsTunnelId &tunnel, RsGxsTunnelService::GxsTunnelStatus status)
{
	if (mPhase == Ended) return;

	if (!mHost) {
		if (tunnel != mHostTunnel || mSeats.isEmpty()) return;
		if (status == RsGxsTunnelService::GxsTunnelStatus::CAN_TALK) {
			mSeats[0].seat.connected = true;
			if (mInstance) emit mInstance->statusMessage(tr("Connected to the host again."));
			// Packets may have been lost with the old tunnel.
			if (mResync && mPhase == Playing && mInstance) mInstance->start();
			mResync = false;
		} else {
			// Down, or closed: only an explicit "leave" ends the table. Get a
			// tunnel again and give the host time to come back.
			if (closedByPeer(status)) {
				GameDebug::instance().note(mId, tr("the tunnel to the host was closed – reconnecting"), mHostId, tunnel, true);
				ensureHostTunnel();
				// No CAN_TALK follows if the tunnel itself still works: ask
				// right away. A host without this table answers "leave".
				if (mPhase == Playing && mInstance) mInstance->start();
			}
			mResync = true;
			if (!mSeats[0].seat.connected) return;
			mSeats[0].seat.connected = false;
			const int epoch = ++mHostDownEpoch;
			if (mInstance) emit mInstance->statusMessage(tr("Connection to the host lost, waiting for it to come back…"));
			QTimer::singleShot(mPhase == Waiting ? kWaitGraceMs : kLinkGraceMs, this, [this, epoch] {
				if (mPhase != Ended && epoch == mHostDownEpoch && !mSeats.isEmpty() && !mSeats[0].seat.connected)
					endSession(tr("The connection to the host was lost."));
			});
		}
		if (mInstance) mInstance->seatsChanged();
		updateWindow();
		return;
	}

	for (int i = 0; i < mSeats.size(); ++i) {
		SeatRecord &r = mSeats[i];
		if (r.tunnel != tunnel) continue;
		if (status == RsGxsTunnelService::GxsTunnelStatus::CAN_TALK) r.tunnelUp = true;
		else if (status == RsGxsTunnelService::GxsTunnelStatus::TUNNEL_DN) r.tunnelUp = false;
		const bool closed = closedByPeer(status);
		if (closed) {
			// Get a tunnel again rather than giving the player up at once.
			GameDebug::instance().note(mId, tr("tunnel to %1 was closed – reconnecting").arg(r.seat.name),
			                           r.reservedFor.isNull() ? r.gxs : r.reservedFor, tunnel, true);
			r.tunnelUp = false;
			ensureTunnel(r, r.reservedFor.isNull() ? r.gxs : r.reservedFor);
		}
		if (!r.reservedFor.isNull()) {
			if (status == RsGxsTunnelService::GxsTunnelStatus::CAN_TALK) sendInvite(i);
			continue;
		}
		if (status == RsGxsTunnelService::GxsTunnelStatus::CAN_TALK) {
			if (r.state == SeatInvited) sendInvite(i);
			if (!r.seat.connected) {
				r.seat.connected = true;
				if (mPhase == Playing) { broadcastSeats(GameProtocol::Type::Seats); if (mInstance) mInstance->seatsChanged(); }
				else broadcastSeats(GameProtocol::Type::Lobby);
			}
		} else if (status == RsGxsTunnelService::GxsTunnelStatus::TUNNEL_DN || closed) {
			// Before an invitation is answered the tunnel is often still being dug.
			if (r.state != SeatJoined || !r.seat.connected) continue;
			r.seat.connected = false;
			const int epoch = ++r.downEpoch;
			if (mPhase == Playing) { broadcastSeats(GameProtocol::Type::Seats); if (mInstance) mInstance->seatsChanged(); }
			else broadcastSeats(GameProtocol::Type::Lobby);
			QTimer::singleShot(mPhase == Waiting ? kWaitGraceMs : kLinkGraceMs, this, [this, i, epoch] {
				if (mPhase == Ended || i >= mSeats.size()) return;
				const SeatRecord &s = mSeats[i];
				if (s.downEpoch == epoch && !s.seat.connected && s.state == SeatJoined)
					seatLeft(i, tr("lost the connection"));
			});
		}
	}
	updateWindow();
}

void GameSession::seatLeft(int index, const QString &reason)
{
	if (index <= 0 || index >= mSeats.size()) return;
	SeatRecord &r = mSeats[index];
	if (r.state != SeatInvited && r.state != SeatJoined) return;
	if (!r.tunnel.isNull()) { net().release(r.tunnel); r.tunnel.clear(); }
	const QString name = r.seat.name;

	if (mPhase == Waiting) {
		r.state = SeatLeft;
		r.seat.connected = false;
		broadcastSeats(GameProtocol::Type::Lobby);
	} else {
		r.seat.kind = GameSeat::Bot;
		r.seat.name = tr("%1 (bot)").arg(name);
		r.seat.connected = true;
		r.state = SeatBot;
		r.gxs.clear();
		r.seat.gxsId.clear();
		broadcastSeats(GameProtocol::Type::Seats);
		if (mInstance) {
			mInstance->seatsChanged();
			emit mInstance->statusMessage(tr("%1 %2 – a bot plays on.").arg(name, reason));
		}
	}
	updateWindow();
	emit changed();
}

int GameSession::reservedSeatOf(const RsGxsId &peer) const
{
	for (int i = 0; i < mSeats.size(); ++i)
		if (!mSeats[i].reservedFor.isNull() && mSeats[i].reservedFor == peer) return i;
	return -1;
}

void GameSession::lateJoin(int index, const RsGxsTunnelId &tunnel)
{
	SeatRecord &r = mSeats[index];
	if (r.tunnel != tunnel) {
		net().retain(tunnel);
		if (!r.tunnel.isNull()) net().release(r.tunnel);
		r.tunnel = tunnel;
	}
	r.gxs = r.reservedFor;
	r.reservedFor.clear();
	r.seat.kind = GameSeat::Remote;
	r.seat.name = r.invitedName;
	r.seat.gxsId = GameIdentity::toString(r.gxs);
	r.seat.connected = true;
	r.state = SeatJoined;
	GamePlayers::instance().recordGame(r.seat.gxsId, r.seat.name);

	QJsonObject p = packet(GameProtocol::Type::Start);
	p.insert(QStringLiteral("seats"), seatsJson());
	p.insert(QStringLiteral("seat"), index);
	sendTo(r, p);
	broadcastSeats(GameProtocol::Type::Seats);
	if (mInstance) {
		mInstance->seatsChanged();
		emit mInstance->statusMessage(tr("%1 joined and takes over from the bot.").arg(r.seat.name));
	}
	updateWindow();
	emit changed();
}

void GameSession::dropReservation(int index, bool notify)
{
	SeatRecord &r = mSeats[index];
	if (r.reservedFor.isNull()) return;
	if (notify) {
		QJsonObject p = packet(GameProtocol::Type::Leave);
		p.insert(QStringLiteral("why"), QStringLiteral("expired"));
		sendTo(r, p);
	}
	if (!r.tunnel.isNull()) { net().release(r.tunnel); r.tunnel.clear(); }
	r.reservedFor.clear();
	updateWindow();
	emit changed();
}

/* ------------------------------------------------------------------------ */
/* Game flow                                                                 */

bool GameSession::canStart() const
{
	if (!mHost || mPhase != Waiting) return false;
	if (mModule->supportsBots()) return mSeats.size() >= mModule->minPlayers();
	int humans = 0;
	for (const SeatRecord &r : mSeats)
		if (r.state == SeatHost || r.state == SeatJoined) ++humans;
	return humans >= mModule->minPlayers();
}

void GameSession::startGame()
{
	if (!canStart()) return;
	GameDebug::instance().note(mId, tr("start pressed"));
	for (const SeatRecord &r : mSeats)
		if (r.state == SeatInvited)
			GameDebug::instance().note(mId, tr("%1 has not joined (yet) – a bot keeps the seat").arg(r.seat.name), r.gxs, r.tunnel, true);
	mInviteTimer.stop();

	QVector<SeatRecord> seats;
	int botIndex = 0;
	bool reserved = false;
	for (SeatRecord r : mSeats) {
		// With bots, an unanswered invitation stays open: a bot plays the seat
		// until the invited player joins (see lateJoin()).
		const bool keepInvite = r.state == SeatInvited && mModule->supportsBots();
		if (r.state == SeatInvited && !keepInvite) {
			QJsonObject p = packet(GameProtocol::Type::Leave);
			p.insert(QStringLiteral("why"), QStringLiteral("started"));
			sendTo(r, p);
		}
		if (r.state == SeatInvited || r.state == SeatDeclined || r.state == SeatLeft) {
			if (!keepInvite && !r.tunnel.isNull()) { net().release(r.tunnel); r.tunnel.clear(); }
			if (!mModule->supportsBots()) continue;
			if (keepInvite) {
				r.reservedFor = r.gxs;
				r.invitedName = r.seat.name;
				reserved = true;
			}
			r.seat.kind = GameSeat::Bot;
			r.seat.name = botName(botIndex);
			r.seat.connected = true;
			r.state = SeatBot;
			r.gxs.clear();
			r.seat.gxsId.clear();
		}
		if (r.state == SeatBot) r.seat.name = botName(botIndex++);
		seats.push_back(r);
	}
	mSeats = seats;
	mPhase = Playing;
	if (reserved) mInviteTimer.start();

	const QJsonArray seatList = seatsJson();
	for (int i = 0; i < mSeats.size(); ++i) {
		if (mSeats[i].state != SeatJoined) continue;
		QJsonObject p = packet(GameProtocol::Type::Start);
		p.insert(QStringLiteral("seats"), seatList);
		p.insert(QStringLiteral("seat"), i);
		sendTo(mSeats[i], p);
	}

	createInstance();
	if (mInstance) mInstance->start();
	recordPlayers();
	updateWindow();
	emit changed();
}

void GameSession::recordPlayers()
{
	// Everyone we play with ends up in "My players".
	for (int i = 0; i < mSeats.size(); ++i) {
		const SeatRecord &r = mSeats[i];
		if (i == mLocalSeat || r.seat.kind != GameSeat::Remote || r.seat.gxsId.isEmpty()) continue;
		GamePlayers::instance().recordGame(r.seat.gxsId, r.seat.name);
	}
}

void GameSession::createInstance()
{
	if (mInstance) return;
	mInstance = mModule->createInstance(this, this);
	if (!mInstance) return;
	connect(mInstance, &GameInstance::statusMessage, this, [this](const QString &text) {
		if (mWindow) mWindow->setStatus(text);
	});
	connect(mInstance, &GameInstance::debugStateChanged, this, &GameSession::logState);
	if (mWindow) mWindow->setGameWidget(mInstance->createWidget(mWindow));
}

void GameSession::logState()
{
	// One line per state, kept even while the debug window is closed, so the
	// window shows the whole table when it is opened later. A SHA-256 of a
	// few hundred bytes per move costs nothing.
	if (!mInstance) return;
	const QJsonObject state = mInstance->debugState();
	GameDebugEntry e;
	e.msecs = QDateTime::currentMSecsSinceEpoch();
	e.kind = GameDebugEntry::Note;
	e.table = GameDebug::shortTable(mId);
	e.message = QStringLiteral("state");
	e.note = tr("seq %1, hash %2")
	         .arg(qint64(state.value(QStringLiteral("seq")).toDouble()))
	         .arg(GameDebug::stateHash(GameDebug::sharedState(state, mInstance->debugPrivateKeys())));
	mStateLog.append(e);
	if (mStateLog.size() > 1000) mStateLog.removeFirst();
	emit stateLogged(e);
}

void GameSession::showDebugWindow()
{
	if (!mWindow) return;
	if (!mDebugDialog) {
		// Child of the table window: closed together with it.
		mDebugDialog = new GameTableDebugDialog(this, mWindow);
		mDebugDialog->setAttribute(Qt::WA_DeleteOnClose);
	}
	mDebugDialog->show();
	mDebugDialog->raise();
	mDebugDialog->activateWindow();
}

void GameSession::sendToSeat(int seat, const QJsonObject &message)
{
	if (!mHost || mPhase != Playing || seat < 0 || seat >= mSeats.size()) return;
	const SeatRecord &r = mSeats[seat];
	if (r.seat.kind != GameSeat::Remote || r.state != SeatJoined) return;
	QJsonObject p = packet(GameProtocol::Type::Game);
	p.insert(QStringLiteral("d"), message);
	sendTo(r, p);
}

void GameSession::sendToHost(const QJsonObject &message)
{
	if (mHost || mPhase != Playing) return;
	QJsonObject p = packet(GameProtocol::Type::Game);
	p.insert(QStringLiteral("d"), message);
	net().send(mHostTunnel, p);
}

void GameSession::leaveTable()
{
	if (mPhase == Ended) return;
	if (mHost) {
		QJsonObject p = packet(GameProtocol::Type::Leave);
		p.insert(QStringLiteral("why"), QStringLiteral("closed"));
		for (const SeatRecord &r : mSeats)
			if (r.state == SeatInvited || r.state == SeatJoined || !r.reservedFor.isNull()) sendTo(r, p);
		endSession(tr("You closed the table."));
	} else {
		QJsonObject p = packet(GameProtocol::Type::Leave);
		p.insert(QStringLiteral("why"), QStringLiteral("left"));
		net().send(mHostTunnel, p);
		endSession(tr("You left the table."));
	}
}

void GameSession::endSession(const QString &reason)
{
	if (mPhase == Ended) return;
	GameDebug::instance().note(mId, tr("table ended: %1").arg(reason));
	mPhase = Ended;
	mEndReason = reason;
	mInviteTimer.stop();
	mLinkTimer.stop();
	for (SeatRecord &r : mSeats)
		if (!r.tunnel.isNull()) { net().release(r.tunnel); r.tunnel.clear(); }
	if (!mHostTunnel.isNull()) { net().release(mHostTunnel); mHostTunnel.clear(); }
	if (mInstance) mInstance->sessionEnded(reason);
	updateWindow();
	emit changed();
	if (mWindowClosed) emit finished();
}

/* ------------------------------------------------------------------------ */
/* Window                                                                    */

QString GameSession::title() const
{
	const QString hostName = mSeats.isEmpty() ? QString() : mSeats[0].seat.name;
	return mHost ? tr("%1 – your table").arg(mModule->name())
	             : tr("%1 – %2's table").arg(mModule->name(), hostName);
}

QString GameSession::statusText() const
{
	switch (mPhase) {
	case Waiting: {
		if (!mHost)
			return hostConfirmedUs() ? tr("You're in! Waiting for the host to start the game")
			                         : tr("Telling %1 that you join…").arg(mSeats.isEmpty() ? QString() : mSeats[0].seat.name);
		int invited = 0, joined = 0;
		for (const SeatRecord &r : mSeats) {
			if (r.state == SeatInvited) ++invited;
			if (r.state == SeatJoined) ++joined;
		}
		if (invited > 0)
			return tr("%1 joined, waiting for %2 more").arg(joined).arg(invited);
		return joined > 0 ? tr("Everyone is here – start when you're ready!")
		                  : tr("Nobody else is coming – the computer fills the seats!");
	}
	case Playing: return tr("Playing");
	case Ended: return mEndReason;
	}
	return QString();
}

QString GameSession::seatStateText(const SeatRecord &r) const
{
	if (!r.seat.connected && (r.state == SeatJoined || r.state == SeatHost)) return tr("Connection lost…");
	switch (r.state) {
	case SeatHost:     return tr("Host");
	case SeatInvited:
		if (r.seen) return tr("Invitation received, deciding…");
		return r.tunnelUp ? tr("Invitation sent…") : tr("Connecting to %1…").arg(r.seat.name);
	case SeatJoined:   return tr("Joined");
	case SeatDeclined: return mHost && mPhase == Waiting ? tr("No answer – bot plays") : tr("Declined");
	case SeatLeft:     return tr("Left – bot plays");
	case SeatBot:
		if (r.reservedFor.isNull()) return tr("Computer player");
		if (r.seen) return tr("Bot until %1 joins").arg(r.invitedName);
		return r.tunnelUp ? tr("Bot – invitation sent to %1").arg(r.invitedName)
		                  : tr("Bot – still connecting to %1").arg(r.invitedName);
	}
	return QString();
}

void GameSession::createWindow()
{
	mWindow = new GameWindow;
	mWindow->setGameIcon(mModule->icon());
	connect(mWindow, &GameWindow::startClicked, this, &GameSession::startGame);
	connect(mWindow, &GameWindow::debugClicked, this, &GameSession::showDebugWindow);
	// React while the window is still intact; destroyed() is only the
	// fallback for windows deleted some other way.
	auto windowGone = [this] {
		if (mWindowClosed) return;
		mWindowClosed = true;
		if (mPhase != Ended) leaveTable(); // emits finished() from endSession()
		else emit finished();
	};
	connect(mWindow, &GameWindow::closing, this, windowGone);
	connect(mWindow, &QObject::destroyed, this, windowGone);
	updateWindow();
	mWindow->show();
}

void GameSession::showWindow()
{
	if (!mWindow) return;
	mWindow->showNormal();
	mWindow->raise();
	mWindow->activateWindow();
}

void GameSession::updateWindow()
{
	if (!mWindow) return;
	mWindow->setTitle(title());
	QVector<GameSeatRow> rows;
	for (int i = 0; i < mSeats.size(); ++i) {
		const SeatRecord &r = mSeats[i];
		GameSeatRow row;
		row.avatar = GameAvatar::forId(r.seat.kind == GameSeat::Bot ? QString() : r.seat.gxsId, 80);
		row.you = i == mLocalSeat;
		row.name = row.you ? tr("%1 (you)").arg(r.seat.name) : r.seat.name;
		const bool waitingGuest = !mHost && row.you && mPhase == Waiting;
		row.state = waitingGuest ? (hostConfirmedUs() ? tr("Joined") : tr("Confirming…")) : seatStateText(r);
		if (!r.seat.connected && (r.state == SeatJoined || r.state == SeatHost)) row.tone = GameSeatRow::Problem;
		else switch (r.state) {
		case SeatHost:     row.tone = GameSeatRow::Host; break;
		case SeatJoined:   row.tone = GameSeatRow::Good; break;
		case SeatInvited:  row.tone = GameSeatRow::Pending; break;
		case SeatDeclined:
		case SeatLeft:     row.tone = GameSeatRow::Problem; break;
		case SeatBot:      row.tone = r.reservedFor.isNull() ? GameSeatRow::Neutral : GameSeatRow::Pending; break;
		}
		if (waitingGuest) row.tone = hostConfirmedUs() ? GameSeatRow::Good : GameSeatRow::Pending;
		rows.push_back(row);
	}
	mWindow->setSeats(rows);
	mWindow->setWaitingText(statusText());
	mWindow->setStartVisible(mHost && mPhase == Waiting);
	mWindow->setStartEnabled(canStart());
	mWindow->setActive(mPhase != Ended);
	if (mPhase == Ended) mWindow->setEnded(mEndReason);
}
