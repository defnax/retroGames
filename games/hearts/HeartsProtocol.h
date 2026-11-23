/*******************************************************************************
 * games/hearts/HeartsProtocol.h                                               *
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

// Hearts messages (the "d" object of RetroGames "game" packets).
//
// Host -> seat after every change (each seat only gets its own cards):
//   { "type":"state", "seq", "phase", "handNo", "me", "turn", "leader",
//     "pass", "passed":[4 bools], "hand":[ids], "play":[ids], "recv":[ids],
//     "trick":[[seat,card]...], "tw", "broken", "trickNo", "dl", "winner",
//     "players":[{"n","id","bot","on","c","hp","s","last"}],
//     "ev":[[type,seat,card,value]] }
//
// Seat -> host:
//   { "type":"pass", "cards":[3 ids] }  { "type":"play", "card" }
//   { "type":"sync" }  { "type":"next" } (host's own seat: next hand / new game)

#pragma once

#include <QJsonObject>
#include <QPair>
#include <QString>
#include <QVector>

#include "HeartsEngine.h"

struct GameSeat;

namespace hearts {

struct PlayerView
{
	QString name;
	QString gxsId;     // empty for bots
	bool bot = false;
	bool connected = true;
	int cards = 0;
	int handPoints = 0;   // taken this hand
	int score = 0;
	int lastHand = 0;     // added by the last scored hand
};

struct TableView
{
	bool valid = false;
	quint32 seq = 0;
	int phase = Engine::Idle;
	int handNo = 0;
	int me = 0;
	int turn = 0;
	int leader = 0;
	int passDir = NoPass;
	bool passed[kPlayers] = {false, false, false, false};
	QVector<int> hand;
	QVector<int> playable;
	QVector<int> received;
	QVector<QPair<int, int>> trick;   // (seat, card)
	int trickWinner = -1;
	bool heartsBroken = false;
	int trickNo = 0;
	int deadlineMs = 0;
	int winner = -1;
	QVector<PlayerView> players;
	QVector<Event> events;

	bool myTurn() const { return phase == Engine::Playing && turn == me; }
	bool mustPass() const { return phase == Engine::Passing && !passed[me]; }
};

QJsonObject buildView(const Engine &engine, int seat, const QVector<GameSeat> &seats,
                      const std::vector<Event> &events, quint32 seq, int deadlineMs);
TableView parseView(const QJsonObject &object);
QJsonObject action(const char *type);

QString suitName(int suit);
QString cardName(int card);
QString passText(int direction);          // "Pass 3 cards to the left", ...
QString eventText(const Event &event, const TableView &view);

} // namespace hearts
