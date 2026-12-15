/*******************************************************************************
 * games/poker/PokerProtocol.cpp                                               *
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

#include "PokerProtocol.h"

#include "core/GameModule.h"
#include "games/common/PlayingCards.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QLocale>

#include <algorithm>

namespace poker {

namespace {

QJsonArray toArray(const std::vector<int> &v)
{
	QJsonArray a;
	for (int x : v) a.append(x);
	return a;
}

QVector<int> cardList(const QJsonValue &value, int max)
{
	QVector<int> out;
	const QJsonArray a = value.toArray();
	for (int i = 0; i < a.size() && out.size() < max; ++i) {
		const int c = a.at(i).toInt(-1);
		if (validCard(c)) out.push_back(c);
	}
	return out;
}

int bestOf(const QVector<int> &a, const QVector<int> &b)
{
	std::vector<int> cards(a.begin(), a.end());
	cards.insert(cards.end(), b.begin(), b.end());
	return cards.size() >= 5 ? evaluateBest(cards) : -1;
}
}

int TableView::toCall() const
{
	if (me < 0 || me >= players.size()) return 0;
	const PlayerView &p = players.at(me);
	return std::min(std::max(0, currentBet - p.bet), p.chips);
}

int TableView::maxRaise() const
{
	if (me < 0 || me >= players.size()) return 0;
	return players.at(me).bet + players.at(me).chips;
}

int TableView::myHandValue() const
{
	return hole.size() == 2 ? bestOf(hole, board) : -1;
}

QJsonObject action(const char *type)
{
	QJsonObject o;
	o.insert(QStringLiteral("type"), QLatin1String(type));
	return o;
}

QJsonObject betAction(const char *what, int amount)
{
	QJsonObject o = action("act");
	o.insert(QStringLiteral("a"), QLatin1String(what));
	if (amount > 0) o.insert(QStringLiteral("amount"), amount);
	return o;
}

QJsonObject buildView(const Engine &e, int seat, const QVector<GameSeat> &seats,
                      const std::vector<Event> &events, quint32 seq, int deadlineMs)
{
	// Chips won per seat in the finished hand (same split as the engine).
	QVector<int> won(e.players(), 0);
	if (e.phase() == Engine::HandOver || e.phase() == Engine::GameOver)
		for (const Engine::Pot &pot : e.pots()) {
			if (pot.winners.empty()) continue;
			const int share = pot.amount / int(pot.winners.size());
			int odd = pot.amount - share * int(pot.winners.size());
			for (int w : pot.winners) won[w] += share + (odd-- > 0 ? 1 : 0);
		}
	int pot = e.pot();
	if (pot == 0) for (const Engine::Pot &p : e.pots()) pot += p.amount;

	QJsonObject o;
	o.insert(QStringLiteral("type"), QStringLiteral("state"));
	o.insert(QStringLiteral("seq"), qint64(seq));
	o.insert(QStringLiteral("phase"), int(e.phase()));
	o.insert(QStringLiteral("hand"), e.handNumber());
	o.insert(QStringLiteral("sb"), e.smallBlind());
	o.insert(QStringLiteral("bb"), e.bigBlind());
	o.insert(QStringLiteral("lvl"), e.handsToNextLevel());
	o.insert(QStringLiteral("me"), seat);
	o.insert(QStringLiteral("turn"), e.turn());
	o.insert(QStringLiteral("dealer"), e.dealer());
	o.insert(QStringLiteral("sbs"), e.smallBlindSeat());
	o.insert(QStringLiteral("bbs"), e.bigBlindSeat());
	o.insert(QStringLiteral("board"), toArray(e.board()));
	o.insert(QStringLiteral("pot"), pot);
	o.insert(QStringLiteral("cur"), e.currentBet());
	o.insert(QStringLiteral("min"), e.minRaiseTo());
	if (e.inHand(seat)) o.insert(QStringLiteral("hole"), toArray(e.hole(seat)));
	QJsonArray players;
	for (int s = 0; s < e.players(); ++s) {
		const GameSeat info = s < seats.size() ? seats.at(s) : GameSeat();
		QJsonObject p;
		p.insert(QStringLiteral("n"), info.name);
		if (info.kind != GameSeat::Bot) p.insert(QStringLiteral("id"), info.gxsId);
		p.insert(QStringLiteral("bot"), info.kind == GameSeat::Bot);
		p.insert(QStringLiteral("on"), info.connected);
		p.insert(QStringLiteral("chips"), e.chips(s));
		p.insert(QStringLiteral("bet"), e.bet(s));
		p.insert(QStringLiteral("f"), e.folded(s));
		p.insert(QStringLiteral("in"), e.inHand(s));
		p.insert(QStringLiteral("out"), e.out(s));
		p.insert(QStringLiteral("pl"), e.place(s));
		p.insert(QStringLiteral("la"), e.lastAction(s));
		p.insert(QStringLiteral("lam"), e.lastAmount(s));
		if (e.showsCards(s) && s != seat) {
			p.insert(QStringLiteral("cards"), toArray(e.hole(s)));
			if (e.board().size() >= 3) p.insert(QStringLiteral("hv"), e.handValue(s));
		}
		if (won[s] > 0) p.insert(QStringLiteral("won"), won[s]);
		players.append(p);
	}
	o.insert(QStringLiteral("players"), players);
	o.insert(QStringLiteral("winner"), e.winner());
	o.insert(QStringLiteral("dl"), deadlineMs);
	QJsonArray ev;
	for (const Event &x : events) ev.append(QJsonArray{ int(x.type), x.seat, x.value, x.value2, x.card });
	o.insert(QStringLiteral("ev"), ev);
	return o;
}

TableView parseView(const QJsonObject &o)
{
	TableView v;
	if (o.value(QStringLiteral("type")).toString() != QLatin1String("state")) return v;
	v.seq = quint32(o.value(QStringLiteral("seq")).toDouble());
	v.phase = qBound(0, o.value(QStringLiteral("phase")).toInt(), int(Engine::GameOver));
	v.hand = o.value(QStringLiteral("hand")).toInt();
	v.smallBlind = qMax(0, o.value(QStringLiteral("sb")).toInt());
	v.bigBlind = qMax(0, o.value(QStringLiteral("bb")).toInt());
	v.handsToLevel = qMax(0, o.value(QStringLiteral("lvl")).toInt());
	v.me = o.value(QStringLiteral("me")).toInt(-1);
	v.turn = o.value(QStringLiteral("turn")).toInt(-1);
	v.dealer = o.value(QStringLiteral("dealer")).toInt();
	v.sbSeat = o.value(QStringLiteral("sbs")).toInt(-1);
	v.bbSeat = o.value(QStringLiteral("bbs")).toInt(-1);
	v.board = cardList(o.value(QStringLiteral("board")), 5);
	v.pot = qMax(0, o.value(QStringLiteral("pot")).toInt());
	v.currentBet = qMax(0, o.value(QStringLiteral("cur")).toInt());
	v.minRaise = qMax(0, o.value(QStringLiteral("min")).toInt());
	v.hole = cardList(o.value(QStringLiteral("hole")), 2);
	const QJsonArray players = o.value(QStringLiteral("players")).toArray();
	for (int i = 0; i < players.size() && i < kMaxPlayers; ++i) {
		const QJsonObject p = players.at(i).toObject();
		PlayerView pv;
		pv.name = p.value(QStringLiteral("n")).toString().left(64);
		pv.bot = p.value(QStringLiteral("bot")).toBool();
		pv.gxsId = pv.bot ? QString() : p.value(QStringLiteral("id")).toString().left(64);
		pv.connected = p.value(QStringLiteral("on")).toBool(true);
		pv.chips = qMax(0, p.value(QStringLiteral("chips")).toInt());
		pv.bet = qMax(0, p.value(QStringLiteral("bet")).toInt());
		pv.folded = p.value(QStringLiteral("f")).toBool();
		pv.inHand = p.value(QStringLiteral("in")).toBool();
		pv.out = p.value(QStringLiteral("out")).toBool();
		pv.place = p.value(QStringLiteral("pl")).toInt();
		pv.lastAction = p.value(QStringLiteral("la")).toInt(-1);
		pv.lastAmount = qMax(0, p.value(QStringLiteral("lam")).toInt());
		pv.cards = cardList(p.value(QStringLiteral("cards")), 2);
		pv.handValue = p.value(QStringLiteral("hv")).toInt(-1);
		pv.won = qMax(0, p.value(QStringLiteral("won")).toInt());
		v.players.push_back(pv);
	}
	v.winner = o.value(QStringLiteral("winner")).toInt(-1);
	v.deadlineMs = qMax(0, o.value(QStringLiteral("dl")).toInt());
	const QJsonArray ev = o.value(QStringLiteral("ev")).toArray();
	for (int i = 0; i < ev.size() && i < 128; ++i) {
		const QJsonArray a = ev.at(i).toArray();
		if (a.size() < 5) continue;
		Event e{ static_cast<Event::Type>(qBound(0, a.at(0).toInt(), int(Event::GameWon))),
		         a.at(1).toInt(), a.at(2).toInt(), a.at(3).toInt(), a.at(4).toInt() };
		v.events.push_back(e);
	}
	v.valid = v.players.size() >= kMinPlayers && v.me >= 0 && v.me < v.players.size()
	          && v.turn >= -1 && v.turn < v.players.size();
	return v;
}

QString chipText(int chips)
{
	return QLocale().toString(chips);
}

QString handText(int value)
{
	switch (handCategory(value)) {
	case 0: return QCoreApplication::translate("Poker", "High Card");
	case 1: return QCoreApplication::translate("Poker", "Pair");
	case 2: return QCoreApplication::translate("Poker", "Two Pair");
	case 3: return QCoreApplication::translate("Poker", "Three of a Kind");
	case 4: return QCoreApplication::translate("Poker", "Straight");
	case 5: return QCoreApplication::translate("Poker", "Flush");
	case 6: return QCoreApplication::translate("Poker", "Full House");
	case 7: return QCoreApplication::translate("Poker", "Four of a Kind");
	case 8: return ((value >> 16) & 0xf) == 12 ? QCoreApplication::translate("Poker", "Royal Flush") : QCoreApplication::translate("Poker", "Straight Flush");
	}
	return QString();
}

QString actionText(int lastAction, int amount)
{
	switch (lastAction) {
	case Event::PostBlind: return QCoreApplication::translate("Poker", "Blind %1").arg(chipText(amount));
	case Event::Fold: return QCoreApplication::translate("Poker", "Fold");
	case Event::Check: return QCoreApplication::translate("Poker", "Check");
	case Event::Call: return QCoreApplication::translate("Poker", "Call");
	case Event::Raise: return QCoreApplication::translate("Poker", "Raise %1").arg(chipText(amount));
	case Event::AllIn: return QCoreApplication::translate("Poker", "All-In");
	}
	return QString();
}

QString eventText(const Event &e, const TableView &v)
{
	auto name = [&v](int seat) {
		if (seat == v.me) return QCoreApplication::translate("Poker", "You");
		return seat >= 0 && seat < v.players.size() ? v.players.at(seat).name : QStringLiteral("?");
	};
	auto card = [](int c) { return playingcards::cardName(c); };
	switch (e.type) {
	case Event::HandStarted:
		return e.seat == v.me ? QCoreApplication::translate("Poker", "— Hand %1 — You deal.").arg(e.value)
		                      : QCoreApplication::translate("Poker", "— Hand %1 — %2 deals.").arg(e.value).arg(name(e.seat));
	case Event::BlindsUp: return QCoreApplication::translate("Poker", "Blinds go up: %1 / %2.").arg(chipText(e.value), chipText(e.value2));
	case Event::PostBlind: return QCoreApplication::translate("Poker", "%1 posts the blind (%2).").arg(name(e.seat), chipText(e.value));
	case Event::Fold: return QCoreApplication::translate("Poker", "%1 folds.").arg(name(e.seat));
	case Event::Check: return QCoreApplication::translate("Poker", "%1 checks.").arg(name(e.seat));
	case Event::Call: return QCoreApplication::translate("Poker", "%1 calls %2.").arg(name(e.seat), chipText(e.value));
	case Event::Raise: return QCoreApplication::translate("Poker", "%1 raises to %2.").arg(name(e.seat), chipText(e.value));
	case Event::AllIn: return QCoreApplication::translate("Poker", "%1 is all-in (%2).").arg(name(e.seat), chipText(e.value));
	case Event::Flop: return QCoreApplication::translate("Poker", "Flop: %1 %2 %3").arg(card(e.value), card(e.value2), card(e.card));
	case Event::Turn: return QCoreApplication::translate("Poker", "Turn: %1").arg(card(e.card));
	case Event::River: return QCoreApplication::translate("Poker", "River: %1").arg(card(e.card));
	case Event::Showdown:
		return e.card >= 0 ? QCoreApplication::translate("Poker", "%1 shows %2 %3 – %4.").arg(name(e.seat), card(e.value), card(e.value2), handText(e.card))
		                   : QCoreApplication::translate("Poker", "%1 shows %2 %3.").arg(name(e.seat), card(e.value), card(e.value2));
	case Event::WinPot:
		if (e.card < 0) return QCoreApplication::translate("Poker", "%1 wins %2.").arg(name(e.seat), chipText(e.value));
		return e.value2 > 0 ? QCoreApplication::translate("Poker", "%1 wins %2 from side pot %3 with %4.").arg(name(e.seat), chipText(e.value)).arg(e.value2).arg(handText(e.card))
		                    : QCoreApplication::translate("Poker", "%1 wins %2 with %3.").arg(name(e.seat), chipText(e.value), handText(e.card));
	case Event::Eliminated: return QCoreApplication::translate("Poker", "%1 is out of chips – place %2.").arg(name(e.seat)).arg(e.value);
	case Event::GameWon: return QCoreApplication::translate("Poker", "%1 won the tournament!").arg(name(e.seat));
	}
	return QString();
}

} // namespace poker
