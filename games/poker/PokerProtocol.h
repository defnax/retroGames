/*******************************************************************************
 * games/poker/PokerProtocol.h                                                 *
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

// Poker messages (the "d" object of RetroGames "game" packets).
//
// Host -> seat after every change. Each seat only gets its own hole cards;
// the cards of the others only once they are shown at the showdown:
//   { "type":"state", "seq", "phase", "hand", "sb", "bb", "lvl", "me", "turn",
//     "dealer", "sbs", "bbs", "board":[ids], "pot", "cur", "min", "hole":[ids],
//     "players":[{"n","id","bot","on","chips","bet","f","in","out","pl",
//                 "la","lam","cards":[ids],"hv","won"}],
//     "winner", "dl", "ev":[[type,seat,value,value2,card]] }
//
// Seat -> host:
//   { "type":"act", "a":"fold"|"check"|"call"|"raise"|"allin", "amount" }
//   { "type":"sync" }  { "type":"next" } (host's own seat: new game)

#pragma once

#include <QJsonObject>
#include <QString>
#include <QVector>

#include "PokerEngine.h"

struct GameSeat;

namespace poker {

struct PlayerView
{
	QString name;
	QString gxsId;
	bool bot = false;
	bool connected = true;
	int chips = 0;
	int bet = 0;
	bool folded = false;
	bool inHand = false;
	bool out = false;
	int place = 0;
	int lastAction = -1;    // Event::Type
	int lastAmount = 0;
	QVector<int> cards;     // shown cards (own cards are in TableView::hole)
	int handValue = -1;     // when shown
	int won = 0;            // chips won in the hand just finished
};

struct TableView
{
	bool valid = false;
	quint32 seq = 0;
	int phase = Engine::Idle;
	int hand = 0;
	int smallBlind = 0;
	int bigBlind = 0;
	int handsToLevel = 0;
	int me = 0;
	int turn = -1;
	int dealer = 0;
	int sbSeat = -1;
	int bbSeat = -1;
	QVector<int> board;
	int pot = 0;
	int currentBet = 0;
	int minRaise = 0;
	QVector<int> hole;
	QVector<PlayerView> players;
	int winner = -1;
	int deadlineMs = 0;
	QVector<Event> events;

	bool betting() const { return phase >= Engine::Preflop && phase <= Engine::River; }
	bool myTurn() const { return betting() && turn == me; }
	int toCall() const;
	int maxRaise() const;      // own bet + stack
	bool canRaise() const { return myTurn() && maxRaise() > currentBet; }
	int myHandValue() const;   // with the board, -1 before the flop
};

QJsonObject buildView(const Engine &engine, int seat, const QVector<GameSeat> &seats,
                      const std::vector<Event> &events, quint32 seq, int deadlineMs);
TableView parseView(const QJsonObject &object);
QJsonObject action(const char *type);
QJsonObject betAction(const char *what, int amount = 0);

QString chipText(int chips);       // "12,500"
QString handText(int handValue);   // translated hand name
QString actionText(int lastAction, int amount);
QString eventText(const Event &event, const TableView &view);

} // namespace poker
