/*******************************************************************************
 * core/GameDebug.h                                                            *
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

// What happened on the wire, for the debug window (gui/GameDebugDialog).
//
// Every packet RetroGames sends or receives, every packet it throws away
// (with the reason), tunnel status changes and the decisions of the lobby and
// the tables ("accepted", "late join", "resending accept"...). The last few
// thousand entries are kept in memory. Problems (dropped packets, failed
// sends, tunnel changes) also go to RetroShare's console log.
//
// GUI thread only.

#pragma once

#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>

#include <retroshare/rsgxstunnel.h>

struct GameDebugEntry
{
	enum Kind { In, Out, Drop, Status, Note };
	qint64 msecs = 0;        // since the epoch
	Kind kind = Note;
	QString tunnel;          // short tunnel id
	QString peer;            // name (short id)
	QString table;           // short session id
	QString message;         // packet type
	int bytes = 0;
	QString note;
	bool problem = false;
};

class GameDebug : public QObject
{
	Q_OBJECT
public:
	static GameDebug &instance();

	void packet(GameDebugEntry::Kind kind, const RsGxsTunnelId &tunnel, const RsGxsId &peer,
	            const QString &table, const QString &message, int bytes, const QString &note = QString(),
	            bool problem = false);
	void status(const RsGxsTunnelId &tunnel, RsGxsTunnelService::GxsTunnelStatus status);
	void note(const QString &table, const QString &text, const RsGxsId &peer = RsGxsId(),
	          const RsGxsTunnelId &tunnel = RsGxsTunnelId(), bool problem = false);

	const QVector<GameDebugEntry> &entries() const { return mEntries; }
	void clear();

	static QString shortTunnel(const RsGxsTunnelId &tunnel);
	static QString shortTable(const QString &sessionId);
	static QString peerText(const RsGxsId &peer);
	static QString statusText(RsGxsTunnelService::GxsTunnelStatus status);
	static QString kindText(GameDebugEntry::Kind kind);
	// Packet type for the log; game messages get the type of the game
	// message and its sequence number: "game/state #12", "game/play".
	static QString packetLabel(const QJsonObject &packet);

	// Per-table debug window. sharedState() drops the keys of a game state
	// that differ from seat to seat (own cards, legal moves, deadline, events,
	// seq...) plus the game's privateKeys; stateHash() is the first 16 hex
	// digits of the SHA-256 of what is left. Seats that show the same "seq"
	// must show the same hash, otherwise their tables are out of sync.
	static QJsonObject sharedState(const QJsonObject &state, const QStringList &privateKeys);
	static QString stateHash(const QJsonObject &state);

signals:
	void added(const GameDebugEntry &entry);
	void cleared();

private:
	GameDebug() = default;
	void add(const GameDebugEntry &entry);

	QVector<GameDebugEntry> mEntries;
};
