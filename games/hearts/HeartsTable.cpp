/*******************************************************************************
 * games/hearts/HeartsTable.cpp                                                *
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

#include "HeartsTable.h"
#include "ui_HeartsTable.h"

#include "games/common/CardAppearanceDialog.h"
#include "HeartsSound.h"
#include "HeartsWidgets.h"

#include "core/GameAvatar.h"

#include <QApplication>
#include <QPointer>

#include <algorithm>

namespace hearts {

HeartsTable::HeartsTable(QWidget *parent)
    : QWidget(parent), ui(new Ui::HeartsTable)
{
	ui->setupUi(this);
	Cards::loadStyle();
	ui->opponentTop->setSide(HeartsOpponent::Top);
	ui->opponentLeft->setSide(HeartsOpponent::Left);
	ui->opponentRight->setSide(HeartsOpponent::Right);
	ui->btnPass->hide();
	ui->progressTurn->hide();

	connect(ui->handWidget, &HeartsHandWidget::cardClicked, this, &HeartsTable::cardClicked);
	connect(ui->btnPass, &QPushButton::clicked, this, [this] {
		if (mEnded || mPending || !mView.mustPass() || mSelected.size() != kPassCount) return;
		mPending = true;
		ui->btnPass->setEnabled(false);
		QVector<int> cards;
		for (int c : mSelected) cards.push_back(c);
		emit passCards(cards);
	});
	connect(ui->btnNextHand, &QPushButton::clicked, this, [this] {
		ui->btnNextHand->setEnabled(false);
		emit nextHand();
	});
	connect(ui->btnAppearance, &QPushButton::clicked, this, &HeartsTable::openAppearance);

	HeartsSound *sound = HeartsSound::instance();
	ui->btnSound->setChecked(sound->enabled());
	ui->btnSound->setText(sound->enabled() ? tr("Sound on") : tr("Sound off"));
	connect(ui->btnSound, &QPushButton::toggled, this, [this, sound](bool on) {
		sound->setEnabled(on);
		ui->btnSound->setText(on ? tr("Sound on") : tr("Sound off"));
		if (on) sound->play(HeartsSound::Play);
	});

	mCountdown.setInterval(200);
	connect(&mCountdown, &QTimer::timeout, this, &HeartsTable::updateCountdown);
	ui->labelCenter->setText(tr("Waiting for the host to deal the cards…"));
}

HeartsTable::~HeartsTable()
{
	delete ui;
}

QString HeartsTable::nameOf(int seat) const
{
	if (seat == mView.me) return tr("You");
	return seat >= 0 && seat < mView.players.size() ? mView.players.at(seat).name : QString();
}

QPixmap HeartsTable::avatarFor(const PlayerView &player)
{
	const QString key = player.bot ? QString() : player.gxsId;
	auto it = mAvatars.find(key);
	if (it == mAvatars.end()) it = mAvatars.insert(key, GameAvatar::forId(key, 80));
	return it.value();
}

void HeartsTable::addLog(const QString &text)
{
	ui->listLog->addItem(text);
	while (ui->listLog->count() > 80) delete ui->listLog->takeItem(0);
	ui->listLog->scrollToBottom();
}

void HeartsTable::setView(const TableView &view, bool isHost)
{
	if (!view.valid || mEnded) return;
	const bool newHand = !mView.valid || view.handNo != mView.handNo;
	const bool turnArrived = view.myTurn() && !(mView.valid && mView.myTurn() && mView.trickNo == view.trickNo
	                                            && mView.trick.size() == view.trick.size());
	if (newHand) { mSelected.clear(); mAvatars.clear(); }
	if (!view.mustPass()) mSelected.clear();
	mView = view;
	mHost = isHost;
	mPending = false;

	for (const Event &e : view.events) {
		const QString text = eventText(e, view);
		if (!text.isEmpty()) addLog(text);
	}

	updateOpponents();
	ui->trickWidget->setTrick(view.trick, view.me, view.phase == Engine::TrickDone ? view.trickWinner : -1);
	updateHand();
	updateCenter();
	updateScores();

	const PlayerView &me = view.players.at(view.me);
	QString info = tr("<b>Hand %1</b><br/>%2<br/>Your score: <b>%3</b>")
	        .arg(view.handNo + 1).arg(passText(view.passDir).toHtmlEscaped()).arg(me.score);
	if (me.handPoints > 0) info += tr(" (+%1)").arg(me.handPoints);
	if (view.heartsBroken) info += tr("<br/><span style='color:#ff7a8a'>♥ Hearts broken</span>");
	ui->labelInfo->setText(info);

	mDeadlineMs = view.deadlineMs;
	mDeadlineClock.restart();
	const bool clock = (view.phase == Engine::Passing && view.mustPass()) || view.myTurn();
	ui->progressTurn->setVisible(clock && mDeadlineMs > 0);
	if (mDeadlineMs > 0) mCountdown.start(); else mCountdown.stop();
	updateCountdown();

	playSounds(view, turnArrived);
	if (turnArrived || (newHand && view.mustPass())) QApplication::alert(window(), 0);
}

void HeartsTable::updateOpponents()
{
	HeartsOpponent *at[kPlayers] = { nullptr, ui->opponentLeft, ui->opponentTop, ui->opponentRight };
	for (int rel = 1; rel < kPlayers; ++rel) {
		const int seat = (mView.me + rel) % kPlayers;
		const PlayerView &p = mView.players.at(seat);
		at[rel]->setPlayer(p.name, avatarFor(p), p.cards, p.score, p.handPoints,
		                   mView.phase == Engine::Playing && mView.turn == seat,
		                   mView.phase == Engine::Passing && mView.passed[seat], p.bot, p.connected);
	}
}

void HeartsTable::updateHand()
{
	QSet<int> received;
	for (int c : mView.received) received.insert(c);
	if (mView.mustPass()) {
		// Every card can be chosen while passing.
		ui->handWidget->setCards(mView.hand, mView.hand, mSelected, received, !mPending && !mEnded);
	} else {
		ui->handWidget->setCards(mView.hand, mView.playable, QSet<int>(), received,
		                         mView.myTurn() && !mPending && !mEnded);
	}
}

void HeartsTable::updateCenter()
{
	const bool over = mView.phase == Engine::HandOver || mView.phase == Engine::GameOver;
	ui->centerStack->setCurrentWidget(over ? ui->pageScore : ui->pagePlay);

	const int target = mView.passDir == PassLeft ? (mView.me + 1) % kPlayers
	                 : mView.passDir == PassRight ? (mView.me + 3) % kPlayers : (mView.me + 2) % kPlayers;
	QString center, turn;
	if (mView.phase == Engine::Passing) {
		if (mView.mustPass()) {
			center = tr("Choose 3 cards to pass to %1").arg(mView.players.at(target).name);
			turn = tr("Your pass");
			ui->btnPass->show();
			ui->btnPass->setEnabled(mSelected.size() == kPassCount && !mPending);
			static const char *const arrows[3] = { "←", "→", "↑" };
			ui->btnPass->setText(mSelected.size() == kPassCount
			                     ? tr("%1  Pass to %2").arg(QString::fromUtf8(arrows[mView.passDir]),
			                                                mView.players.at(target).name)
			                     : tr("Select %n more card(s)", "", kPassCount - int(mSelected.size())));
		} else {
			center = tr("Waiting for the others to pass…");
			ui->btnPass->hide();
		}
	} else {
		ui->btnPass->hide();
		if (mView.phase == Engine::TrickDone && mView.trickWinner >= 0)
			center = mView.trickWinner == mView.me ? tr("You take the trick") : tr("%1 takes the trick").arg(nameOf(mView.trickWinner));
		else if (mView.myTurn()) {
			turn = tr("Your turn");
			if (mView.trickNo == 0 && mView.trick.isEmpty()) center = tr("Lead the 2 of clubs");
			else if (mView.trick.isEmpty()) center = tr("Your lead");
		} else if (mView.phase == Engine::Playing) {
			turn = tr("%1 is playing…").arg(nameOf(mView.turn));
		}
	}
	ui->labelCenter->setText(center);
	ui->labelTurn->setText(turn);
}

void HeartsTable::updateScores()
{
	const bool over = mView.phase == Engine::HandOver || mView.phase == Engine::GameOver;
	if (!over) return;
	const bool game = mView.phase == Engine::GameOver;
	int moon = -1;
	for (const Event &e : mView.events) if (e.type == Event::MoonShot) moon = e.seat;

	if (game) {
		ui->labelScoreTitle->setText(mView.winner == mView.me ? tr("You win the game!")
		                                                     : tr("%1 wins the game").arg(nameOf(mView.winner)));
	} else if (moon >= 0) {
		ui->labelScoreTitle->setText(moon == mView.me ? tr("You shot the moon!") : tr("%1 shot the moon!").arg(nameOf(moon)));
	} else {
		ui->labelScoreTitle->setText(tr("Hand %1 over").arg(mView.handNo + 1));
	}

	QVector<int> order = { 0, 1, 2, 3 };
	std::sort(order.begin(), order.end(), [this](int a, int b) {
		return mView.players.at(a).score < mView.players.at(b).score;
	});
	QString html = QStringLiteral("<table cellspacing='6' align='center'><tr>"
	                              "<th align='left'>%1</th><th>%2</th><th>%3</th></tr>")
	        .arg(tr("Player"), tr("This hand"), tr("Total"));
	for (int i = 0; i < order.size(); ++i) {
		const int s = order[i];
		const PlayerView &p = mView.players.at(s);
		const QString name = (s == mView.me ? tr("You") : p.name).toHtmlEscaped();
		html += QStringLiteral("<tr><td>%1%2</td><td align='center'>%3</td><td align='center'><b>%4</b></td></tr>")
		        .arg(i == 0 ? QStringLiteral("★ ") : QString(), name,
		             p.lastHand > 0 ? QStringLiteral("+%1").arg(p.lastHand) : QStringLiteral("0"))
		        .arg(p.score);
	}
	html += QStringLiteral("</table>");
	if (!game) html += tr("<br/>The game ends when someone reaches %1 points – lowest score wins.").arg(kTargetScore);
	ui->labelScoreTable->setText(html);
	ui->btnNextHand->setVisible(mHost);
	ui->btnNextHand->setEnabled(mHost && !mEnded);
	ui->btnNextHand->setText(game ? tr("New game") : tr("Next hand"));
}

void HeartsTable::updateCountdown()
{
	const int left = int(std::max<qint64>(0, mDeadlineMs - mDeadlineClock.elapsed()));
	if (mView.phase == Engine::Passing || mView.phase == Engine::Playing) {
		const int total = mView.phase == Engine::Passing ? 60000 : 30000;
		ui->progressTurn->setMaximum(total);
		ui->progressTurn->setValue(std::min(left, total));
		ui->labelNextInfo->clear();
	} else if (mView.phase == Engine::HandOver) {
		ui->labelNextInfo->setText(left > 0 ? tr("Next hand in %1 s").arg((left + 999) / 1000)
		                                    : (mHost ? QString() : tr("Waiting for the host…")));
	} else if (mView.phase == Engine::GameOver) {
		ui->labelNextInfo->setText(mHost ? QString() : tr("Waiting for the host to start a new game…"));
	}
	if (left <= 0) mCountdown.stop();
}

void HeartsTable::cardClicked(int card)
{
	if (mEnded || mPending) return;
	if (mView.mustPass()) {
		if (mSelected.contains(card)) mSelected.remove(card);
		else if (mSelected.size() < kPassCount) mSelected.insert(card);
		HeartsSound::instance()->play(HeartsSound::Select);
		updateHand();
		updateCenter();
		return;
	}
	if (!mView.myTurn() || !mView.playable.contains(card)) return;
	mPending = true;
	ui->handWidget->setCards(mView.hand, mView.playable, QSet<int>(), QSet<int>(), false);
	emit playCard(card);
}

void HeartsTable::playSounds(const TableView &view, bool turnArrived)
{
	int best = -1;
	auto pick = [&best](HeartsSound::Effect e, int priority) {
		if (priority > (best >> 8)) best = (priority << 8) | e;
	};
	for (const Event &e : view.events) {
		switch (e.type) {
		case Event::GameWon:         pick(e.seat == view.me ? HeartsSound::Win : HeartsSound::Lose, 9); break;
		case Event::MoonShot:        pick(HeartsSound::Moon, 8); break;
		case Event::HeartsBroken:    pick(HeartsSound::Broken, 6); break;
		case Event::Played:          pick(e.card == kQueenOfSpades ? HeartsSound::Queen : HeartsSound::Play,
		                                  e.card == kQueenOfSpades ? 7 : 3); break;
		case Event::TrickWon:        pick(HeartsSound::Trick, 4); break;
		case Event::PassesExchanged:
		case Event::HandStarted:     pick(HeartsSound::Shuffle, 5); break;
		default: break;
		}
	}
	HeartsSound *sound = HeartsSound::instance();
	if (best >= 0) sound->play(static_cast<HeartsSound::Effect>(best & 0xff));
	if (turnArrived) {
		QPointer<HeartsTable> self(this);
		QTimer::singleShot(best >= 0 ? 350 : 0, this, [self, sound] {
			if (self && !self->mEnded && self->mView.myTurn()) sound->play(HeartsSound::Turn);
		});
	}
}

void HeartsTable::openAppearance()
{
	playingcards::CardAppearanceDialog dlg(this);
	if (dlg.exec() != QDialog::Accepted) return;
	Cards::saveStyle();
	// Everything is painted from the shared style: just repaint.
	for (QWidget *w : findChildren<QWidget *>()) w->update();
	ui->felt->update();
}

void HeartsTable::setEnded(const QString &reason)
{
	mEnded = true;
	mCountdown.stop();
	ui->progressTurn->hide();
	ui->btnPass->setEnabled(false);
	ui->btnNextHand->setEnabled(false);
	updateHand();
	ui->labelTurn->setText(reason);
	addLog(reason);
}

} // namespace hearts
