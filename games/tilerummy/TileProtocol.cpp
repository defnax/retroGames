/*******************************************************************************
 * games/tilerummy/TileProtocol.cpp                                            *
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

#include "TileProtocol.h"

#include "core/GameModule.h"

#include <QCoreApplication>

namespace tilerummy {

namespace {

QJsonArray tileArray(const std::vector<int> &tiles)
{
	QJsonArray a;
	for (int t : tiles) a.append(t);
	return a;
}

QVector<int> tileList(const QJsonValue &value)
{
	QVector<int> out;
	bool seen[kTiles] = {};
	const QJsonArray a = value.toArray();
	for (int i = 0; i < a.size() && out.size() < kTiles; ++i) {
		const int t = a.at(i).toInt(-1);
		if (validTile(t) && !seen[t]) { seen[t] = true; out.push_back(t); }
	}
	return out;
}
}

QJsonArray cellsToJson(const std::vector<int> &cells)
{
	QJsonArray a;
	for (int c = 0; c < int(cells.size()); ++c)
		if (cells[c] >= 0) { a.append(c); a.append(cells[c]); }
	return a;
}

std::vector<int> cellsFromJson(const QJsonValue &value)
{
	std::vector<int> cells(kCells, -1);
	bool seen[kTiles] = {};
	const QJsonArray a = value.toArray();
	if (a.size() % 2 || a.size() > 2 * kTiles) return {};
	for (int i = 0; i + 1 < a.size(); i += 2) {
		const int c = a.at(i).toInt(-1), t = a.at(i + 1).toInt(-1);
		if (c < 0 || c >= kCells || !validTile(t) || seen[t] || cells[c] >= 0) return {};
		seen[t] = true;
		cells[c] = t;
	}
	return cells;
}

QJsonObject action(const char *type, int turnId)
{
	QJsonObject o;
	o.insert(QStringLiteral("type"), QLatin1String(type));
	if (turnId >= 0) o.insert(QStringLiteral("tid"), turnId);
	return o;
}

QJsonObject cellsAction(const char *type, int turnId, const std::vector<int> &cells)
{
	QJsonObject o = action(type, turnId);
	o.insert(QStringLiteral("cells"), cellsToJson(cells));
	return o;
}

QJsonObject buildView(const Engine &e, int seat, const QVector<GameSeat> &seats,
                      const std::vector<Event> &events, quint32 seq, int deadlineMs, int error)
{
	QJsonObject o;
	o.insert(QStringLiteral("type"), QStringLiteral("state"));
	o.insert(QStringLiteral("seq"), qint64(seq));
	o.insert(QStringLiteral("phase"), int(e.phase()));
	o.insert(QStringLiteral("round"), e.round());
	o.insert(QStringLiteral("turn"), e.turn());
	o.insert(QStringLiteral("tid"), e.turnId());
	o.insert(QStringLiteral("me"), seat);
	o.insert(QStringLiteral("cells"), cellsToJson(e.cells()));
	o.insert(QStringLiteral("rack"), tileArray(e.rack(seat)));
	o.insert(QStringLiteral("pool"), e.poolSize());
	QJsonArray players;
	for (int s = 0; s < e.players(); ++s) {
		const GameSeat info = s < seats.size() ? seats.at(s) : GameSeat();
		QJsonObject p;
		p.insert(QStringLiteral("n"), info.name);
		if (info.kind != GameSeat::Bot) p.insert(QStringLiteral("id"), info.gxsId);
		p.insert(QStringLiteral("bot"), info.kind == GameSeat::Bot);
		p.insert(QStringLiteral("on"), info.connected);
		p.insert(QStringLiteral("tiles"), int(e.rack(s).size()));
		p.insert(QStringLiteral("melded"), e.melded(s));
		p.insert(QStringLiteral("score"), e.score(s));
		p.insert(QStringLiteral("rscore"), e.roundScore(s));
		players.append(p);
	}
	o.insert(QStringLiteral("players"), players);
	o.insert(QStringLiteral("winner"), e.winner());
	o.insert(QStringLiteral("blocked"), e.blocked());
	o.insert(QStringLiteral("last"), tileArray(e.lastPlaced()));
	o.insert(QStringLiteral("dl"), deadlineMs);
	if (error != Engine::Ok) o.insert(QStringLiteral("err"), error);
	QJsonArray ev;
	for (const Event &x : events) {
		// The drawn tile is only shown to the player who drew it.
		const int tile = x.type == Event::Drew && x.seat != seat ? -1 : x.tile;
		ev.append(QJsonArray{ int(x.type), x.seat, x.value, tile });
	}
	o.insert(QStringLiteral("ev"), ev);
	return o;
}

TableView parseView(const QJsonObject &o)
{
	TableView v;
	if (o.value(QStringLiteral("type")).toString() != QLatin1String("state")) return v;
	v.seq = quint32(o.value(QStringLiteral("seq")).toDouble());
	v.phase = qBound(0, o.value(QStringLiteral("phase")).toInt(), int(Engine::RoundOver));
	v.round = o.value(QStringLiteral("round")).toInt();
	v.turn = o.value(QStringLiteral("turn")).toInt(-1);
	v.turnId = o.value(QStringLiteral("tid")).toInt();
	v.me = o.value(QStringLiteral("me")).toInt(-1);
	const std::vector<int> cells = cellsFromJson(o.value(QStringLiteral("cells")));
	for (int c : cells) v.cells.push_back(c);   // no range constructor in older Qt 5
	v.rack = tileList(o.value(QStringLiteral("rack")));
	v.pool = qMax(0, o.value(QStringLiteral("pool")).toInt());
	const QJsonArray players = o.value(QStringLiteral("players")).toArray();
	for (int i = 0; i < players.size() && i < kMaxPlayers; ++i) {
		const QJsonObject p = players.at(i).toObject();
		PlayerView pv;
		pv.name = p.value(QStringLiteral("n")).toString().left(64);
		pv.bot = p.value(QStringLiteral("bot")).toBool();
		pv.gxsId = pv.bot ? QString() : p.value(QStringLiteral("id")).toString().left(64);
		pv.connected = p.value(QStringLiteral("on")).toBool(true);
		pv.tiles = qMax(0, p.value(QStringLiteral("tiles")).toInt());
		pv.melded = p.value(QStringLiteral("melded")).toBool();
		pv.score = p.value(QStringLiteral("score")).toInt();
		pv.roundScore = p.value(QStringLiteral("rscore")).toInt();
		v.players.push_back(pv);
	}
	v.winner = o.value(QStringLiteral("winner")).toInt(-1);
	v.blocked = o.value(QStringLiteral("blocked")).toBool();
	v.lastPlaced = tileList(o.value(QStringLiteral("last")));
	v.deadlineMs = qMax(0, o.value(QStringLiteral("dl")).toInt());
	v.error = o.value(QStringLiteral("err")).toInt(Engine::Ok);
	const QJsonArray ev = o.value(QStringLiteral("ev")).toArray();
	for (int i = 0; i < ev.size() && i < 128; ++i) {
		const QJsonArray a = ev.at(i).toArray();
		if (a.size() < 4) continue;
		v.events.push_back({ static_cast<Event::Type>(qBound(0, a.at(0).toInt(), int(Event::Blocked))),
		                     a.at(1).toInt(), a.at(2).toInt(), a.at(3).toInt(-1) });
	}
	v.valid = v.players.size() >= kMinPlayers && v.me >= 0 && v.me < v.players.size()
	          && v.turn >= 0 && v.turn < v.players.size() && int(cells.size()) == kCells;
	return v;
}

QString moveError(int result)
{
	switch (result) {
	case NotYourTurn: return QCoreApplication::translate("TileRummy", "It is not your turn.");
	case BadTiles: return QCoreApplication::translate("TileRummy", "Tiles of the table cannot go back to your rack.");
	case NothingPlayed: return QCoreApplication::translate("TileRummy", "Play at least one tile of your rack, or draw.");
	case InvalidSets: return QCoreApplication::translate("TileRummy", "Every set on the table must be a valid group or run.");
	case InitialTooLow: return QCoreApplication::translate("TileRummy", "Your first play must be worth at least %1 points.").arg(kInitialMeld);
	case InitialTouchesTable:
		return QCoreApplication::translate("TileRummy", "Before your first play of %1 points you may only use your own tiles.").arg(kInitialMeld);
	}
	return QString();
}

QString eventText(const Event &e, const TableView &v)
{
	auto name = [&v](int seat) {
		if (seat == v.me) return QCoreApplication::translate("TileRummy", "You");
		return seat >= 0 && seat < v.players.size() ? v.players.at(seat).name : QStringLiteral("?");
	};
	switch (e.type) {
	case Event::RoundStarted:
		return e.seat == v.me ? QCoreApplication::translate("TileRummy", "— Round %1 — You start.").arg(e.value)
		                      : QCoreApplication::translate("TileRummy", "— Round %1 — %2 starts.").arg(e.value).arg(name(e.seat));
	case Event::InitialMeld: return QCoreApplication::translate("TileRummy", "%1 came out with %2 points.").arg(name(e.seat)).arg(e.value);
	case Event::Played: return QCoreApplication::translate("TileRummy", "%1 played %n tile(s).", "", e.value).arg(name(e.seat));
	case Event::Drew: return e.seat == v.me ? QString() : QCoreApplication::translate("TileRummy", "%1 drew a tile.").arg(name(e.seat));
	case Event::Penalty: return QCoreApplication::translate("TileRummy", "%1 ran out of time: %n penalty tile(s).", "", e.value).arg(name(e.seat));
	case Event::Passed: return QCoreApplication::translate("TileRummy", "%1 passes (the pool is empty).").arg(name(e.seat));
	case Event::RoundWon: return QCoreApplication::translate("TileRummy", "%1 won the round: +%2.").arg(name(e.seat)).arg(e.value);
	case Event::Blocked: return QCoreApplication::translate("TileRummy", "Nobody can play any more – %1 has the lowest rack: +%2.").arg(name(e.seat)).arg(e.value);
	}
	return QString();
}

} // namespace tilerummy
