/*******************************************************************************
 * games/onecard/OneCardProtocol.h                                             *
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

// One Card messages (the "d" object of RetroGames "game" packets).
//
// Host -> seat, after every change:
//   { "type":"state", "seq", "phase", "round", "me", "turn", "dir", "top",
//     "col", "draw", "hand":[ids], "play":[ids], "drawn", "canDraw",
//     "canPass", "canOne", "vul", "dl", "rw", "rp", "target",
//     "players":[{"n","c","one","s","bot","on"}], "ev":[[type,seat,card,count,color]] }
//   Every seat only receives its own hand.
//
// Seat -> host:
//   { "type":"play", "card", "col" }  { "type":"draw" }  { "type":"pass" }
//   { "type":"one" }  { "type":"catch", "seat" }  { "type":"sync" }
//   { "type":"next" } (host's own seat only: next round / new match)

#pragma once

#include <QJsonObject>
#include <QString>
#include <QVector>

#include "OneCardEngine.h"

struct GameSeat;

namespace onecard {

struct PlayerView
{
	QString name;
	int cards = 0;
	bool calledOne = false;
	int score = 0;
	bool bot = false;
	bool connected = true;
	QString gxsId;   // empty for bots
};

struct TableView
{
	bool valid = false;
	quint32 seq = 0;
	int phase = Engine::Idle;
	int round = 0;
	int me = 0;
	int turn = 0;
	int direction = 1;
	int top = -1;
	int color = NoColor;
	int drawPile = 0;
	QVector<int> hand;
	QVector<int> playable;
	int drawnCard = -1;
	bool canDraw = false;
	bool canPass = false;
	bool canCallOne = false;
	int vulnerable = -1;
	int deadlineMs = 0;   // time left for the player on turn (or until the next round)
	int roundWinner = -1;
	int roundPoints = 0;
	int target = kTargetScore;
	QVector<PlayerView> players;
	QVector<Event> events; // new since the previous state

	bool myTurn() const { return phase == Engine::Playing && turn == me; }
};

QJsonObject buildView(const Engine &engine, int seat, const QVector<GameSeat> &seats,
                      const std::vector<Event> &events, quint32 seq, int deadlineMs);
TableView parseView(const QJsonObject &object);

QJsonObject action(const char *type);

QString colorName(int color);
QString cardName(int cardId);
// Human readable line for the log, or empty for events not worth showing.
QString eventText(const Event &event, const TableView &view);

} // namespace onecard
