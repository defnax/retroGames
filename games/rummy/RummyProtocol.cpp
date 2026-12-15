/*******************************************************************************
 * games/rummy/RummyProtocol.cpp                                               *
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

#include "RummyProtocol.h"

#include "core/GameModule.h"
#include "games/common/PlayingCards.h"

#include <QCoreApplication>
#include <QJsonArray>

namespace rummy {

namespace {

QJsonArray toArray(const std::vector<int> &v)
{
	QJsonArray a;
	for (int x : v) a.append(x);
	return a;
}

QVector<int> cardList(const QJsonValue &value)
{
	QVector<int> out;
	const QJsonArray a = value.toArray();
	for (int i = 0; i < a.size() && i < kDeckSize; ++i) {
		const int c = a.at(i).toInt(-1);
		if (validCard(c)) out.push_back(c);
	}
	return out;
}
}

bool TableView::fits(int card, int meld) const
{
	if (meld < 0 || meld >= melds.size()) return false;
	std::vector<int> c(melds[meld].cards.begin(), melds[meld].cards.end());
	c.push_back(card);
	Meld out;
	return makeMeld(c, &out) && out.run == melds[meld].run;
}

QJsonObject action(const char *type)
{
	QJsonObject o;
	o.insert(QStringLiteral("type"), QLatin1String(type));
	return o;
}

QJsonObject buildView(const Engine &e, int seat, const QVector<GameSeat> &seats,
                      const std::vector<Event> &events, quint32 seq, int deadlineMs)
{
	QJsonObject o;
	o.insert(QStringLiteral("type"), QStringLiteral("state"));
	o.insert(QStringLiteral("seq"), qint64(seq));
	o.insert(QStringLiteral("phase"), int(e.phase()));
	o.insert(QStringLiteral("round"), e.round());
	o.insert(QStringLiteral("me"), seat);
	o.insert(QStringLiteral("turn"), e.turn());
	o.insert(QStringLiteral("dealer"), e.dealer());
	o.insert(QStringLiteral("hand"), toArray(e.hand(seat)));
	o.insert(QStringLiteral("stock"), e.stockSize());
	o.insert(QStringLiteral("top"), e.discardTop());
	o.insert(QStringLiteral("discards"), e.discardSize());
	o.insert(QStringLiteral("taken"), e.turn() == seat ? e.drawnFromDiscard() : -1);
	QJsonArray melds;
	for (const Meld &m : e.melds()) {
		QJsonObject mo;
		mo.insert(QStringLiteral("c"), toArray(m.cards));
		mo.insert(QStringLiteral("o"), m.owner);
		mo.insert(QStringLiteral("r"), m.run);
		melds.append(mo);
	}
	o.insert(QStringLiteral("melds"), melds);
	QJsonArray players;
	for (int s = 0; s < e.players(); ++s) {
		const GameSeat info = s < seats.size() ? seats.at(s) : GameSeat();
		QJsonObject p;
		p.insert(QStringLiteral("n"), info.name);
		if (info.kind != GameSeat::Bot) p.insert(QStringLiteral("id"), info.gxsId);
		p.insert(QStringLiteral("bot"), info.kind == GameSeat::Bot);
		p.insert(QStringLiteral("on"), info.connected);
		p.insert(QStringLiteral("c"), int(e.hand(s).size()));
		p.insert(QStringLiteral("s"), e.score(s));
		p.insert(QStringLiteral("last"), e.lastRoundPoints(s));
		players.append(p);
	}
	o.insert(QStringLiteral("players"), players);
	o.insert(QStringLiteral("rw"), e.roundWinner());
	o.insert(QStringLiteral("rummy"), e.rummyBonus());
	o.insert(QStringLiteral("winner"), e.winner());
	o.insert(QStringLiteral("dl"), deadlineMs);
	QJsonArray ev;
	for (const Event &x : events) ev.append(QJsonArray{ int(x.type), x.seat, x.card, x.value });
	o.insert(QStringLiteral("ev"), ev);
	return o;
}

TableView parseView(const QJsonObject &o)
{
	TableView v;
	if (o.value(QStringLiteral("type")).toString() != QLatin1String("state")) return v;
	v.seq = quint32(o.value(QStringLiteral("seq")).toDouble());
	v.phase = qBound(0, o.value(QStringLiteral("phase")).toInt(), int(Engine::GameOver));
	v.round = o.value(QStringLiteral("round")).toInt();
	v.me = o.value(QStringLiteral("me")).toInt(-1);
	v.turn = o.value(QStringLiteral("turn")).toInt();
	v.dealer = o.value(QStringLiteral("dealer")).toInt();
	v.hand = cardList(o.value(QStringLiteral("hand")));
	v.stock = qMax(0, o.value(QStringLiteral("stock")).toInt());
	v.top = o.value(QStringLiteral("top")).toInt(-1);
	if (!validCard(v.top)) v.top = -1;
	v.discards = qMax(0, o.value(QStringLiteral("discards")).toInt());
	v.taken = o.value(QStringLiteral("taken")).toInt(-1);
	const QJsonArray melds = o.value(QStringLiteral("melds")).toArray();
	for (int i = 0; i < melds.size() && i < 30; ++i) {
		const QJsonObject mo = melds.at(i).toObject();
		MeldView m;
		m.cards = cardList(mo.value(QStringLiteral("c")));
		m.owner = mo.value(QStringLiteral("o")).toInt(-1);
		m.run = mo.value(QStringLiteral("r")).toBool();
		v.melds.push_back(m);
	}
	const QJsonArray players = o.value(QStringLiteral("players")).toArray();
	for (int i = 0; i < players.size() && i < kMaxPlayers; ++i) {
		const QJsonObject p = players.at(i).toObject();
		PlayerView pv;
		pv.name = p.value(QStringLiteral("n")).toString().left(64);
		pv.bot = p.value(QStringLiteral("bot")).toBool();
		pv.gxsId = pv.bot ? QString() : p.value(QStringLiteral("id")).toString().left(64);
		pv.connected = p.value(QStringLiteral("on")).toBool(true);
		pv.cards = qBound(0, p.value(QStringLiteral("c")).toInt(), kDeckSize);
		pv.score = p.value(QStringLiteral("s")).toInt();
		pv.lastRound = p.value(QStringLiteral("last")).toInt();
		v.players.push_back(pv);
	}
	v.roundWinner = o.value(QStringLiteral("rw")).toInt(-1);
	v.rummy = o.value(QStringLiteral("rummy")).toBool();
	v.winner = o.value(QStringLiteral("winner")).toInt(-1);
	v.deadlineMs = qMax(0, o.value(QStringLiteral("dl")).toInt());
	const QJsonArray ev = o.value(QStringLiteral("ev")).toArray();
	for (int i = 0; i < ev.size() && i < 64; ++i) {
		const QJsonArray a = ev.at(i).toArray();
		if (a.size() < 4) continue;
		v.events.push_back(Event{ static_cast<Event::Type>(qBound(0, a.at(0).toInt(), int(Event::GameWon))),
		                          a.at(1).toInt(), a.at(2).toInt(), a.at(3).toInt() });
	}
	v.valid = v.players.size() >= kMinPlayers && v.me >= 0 && v.me < v.players.size()
	          && v.turn >= 0 && v.turn < v.players.size();
	return v;
}

QString eventText(const Event &e, const TableView &v)
{
	auto name = [&v](int seat) {
		if (seat == v.me) return QCoreApplication::translate("Rummy", "You");
		return seat >= 0 && seat < v.players.size() ? v.players.at(seat).name : QStringLiteral("?");
	};
	switch (e.type) {
	case Event::RoundStarted: return QCoreApplication::translate("Rummy", "Round %1 – %2 starts.").arg(e.value).arg(name(e.seat));
	case Event::DrewStock: return QCoreApplication::translate("Rummy", "%1 drew from the deck.").arg(name(e.seat));
	case Event::DrewDiscard: return QCoreApplication::translate("Rummy", "%1 took %2 from the discard pile.").arg(name(e.seat), playingcards::cardName(e.card));
	case Event::Melded: return QCoreApplication::translate("Rummy", "%1 put down a meld.").arg(name(e.seat));
	case Event::LaidOff: return QCoreApplication::translate("Rummy", "%1 laid off %2.").arg(name(e.seat), playingcards::cardName(e.card));
	case Event::Discarded: return QCoreApplication::translate("Rummy", "%1 discarded %2.").arg(name(e.seat), playingcards::cardName(e.card));
	case Event::Reshuffled: return QCoreApplication::translate("Rummy", "The discard pile was shuffled into the deck.");
	case Event::WentOut:
		return e.card ? QCoreApplication::translate("Rummy", "Rummy! %1 went out in one turn: +%2.").arg(name(e.seat)).arg(e.value)
		              : QCoreApplication::translate("Rummy", "%1 went out: +%2.").arg(name(e.seat)).arg(e.value);
	case Event::Blocked: return QCoreApplication::translate("Rummy", "The deck ran out – nobody wins this round.");
	case Event::GameWon: return QCoreApplication::translate("Rummy", "%1 won the game with %2 points!").arg(name(e.seat)).arg(e.value);
	}
	return QString();
}

} // namespace rummy
