/*******************************************************************************
 * games/tilerummy/TileProtocol.h                                              *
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

// Tile Rummy messages (the "d" object of RetroGames "game" packets).
//
// Host -> seat after every change; each seat only gets its own rack:
//   { "type":"state", "seq", "phase", "round", "turn", "tid", "me",
//     "cells":[cell,tile, cell,tile, ...], "rack":[tiles], "pool",
//     "players":[{"n","id","bot","on","tiles","melded","score","rscore"}],
//     "winner", "blocked", "last":[tiles], "dl", "err",
//     "ev":[[type,seat,value,tile]] }
//   { "type":"draft", "tid", "cells":[...] }   the table while the player to
//                                             move rearranges it
// Seat -> host:
//   { "type":"play", "tid", "cells":[...] }   end of turn with this table
//   { "type":"draw", "tid" }                  draw a tile (or pass)
//   { "type":"draft", "tid", "cells":[...] }  shown to the others, not checked
//   { "type":"sync" }  { "type":"next" }      (host: next round)
// "tid" is the turn id: stale messages of an earlier turn are ignored.

#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QVector>

#include "TileEngine.h"

struct GameSeat;

namespace tilerummy {

struct PlayerView
{
	QString name;
	QString gxsId;
	bool bot = false;
	bool connected = true;
	int tiles = 0;
	bool melded = false;
	int score = 0;
	int roundScore = 0;
};

struct TableView
{
	bool valid = false;
	quint32 seq = 0;
	int phase = Engine::Idle;
	int round = 0;
	int turn = 0;
	int turnId = 0;
	int me = 0;
	QVector<int> cells;        // kCells entries, -1 = empty
	QVector<int> rack;
	int pool = 0;
	QVector<PlayerView> players;
	int winner = -1;
	bool blocked = false;
	QVector<int> lastPlaced;
	int deadlineMs = 0;
	int error = Engine::Ok;    // why the last move of this seat was refused
	QVector<Event> events;

	bool playing() const { return phase == Engine::Playing; }
	bool myTurn() const { return playing() && turn == me; }
	bool melded() const { return me >= 0 && me < players.size() && players.at(me).melded; }
};

QJsonObject buildView(const Engine &engine, int seat, const QVector<GameSeat> &seats,
                      const std::vector<Event> &events, quint32 seq, int deadlineMs, int error);
TableView parseView(const QJsonObject &object);

QJsonArray cellsToJson(const std::vector<int> &cells);
// Empty when malformed (wrong cells, unknown or repeated tiles).
std::vector<int> cellsFromJson(const QJsonValue &value);

QJsonObject action(const char *type, int turnId = -1);
QJsonObject cellsAction(const char *type, int turnId, const std::vector<int> &cells);

QString moveError(int result);
QString eventText(const Event &event, const TableView &view);

} // namespace tilerummy
