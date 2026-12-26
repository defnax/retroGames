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

#include <QCryptographicHash>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>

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

QString GameDebug::statusText(RsGxsTunnelService::GxsTunnelStatus status)
{
	switch (status) {
	case RsGxsTunnelService::GxsTunnelStatus::UNKNOWN: return tr("Unknown");
	case RsGxsTunnelService::GxsTunnelStatus::TUNNEL_DN: return tr("Down – looking for a route");
	case RsGxsTunnelService::GxsTunnelStatus::CAN_TALK: return tr("Can talk");
	case RsGxsTunnelService::GxsTunnelStatus::REMOTELY_CLOSED: return tr("Closed by the other side");
	case RsGxsTunnelService::GxsTunnelStatus::SERVICE_REJECTED: return tr("Refused by the other side");
	}
	return tr("Status %1").arg(int(status));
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

void GameDebug::status(const RsGxsTunnelId &tunnel, RsGxsTunnelService::GxsTunnelStatus status)
{
	GameDebugEntry e;
	e.msecs = QDateTime::currentMSecsSinceEpoch();
	e.kind = GameDebugEntry::Status;
	e.tunnel = shortTunnel(tunnel);
	e.note = statusText(status);
	e.problem = status != RsGxsTunnelService::GxsTunnelStatus::CAN_TALK;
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

QString GameDebug::packetLabel(const QJsonObject &packet)
{
	QString label = packet.value(QStringLiteral("t")).toString();
	const QJsonObject d = packet.value(QStringLiteral("d")).toObject();
	const QString type = d.value(QStringLiteral("type")).toString();
	if (!type.isEmpty()) label += QLatin1Char('/') + type;
	if (d.contains(QStringLiteral("seq")))
		label += QStringLiteral(" #%1").arg(qint64(d.value(QStringLiteral("seq")).toDouble()));
	return label;
}

QJsonObject GameDebug::sharedState(const QJsonObject &state, const QStringList &privateKeys)
{
	// Keys every game sends that are not the same on every seat.
	static const QStringList common = {
	    QStringLiteral("seq"), QStringLiteral("me"), QStringLiteral("dl"), QStringLiteral("ev"),
	    QStringLiteral("hand"), QStringLiteral("play"), QStringLiteral("drawn"), QStringLiteral("canDraw"),
	    QStringLiteral("canPass"), QStringLiteral("canOne"), QStringLiteral("err")};
	QJsonObject shared = state;
	for (const QString &key : common + privateKeys) {
		const int dot = key.indexOf(QLatin1Char('.'));
		if (dot < 0) {
			shared.remove(key);
			continue;
		}
		const QString arrayKey = key.left(dot), field = key.mid(dot + 1);
		QJsonArray array = shared.value(arrayKey).toArray();
		for (int i = 0; i < array.size(); ++i) {
			QJsonObject element = array.at(i).toObject();
			element.remove(field);
			array.replace(i, element);
		}
		if (shared.contains(arrayKey)) shared.insert(arrayKey, array);
	}
	return shared;
}

QString GameDebug::stateHash(const QJsonObject &state)
{
	if (state.isEmpty()) return QString();
	return QString::fromLatin1(QCryptographicHash::hash(QJsonDocument(state).toJson(QJsonDocument::Compact),
	                                                    QCryptographicHash::Sha256).toHex().left(16));
}

void GameDebug::clear()
{
	mEntries.clear();
	emit cleared();
}
