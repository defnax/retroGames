/*******************************************************************************
 * core/GameDebug.cpp                                                          *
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

#include "core/GameDebug.h"
#include "core/GameIdentity.h"

#include <QDateTime>

#include <iostream>

namespace {
constexpr int kMaxEntries = 4000;
}

GameDebug &GameDebug::instance()
{
	static GameDebug *debug = new GameDebug; // never deleted, like the tunnel service
	return *debug;
}

QString GameDebug::shortTunnel(const RsGxsTunnelId &tunnel)
{
	return tunnel.isNull() ? QString() : QString::fromStdString(tunnel.toStdString()).left(8);
}

QString GameDebug::shortTable(const QString &sessionId)
{
	return sessionId.left(8);
}

QString GameDebug::peerText(const RsGxsId &peer)
{
	if (peer.isNull()) return QString();
	const QString id = QString::fromStdString(peer.toStdString()).left(8);
	const QString name = GameIdentity::displayName(peer);
	return name.isEmpty() || name.startsWith(id) ? id : QStringLiteral("%1 (%2)").arg(name, id);
}

QString GameDebug::statusText(uint32_t status)
{
	switch (status) {
	case RsGxsTunnelService::RS_GXS_TUNNEL_STATUS_UNKNOWN: return tr("Unknown");
	case RsGxsTunnelService::RS_GXS_TUNNEL_STATUS_TUNNEL_DN: return tr("Down – looking for a route");
	case RsGxsTunnelService::RS_GXS_TUNNEL_STATUS_CAN_TALK: return tr("Can talk");
	case RsGxsTunnelService::RS_GXS_TUNNEL_STATUS_REMOTELY_CLOSED: return tr("Closed by the other side");
	}
	return tr("Status %1").arg(status);
}

QString GameDebug::kindText(GameDebugEntry::Kind kind)
{
	switch (kind) {
	case GameDebugEntry::In: return tr("in");
	case GameDebugEntry::Out: return tr("out");
	case GameDebugEntry::Drop: return tr("dropped");
	case GameDebugEntry::Status: return tr("tunnel");
	case GameDebugEntry::Note: return tr("note");
	}
	return QString();
}

void GameDebug::add(const GameDebugEntry &e)
{
	mEntries.push_back(e);
	if (mEntries.size() > kMaxEntries) mEntries.remove(0, mEntries.size() - kMaxEntries + 500);
	if (e.problem || e.kind == GameDebugEntry::Status || e.kind == GameDebugEntry::Drop)
		std::cerr << "RetroGames: [" << kindText(e.kind).toStdString() << "] tunnel " << e.tunnel.toStdString()
		          << " " << e.peer.toStdString() << " " << e.table.toStdString() << " " << e.message.toStdString()
		          << " " << e.note.toStdString() << std::endl;
	emit added(e);
}

void GameDebug::packet(GameDebugEntry::Kind kind, const RsGxsTunnelId &tunnel, const RsGxsId &peer,
                       const QString &table, const QString &message, int bytes, const QString &note, bool problem)
{
	GameDebugEntry e;
	e.msecs = QDateTime::currentMSecsSinceEpoch();
	e.kind = kind;
	e.tunnel = shortTunnel(tunnel);
	e.peer = peerText(peer);
	e.table = shortTable(table);
	e.message = message;
	e.bytes = bytes;
	e.note = note;
	e.problem = problem || kind == GameDebugEntry::Drop;
	add(e);
}

void GameDebug::status(const RsGxsTunnelId &tunnel, uint32_t status)
{
	GameDebugEntry e;
	e.msecs = QDateTime::currentMSecsSinceEpoch();
	e.kind = GameDebugEntry::Status;
	e.tunnel = shortTunnel(tunnel);
	e.note = statusText(status);
	e.problem = status != RsGxsTunnelService::RS_GXS_TUNNEL_STATUS_CAN_TALK;
	add(e);
}

void GameDebug::note(const QString &table, const QString &text, const RsGxsId &peer,
                     const RsGxsTunnelId &tunnel, bool problem)
{
	GameDebugEntry e;
	e.msecs = QDateTime::currentMSecsSinceEpoch();
	e.kind = GameDebugEntry::Note;
	e.tunnel = shortTunnel(tunnel);
	e.peer = peerText(peer);
	e.table = shortTable(table);
	e.note = text;
	e.problem = problem;
	add(e);
}

void GameDebug::clear()
{
	mEntries.clear();
	emit cleared();
}
