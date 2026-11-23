/*******************************************************************************
 * games/rummy/RummyProtocol.h                                                 *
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

// Rummy messages (the "d" object of RetroGames "game" packets).
//
// Host -> seat after every change (each seat only gets its own hand):
//   { "type":"state", "seq", "phase", "round", "me", "turn", "dealer",
//     "hand":[ids], "stock", "top", "discards", "taken",
//     "melds":[{"c":[ids],"o":owner,"r":run}],
//     "players":[{"n","id","bot","on","c","s","last"}],
//     "rw", "rummy", "winner", "dl", "ev":[[type,seat,card,value]] }
//
// Seat -> host:
//   { "type":"draw", "from":"stock"|"discard" }  { "type":"meld", "cards":[ids] }
//   { "type":"layoff", "card", "meld" }  { "type":"discard", "card" }
//   { "type":"sync" }  { "type":"next" } (host's own seat: next round / new game)

#pragma once

#include <QJsonObject>
#include <QString>
#include <QVector>

#include "RummyEngine.h"

struct GameSeat;

namespace rummy {

struct PlayerView
{
	QString name;
	QString gxsId;
	bool bot = false;
	bool connected = true;
	int cards = 0;
	int score = 0;
	int lastRound = 0;
};

struct MeldView
{
	QVector<int> cards;
	int owner = -1;
	bool run = false;
};

struct TableView
{
	bool valid = false;
	quint32 seq = 0;
	int phase = Engine::Idle;
	int round = 0;
	int me = 0;
	int turn = 0;
	int dealer = 0;
	QVector<int> hand;
	int stock = 0;
	int top = -1;
	int discards = 0;
	int taken = -1;           // card taken from the discard pile this turn (cannot be discarded)
	QVector<MeldView> melds;
	QVector<PlayerView> players;
	int roundWinner = -1;
	bool rummy = false;
	int winner = -1;
	int deadlineMs = 0;
	QVector<Event> events;

	bool myTurn() const { return turn == me && (phase == Engine::Drawing || phase == Engine::Playing); }
	bool mustDraw() const { return phase == Engine::Drawing && turn == me; }
	bool canPlay() const { return phase == Engine::Playing && turn == me; }
	// Client-side checks (the host checks again).
	bool fits(int card, int meld) const;
};

QJsonObject buildView(const Engine &engine, int seat, const QVector<GameSeat> &seats,
                      const std::vector<Event> &events, quint32 seq, int deadlineMs);
TableView parseView(const QJsonObject &object);
QJsonObject action(const char *type);

QString eventText(const Event &event, const TableView &view);

} // namespace rummy
