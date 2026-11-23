/*******************************************************************************
 * games/poker/PokerTable.cpp                                                  *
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

#include "PokerTable.h"
#include "ui_PokerTable.h"

#include "PokerSound.h"
#include "PokerStyle.h"
#include "PokerStyleDialog.h"
#include "PokerWidgets.h"

#include "core/GameAvatar.h"
#include "games/common/CardAppearanceDialog.h"
#include "games/common/PlayingCards.h"

#include <QApplication>
#include <QPointer>

#include <algorithm>

namespace poker {

namespace pc = playingcards;

namespace {
constexpr int kTurnMs = 30000;   // must match PokerGame
}

PokerTable::PokerTable(QWidget *parent)
    : QWidget(parent), ui(new Ui::PokerTable)
{
	ui->setupUi(this);
	pc::loadStyle();
	ui->centerStack->setCurrentWidget(ui->pageTable);
	ui->chkCheckFold->hide();

	connect(ui->btnFold, &QPushButton::clicked, this, [this] { send(QStringLiteral("fold")); });
	connect(ui->btnCall, &QPushButton::clicked, this, [this] {
		send(mView.toCall() == 0 ? QStringLiteral("check") : QStringLiteral("call"));
	});
	connect(ui->btnRaise, &QPushButton::clicked, this, [this] {
		const int amount = ui->spinRaise->value();
		send(amount >= mView.maxRaise() ? QStringLiteral("allin") : QStringLiteral("raise"), amount);
	});
	connect(ui->btnAllIn, &QPushButton::clicked, this, [this] { send(QStringLiteral("allin")); });

	// Raise amount: slider and spin box show the same "raise to" total.
	connect(ui->sliderRaise, &QSlider::valueChanged, this, [this](int v) { if (!mSyncing) setRaise(v); });
	connect(ui->spinRaise, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int v) { if (!mSyncing) setRaise(v); });
	auto potRaise = [this](double fraction) {
		// Raise by a part of the pot after calling.
		const int pot = mView.pot + mView.toCall();
		setRaise(mView.currentBet + std::max(mView.bigBlind, int(pot * fraction)));
	};
	connect(ui->btnMin, &QPushButton::clicked, this, [this] { setRaise(mView.minRaise); });
	connect(ui->btnHalfPot, &QPushButton::clicked, this, [potRaise] { potRaise(0.5); });
	connect(ui->btnPot, &QPushButton::clicked, this, [potRaise] { potRaise(1.0); });

	connect(ui->btnNewGame, &QPushButton::clicked, this, [this] {
		ui->btnNewGame->setEnabled(false);
		emit newGame();
	});
	connect(ui->btnTableStyle, &QPushButton::clicked, this, [this] {
		PokerStyleDialog dlg(this);
		if (dlg.exec() != QDialog::Accepted) return;
		saveTableLook();
		ui->tableView->reloadLook();
	});
	connect(ui->btnAppearance, &QPushButton::clicked, this, [this] {
		pc::CardAppearanceDialog dlg(this);
		if (dlg.exec() != QDialog::Accepted) return;
		pc::saveStyle();
		ui->tableView->reloadLook();   // the cloth may have changed
	});

	PokerSound *sound = PokerSound::instance();
	ui->btnSound->setChecked(sound->enabled());
	ui->btnSound->setText(sound->enabled() ? tr("Sound on") : tr("Sound off"));
	connect(ui->btnSound, &QPushButton::toggled, this, [this, sound](bool on) {
		sound->setEnabled(on);
		ui->btnSound->setText(on ? tr("Sound on") : tr("Sound off"));
		if (on) sound->play(PokerSound::Chips);
	});

	mClock.setInterval(100);
	connect(&mClock, &QTimer::timeout, this, &PokerTable::updateClock);
	ui->labelTurn->setText(tr("Waiting for the host to deal…"));
	refreshActions();
}

PokerTable::~PokerTable()
{
	delete ui;
}

QString PokerTable::nameOf(int seat) const
{
	if (seat == mView.me) return tr("You");
	return seat >= 0 && seat < mView.players.size() ? mView.players.at(seat).name : QString();
}

QPixmap PokerTable::avatarFor(const PlayerView &player)
{
	const QString key = player.bot ? QString() : player.gxsId;
	auto it = mAvatars.find(key);
	if (it == mAvatars.end()) it = mAvatars.insert(key, GameAvatar::forId(key, 96));
	return it.value();
}

void PokerTable::addLog(const QString &text, bool strong)
{
	auto *item = new QListWidgetItem(text);
	if (strong) {
		QFont f = item->font();
		f.setBold(true);
		item->setFont(f);
		item->setForeground(QColor(255, 210, 63));
	}
	ui->listLog->addItem(item);
	while (ui->listLog->count() > 300) delete ui->listLog->takeItem(0);
	ui->listLog->scrollToBottom();
}

void PokerTable::send(const QString &what, int amount)
{
	if (mPending || mEnded || !mView.myTurn()) return;
	mPending = true;
	refreshActions();
	emit act(what, amount);
}

void PokerTable::setView(const TableView &view, bool isHost)
{
	if (!view.valid || mEnded) return;
	const bool turnArrived = view.myTurn() && !(mView.valid && mView.myTurn() && mView.hand == view.hand
	                                            && mView.phase == view.phase && mView.currentBet == view.currentBet);
	mView = view;
	mHost = isHost;
	mPending = false;

	for (const Event &e : view.events) {
		const QString text = eventText(e, view);
		if (!text.isEmpty())
			addLog(text, e.type == Event::HandStarted || e.type == Event::WinPot || e.type == Event::GameWon);
	}

	QVector<QPixmap> avatars;
	QStringList names;
	for (int s = 0; s < view.players.size(); ++s) {
		avatars << avatarFor(view.players.at(s));
		names << (s == view.me ? tr("You") : view.players.at(s).name);
	}
	mDeadlineMs = view.deadlineMs;
	mDeadlineClock.restart();
	ui->tableView->setView(view, avatars, names);

	refreshInfo();
	refreshResult();
	updateClock();
	if (mDeadlineMs > 0) mClock.start(); else mClock.stop();

	// Pre-action: check or fold as soon as the turn comes.
	if (turnArrived && ui->chkCheckFold->isChecked()) {
		ui->chkCheckFold->setChecked(false);
		send(view.toCall() == 0 ? QStringLiteral("check") : QStringLiteral("fold"));
	} else {
		refreshActions();
		if (turnArrived) setRaise(view.minRaise);   // start at the smallest raise
	}
	if (!view.betting()) ui->chkCheckFold->setChecked(false);

	playSounds(view, turnArrived);
	if (turnArrived) QApplication::alert(window(), 0);
}

void PokerTable::refreshInfo()
{
	if (!mView.valid) return;
	ui->labelHand->setText(QString::number(mView.hand));
	ui->labelBlinds->setText(QStringLiteral("%1 / %2").arg(chipText(mView.smallBlind), chipText(mView.bigBlind)));
	ui->labelLevel->setText(tr("in %n hand(s)", "", mView.handsToLevel));
	int left = 0;
	for (const PlayerView &p : mView.players) if (!p.out) ++left;
	ui->labelPlayers->setText(tr("%1 of %2").arg(left).arg(mView.players.size()));

	const int value = mView.myHandValue();
	const PlayerView &me = mView.players.at(mView.me);
	if (me.out) ui->labelMyHand->setText(tr("Finished in place %1").arg(me.place));
	else if (value >= 0 && !me.folded) ui->labelMyHand->setText(tr("Your hand: <b>%1</b>").arg(handText(value)));
	else if (mView.hole.size() == 2 && !me.folded)
		ui->labelMyHand->setText(tr("Your cards: %1 %2").arg(pc::cardName(mView.hole[0]), pc::cardName(mView.hole[1])));
	else ui->labelMyHand->clear();
}

void PokerTable::refreshActions()
{
	const bool active = mView.valid && mView.myTurn() && !mPending && !mEnded;
	const PlayerView *me = mView.valid ? &mView.players.at(mView.me) : nullptr;
	const int toCall = mView.toCall();
	const int max = mView.maxRaise();

	ui->btnFold->setEnabled(active);
	ui->btnCall->setEnabled(active);
	ui->btnAllIn->setEnabled(active && me && me->chips > 0);
	if (toCall == 0) ui->btnCall->setText(tr("Check"));
	else if (me && toCall >= me->chips) ui->btnCall->setText(tr("Call %1 (all-in)").arg(chipText(toCall)));
	else ui->btnCall->setText(tr("Call %1").arg(chipText(toCall)));
	ui->btnAllIn->setText(me && me->chips > 0 ? tr("All-In %1").arg(chipText(me->bet + me->chips)) : tr("All-In"));

	const bool canRaise = active && mView.canRaise() && max > toCall + (me ? me->bet : 0);
	ui->raiseBox->setEnabled(canRaise);
	ui->btnRaise->setEnabled(canRaise);
	if (canRaise) {
		const int lo = std::min(mView.minRaise, max);
		mSyncing = true;
		ui->sliderRaise->setRange(lo, max);
		ui->sliderRaise->setSingleStep(std::max(1, mView.smallBlind));
		ui->sliderRaise->setPageStep(std::max(1, mView.bigBlind));
		ui->spinRaise->setRange(lo, max);
		ui->spinRaise->setSingleStep(std::max(1, mView.bigBlind));
		mSyncing = false;
		setRaise(ui->spinRaise->value());   // the range clamps it
	} else {
		ui->btnRaise->setText(mView.currentBet == 0 ? tr("Bet") : tr("Raise"));
	}

	// Status line
	QString turn;
	if (!mView.valid) turn = tr("Waiting for the host to deal…");
	else if (mEnded) turn = ui->labelTurn->text();
	else if (me && me->out) turn = tr("You are out – watching the table");
	else if (mView.myTurn()) turn = mPending ? tr("…") : tr("Your turn");
	else if (mView.betting() && mView.turn >= 0) turn = tr("%1 is thinking…").arg(nameOf(mView.turn));
	else if (mView.phase == Engine::HandOver) turn = tr("Hand over");
	else if (mView.phase == Engine::GameOver) turn = tr("Tournament over");
	ui->labelTurn->setText(turn);

	ui->chkCheckFold->setVisible(mView.valid && mView.betting() && !mView.myTurn() && me && me->inHand
	                             && !me->folded && me->chips > 0 && !mEnded);
}

void PokerTable::setRaise(int amount)
{
	const int lo = ui->spinRaise->minimum(), hi = ui->spinRaise->maximum();
	amount = std::min(std::max(amount, lo), hi);
	mSyncing = true;
	ui->sliderRaise->setValue(amount);
	ui->spinRaise->setValue(amount);
	mSyncing = false;
	if (amount >= mView.maxRaise()) ui->btnRaise->setText(tr("All-In %1").arg(chipText(amount)));
	else if (mView.currentBet == 0) ui->btnRaise->setText(tr("Bet %1").arg(chipText(amount)));
	else ui->btnRaise->setText(tr("Raise to %1").arg(chipText(amount)));
}

void PokerTable::refreshResult()
{
	const bool over = mView.phase == Engine::GameOver;
	ui->centerStack->setCurrentWidget(over ? ui->pageResult : ui->pageTable);
	if (!over) return;
	const int w = mView.winner;
	ui->labelResultTitle->setText(w == mView.me ? tr("You won the tournament!")
	                                            : tr("%1 wins the tournament").arg(nameOf(w)));
	QVector<int> order;
	for (int i = 0; i < mView.players.size(); ++i) order << i;
	std::sort(order.begin(), order.end(), [this](int a, int b) {
		const int pa = mView.players.at(a).place ? mView.players.at(a).place : 99;
		const int pb = mView.players.at(b).place ? mView.players.at(b).place : 99;
		return pa < pb;
	});
	QString html = QStringLiteral("<table cellspacing='8' align='center'><tr><th>%1</th><th align='left'>%2</th><th>%3</th></tr>")
	        .arg(tr("Place"), tr("Player"), tr("Chips"));
	for (int s : order) {
		const PlayerView &p = mView.players.at(s);
		html += QStringLiteral("<tr><td align='center'>%1</td><td>%2</td><td align='right'>%3</td></tr>")
		        .arg(p.place == 1 ? QStringLiteral("<b>1 ★</b>") : QString::number(p.place))
		        .arg((s == mView.me ? tr("You") : p.name).toHtmlEscaped())
		        .arg(chipText(p.chips));
	}
	html += QStringLiteral("</table>");
	ui->labelResultTable->setText(html);
	ui->btnNewGame->setVisible(mHost);
	ui->btnNewGame->setEnabled(mHost && !mEnded);
	ui->labelResultInfo->setText(mHost ? QString() : tr("Waiting for the host to start a new tournament…"));
}

void PokerTable::updateClock()
{
	const int left = int(std::max<qint64>(0, mDeadlineMs - mDeadlineClock.elapsed()));
	if (mView.betting() && mDeadlineMs > 0) {
		ui->tableView->setClock(double(left) / kTurnMs);
		if (mView.myTurn() && !mPending && !mEnded)
			ui->labelTurn->setText(tr("Your turn – %1 s").arg((left + 999) / 1000));
	} else {
		ui->tableView->setClock(-1);
		if (mView.phase == Engine::HandOver && !mEnded)
			ui->labelTurn->setText(left > 0 ? tr("Next hand in %1 s").arg((left + 999) / 1000) : tr("Dealing…"));
	}
	ui->tableView->update();
	if (left <= 0) mClock.stop();
}

void PokerTable::playSounds(const TableView &view, bool turnArrived)
{
	int best = -1;
	auto pick = [&best](PokerSound::Effect e, int priority) {
		if (priority > (best >> 8)) best = (priority << 8) | e;
	};
	for (const Event &e : view.events) {
		switch (e.type) {
		case Event::GameWon:    pick(e.seat == view.me ? PokerSound::Win : PokerSound::Lose, 9); break;
		case Event::Eliminated: if (e.seat == view.me) pick(PokerSound::Lose, 8); break;
		case Event::WinPot:     pick(e.seat == view.me ? PokerSound::Win : PokerSound::Chips, 7); break;
		case Event::AllIn:      pick(PokerSound::AllIn, 6); break;
		case Event::Raise:      pick(PokerSound::Raise, 5); break;
		case Event::Flop:
		case Event::Turn:
		case Event::River:      pick(PokerSound::Card, 4); break;
		case Event::Call:
		case Event::PostBlind:  pick(PokerSound::Chips, 3); break;
		case Event::Check:      pick(PokerSound::Check, 2); break;
		case Event::Fold:       pick(PokerSound::Fold, 2); break;
		case Event::HandStarted: pick(PokerSound::Deal, 4); break;
		default: break;
		}
	}
	PokerSound *sound = PokerSound::instance();
	if (best >= 0) sound->play(static_cast<PokerSound::Effect>(best & 0xff));
	if (turnArrived) {
		QPointer<PokerTable> self(this);
		QTimer::singleShot(best >= 0 ? 400 : 0, this, [self, sound] {
			if (self && !self->mEnded && self->mView.myTurn()) sound->play(PokerSound::Turn);
		});
	}
}

void PokerTable::setEnded(const QString &reason)
{
	mEnded = true;
	mClock.stop();
	ui->tableView->setClock(-1);
	ui->btnNewGame->setEnabled(false);
	refreshActions();
	ui->labelTurn->setText(reason);
	addLog(reason, true);
}

} // namespace poker
