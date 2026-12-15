/*******************************************************************************
 * games/onecard/OneCardProtocol.cpp                                           *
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

#include "OneCardProtocol.h"

#include "core/GameModule.h"

#include <QCoreApplication>
#include <QJsonArray>

namespace onecard {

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
		const int id = a.at(i).toInt(-1);
		if (cardFromId(id).valid()) out.push_back(id);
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
	o.insert(QStringLiteral("round"), e.round());
	o.insert(QStringLiteral("me"), seat);
	o.insert(QStringLiteral("turn"), e.turn());
	o.insert(QStringLiteral("dir"), e.direction());
	o.insert(QStringLiteral("top"), e.topCard());
	o.insert(QStringLiteral("col"), int(e.currentColor()));
	o.insert(QStringLiteral("draw"), e.drawPileSize());
	o.insert(QStringLiteral("hand"), toArray(e.hand(seat)));
	o.insert(QStringLiteral("play"), toArray(e.playableCards(seat)));
	o.insert(QStringLiteral("drawn"), e.turn() == seat ? e.drawnCard() : -1);
	const bool myTurn = e.phase() == Engine::Playing && e.turn() == seat;
	o.insert(QStringLiteral("canDraw"), myTurn && e.drawnCard() < 0);
	o.insert(QStringLiteral("canPass"), myTurn && e.drawnCard() >= 0);
	o.insert(QStringLiteral("canOne"), e.canCallOne(seat));
	o.insert(QStringLiteral("vul"), e.vulnerable());
	o.insert(QStringLiteral("dl"), deadlineMs);
	o.insert(QStringLiteral("rw"), e.roundWinner());
	o.insert(QStringLiteral("rp"), e.roundPoints());
	o.insert(QStringLiteral("target"), kTargetScore);

	QJsonArray players;
	for (int s = 0; s < e.players(); ++s) {
		QJsonObject p;
		const GameSeat info = s < seats.size() ? seats.at(s) : GameSeat();
		p.insert(QStringLiteral("n"), info.name);
		p.insert(QStringLiteral("c"), e.handSize(s));
		p.insert(QStringLiteral("one"), e.oneCalled(s));
		p.insert(QStringLiteral("s"), e.score(s));
		p.insert(QStringLiteral("bot"), info.kind == GameSeat::Bot);
		p.insert(QStringLiteral("on"), info.connected);
		if (info.kind != GameSeat::Bot) p.insert(QStringLiteral("id"), info.gxsId);
		players.append(p);
	}
	o.insert(QStringLiteral("players"), players);

	QJsonArray ev;
	for (const Event &x : events) {
		// Nobody may learn which card another player drew.
		const int card = (x.type == Event::Drew && x.seat != seat) ? -1 : x.card;
		ev.append(QJsonArray{ int(x.type), x.seat, card, x.count, x.color });
	}
	o.insert(QStringLiteral("ev"), ev);
	return o;
}

TableView parseView(const QJsonObject &o)
{
	TableView v;
	if (o.value(QStringLiteral("type")).toString() != QLatin1String("state")) return v;
	v.seq = quint32(o.value(QStringLiteral("seq")).toDouble());
	v.phase = qBound(0, o.value(QStringLiteral("phase")).toInt(), int(Engine::MatchOver));
	v.round = o.value(QStringLiteral("round")).toInt();
	v.me = o.value(QStringLiteral("me")).toInt();
	v.turn = o.value(QStringLiteral("turn")).toInt();
	v.direction = o.value(QStringLiteral("dir")).toInt(1) < 0 ? -1 : 1;
	v.top = o.value(QStringLiteral("top")).toInt(-1);
	v.color = o.value(QStringLiteral("col")).toInt(NoColor);
	v.drawPile = o.value(QStringLiteral("draw")).toInt();
	v.hand = cardList(o.value(QStringLiteral("hand")));
	v.playable = cardList(o.value(QStringLiteral("play")));
	v.drawnCard = o.value(QStringLiteral("drawn")).toInt(-1);
	v.canDraw = o.value(QStringLiteral("canDraw")).toBool();
	v.canPass = o.value(QStringLiteral("canPass")).toBool();
	v.canCallOne = o.value(QStringLiteral("canOne")).toBool();
	v.vulnerable = o.value(QStringLiteral("vul")).toInt(-1);
	v.deadlineMs = qMax(0, o.value(QStringLiteral("dl")).toInt());
	v.roundWinner = o.value(QStringLiteral("rw")).toInt(-1);
	v.roundPoints = o.value(QStringLiteral("rp")).toInt();
	v.target = o.value(QStringLiteral("target")).toInt(kTargetScore);

	const QJsonArray players = o.value(QStringLiteral("players")).toArray();
	for (int i = 0; i < players.size() && i < kMaxPlayers; ++i) {
		const QJsonObject p = players.at(i).toObject();
		PlayerView pv;
		pv.name = p.value(QStringLiteral("n")).toString().left(64);
		pv.cards = qBound(0, p.value(QStringLiteral("c")).toInt(), kDeckSize);
		pv.calledOne = p.value(QStringLiteral("one")).toBool();
		pv.score = p.value(QStringLiteral("s")).toInt();
		pv.bot = p.value(QStringLiteral("bot")).toBool();
		pv.connected = p.value(QStringLiteral("on")).toBool(true);
		pv.gxsId = pv.bot ? QString() : p.value(QStringLiteral("id")).toString().left(64);
		v.players.push_back(pv);
	}
	const QJsonArray ev = o.value(QStringLiteral("ev")).toArray();
	for (int i = 0; i < ev.size() && i < 64; ++i) {
		const QJsonArray a = ev.at(i).toArray();
		if (a.size() < 5) continue;
		Event x{ static_cast<Event::Type>(qBound(0, a.at(0).toInt(), int(Event::MatchWon))),
		         a.at(1).toInt(), a.at(2).toInt(), a.at(3).toInt(), a.at(4).toInt() };
		v.events.push_back(x);
	}
	v.valid = !v.players.isEmpty() && v.me >= 0 && v.me < v.players.size()
	          && v.turn >= 0 && v.turn < v.players.size();
	return v;
}

QString colorName(int color)
{
	switch (color) {
	case Red: return QCoreApplication::translate("OneCard", "Red");
	case Yellow: return QCoreApplication::translate("OneCard", "Yellow");
	case Green: return QCoreApplication::translate("OneCard", "Green");
	case Blue: return QCoreApplication::translate("OneCard", "Blue");
	}
	return QString();
}

QString cardName(int cardId)
{
	const Card c = cardFromId(cardId);
	if (!c.valid()) return QString();
	switch (c.kind) {
	case Number: return QStringLiteral("%1 %2").arg(colorName(c.color)).arg(c.number);
	case Skip: return QCoreApplication::translate("OneCard", "%1 Skip").arg(colorName(c.color));
	case Reverse: return QCoreApplication::translate("OneCard", "%1 Reverse").arg(colorName(c.color));
	case DrawTwo: return QCoreApplication::translate("OneCard", "%1 Draw Two").arg(colorName(c.color));
	case Wild: return QCoreApplication::translate("OneCard", "Wild");
	case WildDrawFour: return QCoreApplication::translate("OneCard", "Wild Draw Four");
	}
	return QString();
}

QString eventText(const Event &e, const TableView &v)
{
	auto name = [&v](int seat) {
		if (seat == v.me) return QCoreApplication::translate("OneCard", "You");
		return seat >= 0 && seat < v.players.size() ? v.players.at(seat).name : QStringLiteral("?");
	};
	switch (e.type) {
	case Event::RoundStarted:
		return QCoreApplication::translate("OneCard", "Round %1 – %2 starts.").arg(e.count).arg(name(e.seat));
	case Event::Played:
		if (cardFromId(e.card).isWild())
			return QCoreApplication::translate("OneCard", "%1 played %2 → %3.").arg(name(e.seat), cardName(e.card), colorName(e.color));
		return QCoreApplication::translate("OneCard", "%1 played %2.").arg(name(e.seat), cardName(e.card));
	case Event::Drew:
		return e.count > 0 ? QCoreApplication::translate("OneCard", "%1 drew a card.").arg(name(e.seat))
		                   : QCoreApplication::translate("OneCard", "%1 could not draw, the deck is empty.").arg(name(e.seat));
	case Event::Passed:
		return QCoreApplication::translate("OneCard", "%1 passed.").arg(name(e.seat));
	case Event::Skipped:
		return QCoreApplication::translate("OneCard", "%1 skipped.").arg(name(e.seat));
	case Event::Reversed:
		return QCoreApplication::translate("OneCard", "Direction reversed.");
	case Event::Penalty:
		return QCoreApplication::translate("OneCard", "%1 drew %2 cards.").arg(name(e.seat)).arg(e.count);
	case Event::CalledOne:
		return QCoreApplication::translate("OneCard", "%1: “ONE!”").arg(name(e.seat));
	case Event::Caught:
		return QCoreApplication::translate("OneCard", "%1 caught %2 without ONE!").arg(name(e.count), name(e.seat));
	case Event::Reshuffled:
		return QCoreApplication::translate("OneCard", "The discard pile was shuffled into the deck.");
	case Event::RoundWon:
		return QCoreApplication::translate("OneCard", "%1 won the round (+%2 points).").arg(name(e.seat)).arg(e.count);
	case Event::MatchWon:
		return QCoreApplication::translate("OneCard", "%1 won the match with %2 points!").arg(name(e.seat)).arg(e.count);
	}
	return QString();
}

} // namespace onecard
