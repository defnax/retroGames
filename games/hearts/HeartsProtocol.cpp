/*******************************************************************************
 * games/hearts/HeartsProtocol.cpp                                             *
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

#include "HeartsProtocol.h"

#include "core/GameModule.h"

#include <QCoreApplication>
#include <QJsonArray>

namespace hearts {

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
	o.insert(QStringLiteral("handNo"), e.handNumber());
	o.insert(QStringLiteral("me"), seat);
	o.insert(QStringLiteral("turn"), e.turn());
	o.insert(QStringLiteral("leader"), e.leader());
	o.insert(QStringLiteral("pass"), int(e.passDirection()));
	QJsonArray passed;
	for (int s = 0; s < kPlayers; ++s) passed.append(e.hasPassed(s));
	o.insert(QStringLiteral("passed"), passed);
	o.insert(QStringLiteral("hand"), toArray(e.hand(seat)));
	o.insert(QStringLiteral("play"), toArray(e.playableCards(seat)));
	// The cards received are highlighted until the first trick is over.
	if (e.trickNumber() == 0) o.insert(QStringLiteral("recv"), toArray(e.received(seat)));
	QJsonArray trick;
	for (const auto &sc : e.trick()) trick.append(QJsonArray{ sc.first, sc.second });
	o.insert(QStringLiteral("trick"), trick);
	o.insert(QStringLiteral("tw"), e.trickWinner());
	o.insert(QStringLiteral("broken"), e.heartsBroken());
	o.insert(QStringLiteral("trickNo"), e.trickNumber());
	o.insert(QStringLiteral("dl"), deadlineMs);
	o.insert(QStringLiteral("winner"), e.winner());

	QJsonArray players;
	for (int s = 0; s < kPlayers; ++s) {
		const GameSeat info = s < seats.size() ? seats.at(s) : GameSeat();
		QJsonObject p;
		p.insert(QStringLiteral("n"), info.name);
		if (info.kind != GameSeat::Bot) p.insert(QStringLiteral("id"), info.gxsId);
		p.insert(QStringLiteral("bot"), info.kind == GameSeat::Bot);
		p.insert(QStringLiteral("on"), info.connected);
		p.insert(QStringLiteral("c"), int(e.hand(s).size()));
		p.insert(QStringLiteral("hp"), e.handPoints(s));
		p.insert(QStringLiteral("s"), e.score(s));
		p.insert(QStringLiteral("last"), e.lastHandPoints(s));
		players.append(p);
	}
	o.insert(QStringLiteral("players"), players);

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
	v.handNo = o.value(QStringLiteral("handNo")).toInt();
	v.me = o.value(QStringLiteral("me")).toInt(-1);
	v.turn = o.value(QStringLiteral("turn")).toInt();
	v.leader = o.value(QStringLiteral("leader")).toInt();
	v.passDir = qBound(0, o.value(QStringLiteral("pass")).toInt(), int(NoPass));
	const QJsonArray passed = o.value(QStringLiteral("passed")).toArray();
	for (int s = 0; s < kPlayers && s < passed.size(); ++s) v.passed[s] = passed.at(s).toBool();
	v.hand = cardList(o.value(QStringLiteral("hand")));
	v.playable = cardList(o.value(QStringLiteral("play")));
	v.received = cardList(o.value(QStringLiteral("recv")));
	const QJsonArray trick = o.value(QStringLiteral("trick")).toArray();
	for (int i = 0; i < trick.size() && i < kPlayers; ++i) {
		const QJsonArray sc = trick.at(i).toArray();
		const int seat = sc.at(0).toInt(-1), card = sc.at(1).toInt(-1);
		if (seat >= 0 && seat < kPlayers && validCard(card)) v.trick.push_back(qMakePair(seat, card));
	}
	v.trickWinner = o.value(QStringLiteral("tw")).toInt(-1);
	v.heartsBroken = o.value(QStringLiteral("broken")).toBool();
	v.trickNo = o.value(QStringLiteral("trickNo")).toInt();
	v.deadlineMs = qMax(0, o.value(QStringLiteral("dl")).toInt());
	v.winner = o.value(QStringLiteral("winner")).toInt(-1);

	const QJsonArray players = o.value(QStringLiteral("players")).toArray();
	for (int i = 0; i < players.size() && i < kPlayers; ++i) {
		const QJsonObject p = players.at(i).toObject();
		PlayerView pv;
		pv.name = p.value(QStringLiteral("n")).toString().left(64);
		pv.bot = p.value(QStringLiteral("bot")).toBool();
		pv.gxsId = pv.bot ? QString() : p.value(QStringLiteral("id")).toString().left(64);
		pv.connected = p.value(QStringLiteral("on")).toBool(true);
		pv.cards = qBound(0, p.value(QStringLiteral("c")).toInt(), kHandSize);
		pv.handPoints = p.value(QStringLiteral("hp")).toInt();
		pv.score = p.value(QStringLiteral("s")).toInt();
		pv.lastHand = p.value(QStringLiteral("last")).toInt();
		v.players.push_back(pv);
	}
	const QJsonArray ev = o.value(QStringLiteral("ev")).toArray();
	for (int i = 0; i < ev.size() && i < 64; ++i) {
		const QJsonArray a = ev.at(i).toArray();
		if (a.size() < 4) continue;
		v.events.push_back(Event{ static_cast<Event::Type>(qBound(0, a.at(0).toInt(), int(Event::GameWon))),
		                          a.at(1).toInt(), a.at(2).toInt(), a.at(3).toInt() });
	}
	v.valid = v.players.size() == kPlayers && v.me >= 0 && v.me < kPlayers && v.turn >= 0 && v.turn < kPlayers;
	return v;
}

QString suitName(int suit)
{
	switch (suit) {
	case Clubs: return QCoreApplication::translate("Hearts", "clubs");
	case Diamonds: return QCoreApplication::translate("Hearts", "diamonds");
	case Spades: return QCoreApplication::translate("Hearts", "spades");
	case Hearts: return QCoreApplication::translate("Hearts", "hearts");
	}
	return QString();
}

QString cardName(int card)
{
	static const char *const ranks[13] = { "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K", "A" };
	static const char *const suits[4] = { "♣", "♦", "♠", "♥" };
	if (!validCard(card)) return QString();
	return QString::fromUtf8(ranks[rankOf(card)]) + QString::fromUtf8(suits[suitOf(card)]);
}

QString passText(int direction)
{
	switch (direction) {
	case PassLeft: return QCoreApplication::translate("Hearts", "Pass 3 cards to the left");
	case PassRight: return QCoreApplication::translate("Hearts", "Pass 3 cards to the right");
	case PassAcross: return QCoreApplication::translate("Hearts", "Pass 3 cards across");
	}
	return QCoreApplication::translate("Hearts", "No passing this hand");
}

QString eventText(const Event &e, const TableView &v)
{
	auto name = [&v](int seat) {
		if (seat == v.me) return QCoreApplication::translate("Hearts", "You");
		return seat >= 0 && seat < v.players.size() ? v.players.at(seat).name : QStringLiteral("?");
	};
	switch (e.type) {
	case Event::HandStarted:
		return QCoreApplication::translate("Hearts", "Hand %1 – %2.").arg(e.value + 1).arg(passText(e.card).toLower());
	case Event::PassesExchanged:
		return QCoreApplication::translate("Hearts", "Cards passed.");
	case Event::Played:
		return QString();
	case Event::HeartsBroken:
		return QCoreApplication::translate("Hearts", "Hearts are broken!");
	case Event::TrickWon:
		return e.value > 0 ? QCoreApplication::translate("Hearts", "%1 took the trick (+%2).").arg(name(e.seat)).arg(e.value)
		                   : QCoreApplication::translate("Hearts", "%1 took the trick.").arg(name(e.seat));
	case Event::MoonShot:
		return QCoreApplication::translate("Hearts", "%1 shot the moon!").arg(name(e.seat));
	case Event::HandScored:
		return QString();
	case Event::GameWon:
		return QCoreApplication::translate("Hearts", "%1 won the game with %2 points!").arg(name(e.seat)).arg(e.value);
	}
	return QString();
}

} // namespace hearts
