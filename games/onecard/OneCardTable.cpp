/*******************************************************************************
 * games/onecard/OneCardTable.cpp                                              *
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

#include "OneCardTable.h"
#include "ui_OneCardTable.h"

#include "OneCardColorDialog.h"
#include "OneCardSound.h"

#include "core/GameAvatar.h"
#include "OneCardWidgets.h"

#include <QApplication>
#include <QPointer>
#include <QTimer>

#include <algorithm>

namespace onecard {

OneCardTable::OneCardTable(QWidget *parent)
    : QWidget(parent), ui(new Ui::OneCardTable)
{
	ui->setupUi(this);
	ui->opponentTop->setSide(OpponentWidget::Top);
	ui->opponentLeft->setSide(OpponentWidget::Left);
	ui->opponentRight->setSide(OpponentWidget::Right);
	ui->btnPass->hide();
	ui->progressTurn->hide();

	connect(ui->handWidget, &HandWidget::cardClicked, this, &OneCardTable::cardClicked);
	connect(ui->pileWidget, &PileWidget::drawClicked, this, [this] {
		if (mPending || !mView.canDraw || mEnded) return;
		lockInput();
		emit drawCard();
	});
	connect(ui->btnDraw, &QPushButton::clicked, this, [this] {
		if (mPending || !mView.canDraw || mEnded) return;
		lockInput();
		emit drawCard();
	});
	connect(ui->btnPass, &QPushButton::clicked, this, [this] {
		if (mPending || !mView.canPass || mEnded) return;
		lockInput();
		emit passTurn();
	});
	connect(ui->btnOne, &QPushButton::clicked, this, [this] {
		if (!mView.canCallOne || mEnded) return;
		ui->btnOne->setEnabled(false);
		emit callOne();
	});
	connect(ui->btnNextRound, &QPushButton::clicked, this, [this] {
		ui->btnNextRound->setEnabled(false);
		emit nextRound();
	});
	for (OpponentWidget *w : { ui->opponentTop, ui->opponentLeft, ui->opponentRight })
		connect(w, &OpponentWidget::catchClicked, this, [this, w] {
			if (!mEnded && mSeatOf.contains(w)) emit catchPlayer(mSeatOf.value(w));
		});

	mSound = OneCardSound::instance(); // shared, never deleted (see OneCardSound.h)
	ui->btnSound->setChecked(mSound->enabled());
	ui->btnSound->setText(mSound->enabled() ? tr("Sound on") : tr("Sound off"));
	connect(ui->btnSound, &QPushButton::toggled, this, [this](bool on) {
		mSound->setEnabled(on);
		ui->btnSound->setText(on ? tr("Sound on") : tr("Sound off"));
		if (on) mSound->play(OneCardSound::Play);
	});

	mCountdown.setInterval(200);
	connect(&mCountdown, &QTimer::timeout, this, &OneCardTable::updateCountdown);

	setWaiting(tr("Waiting for the host to deal the cards…"));
}

OneCardTable::~OneCardTable()
{
	delete ui;
}

void OneCardTable::setWaiting(const QString &text)
{
	ui->labelEvent->setText(text);
	ui->labelTurn->clear();
	ui->btnDraw->setEnabled(false);
	ui->btnOne->setEnabled(false);
}

void OneCardTable::addLog(const QString &text)
{
	ui->listLog->addItem(text);
	while (ui->listLog->count() > 80) delete ui->listLog->takeItem(0);
	ui->listLog->scrollToBottom();
}

void OneCardTable::lockInput()
{
	mPending = true;
	ui->btnDraw->setEnabled(false);
	ui->btnPass->setEnabled(false);
	ui->handWidget->setCards(mView.hand, mView.playable, false, mView.drawnCard);
}

void OneCardTable::setView(const TableView &view, bool isHost)
{
	if (!view.valid || mEnded) return;
	const bool turnArrived = view.myTurn() && !(mView.valid && mView.myTurn() && mView.round == view.round);
	// Avatars of identities not loaded yet show an identicon; retry each round.
	if (view.round != mView.round) mAvatars.clear();
	mView = view;
	mHost = isHost;
	mPending = false;

	QString lastLine;
	for (const Event &e : view.events) {
		const QString text = eventText(e, view);
		if (text.isEmpty()) continue;
		addLog(text);
		if (e.type != Event::Reshuffled) lastLine = text;
	}
	if (!lastLine.isEmpty()) ui->labelEvent->setText(lastLine);

	updateOpponents();

	const bool playing = view.phase == Engine::Playing;
	ui->felt->setAccent(playing ? view.color : NoColor);
	ui->pileWidget->setState(view.top, view.color, view.direction, view.drawPile, view.canDraw);
	ui->handWidget->setCards(view.hand, view.playable, view.myTurn(), view.drawnCard);

	ui->btnDraw->setEnabled(view.canDraw);
	ui->btnDraw->setVisible(!view.canPass);
	ui->btnPass->setVisible(view.canPass);
	ui->btnPass->setEnabled(view.canPass);
	ui->btnOne->setEnabled(view.canCallOne);

	if (!playing)
		ui->labelTurn->clear();
	else if (view.myTurn())
		ui->labelTurn->setText(view.drawnCard >= 0 ? tr("Your turn – play the drawn card or keep it")
		                                           : tr("Your turn"));
	else
		ui->labelTurn->setText(tr("%1's turn").arg(view.players.value(view.turn).name));

	ui->labelInfo->setText(tr("<b>Round %1</b><br/>First to %2 points<br/>Your score: %3")
	                       .arg(view.round).arg(view.target).arg(view.players.value(view.me).score));

	mDeadlineMs = view.deadlineMs;
	mDeadlineClock.restart();
	ui->progressTurn->setVisible(playing && mDeadlineMs > 0);
	if (mDeadlineMs > 0) mCountdown.start(); else mCountdown.stop();
	updateCountdown();

	updateResult();

	playSounds(view, turnArrived);
	if (turnArrived) QApplication::alert(window(), 0);
}

void OneCardTable::playSounds(const TableView &view, bool turnArrived)
{
	// One effect per update, the most important one wins.
	int best = -1;
	auto pick = [&best](OneCardSound::Effect e, int priority) {
		if (priority > (best >> 8)) best = (priority << 8) | e;
	};
	for (const Event &e : view.events) {
		switch (e.type) {
		case Event::MatchWon:
		case Event::RoundWon:   pick(e.seat == view.me ? OneCardSound::Win : OneCardSound::Lose, 9); break;
		case Event::Caught:     pick(OneCardSound::Caught, 8); break;
		case Event::CalledOne:  pick(OneCardSound::One, 7); break;
		case Event::Penalty:    pick(OneCardSound::Penalty, 6); break;
		case Event::Played: {
			const Card c = cardFromId(e.card);
			if (c.isWild()) pick(OneCardSound::Wild, 5);
			else if (c.kind != Number) pick(OneCardSound::Action, 4);
			else pick(OneCardSound::Play, 3);
			break;
		}
		case Event::RoundStarted: pick(OneCardSound::Shuffle, 2); break;
		case Event::Reshuffled:   pick(OneCardSound::Shuffle, 2); break;
		case Event::Drew:         pick(OneCardSound::Draw, 1); break;
		default: break;
		}
	}
	if (best >= 0) mSound->play(static_cast<OneCardSound::Effect>(best & 0xff));
	if (turnArrived) {
		// After the move that handed us the turn, so both can be heard.
		QPointer<OneCardTable> self(this);
		QTimer::singleShot(best >= 0 ? 380 : 0, this, [self] {
			if (self && !self->mEnded && self->mView.myTurn()) self->mSound->play(OneCardSound::Turn);
		});
	}
}

void OneCardTable::updateOpponents()
{
	const int n = mView.players.size();
	QVector<OpponentWidget *> places;
	if (n == 2) places = { ui->opponentTop };
	else if (n == 3) places = { ui->opponentLeft, ui->opponentRight };
	else places = { ui->opponentLeft, ui->opponentTop, ui->opponentRight };

	mSeatOf.clear();
	for (OpponentWidget *w : { ui->opponentTop, ui->opponentLeft, ui->opponentRight })
		if (!places.contains(w)) w->clearPlayer();

	const bool playing = mView.phase == Engine::Playing;
	for (int rel = 1; rel < n && rel - 1 < places.size(); ++rel) {
		const int seat = (mView.me + rel) % n;
		const PlayerView &p = mView.players.at(seat);
		OpponentWidget *w = places.at(rel - 1);
		mSeatOf.insert(w, seat);
		w->setPlayer(p.name, p.cards, playing && mView.turn == seat, p.calledOne, p.score,
		             p.bot, p.connected, playing && mView.vulnerable == seat);
		w->setAvatar(avatarFor(p));
	}
}

QPixmap OneCardTable::avatarFor(const PlayerView &player)
{
	const QString key = player.bot ? QString() : player.gxsId;
	auto it = mAvatars.find(key);
	if (it == mAvatars.end()) it = mAvatars.insert(key, GameAvatar::forId(key, 72));
	return it.value();
}

void OneCardTable::updateResult()
{
	const bool over = mView.phase == Engine::RoundOver || mView.phase == Engine::MatchOver;
	ui->centerStack->setCurrentWidget(over ? ui->pageResult : ui->pagePlay);
	if (!over) return;

	const bool match = mView.phase == Engine::MatchOver;
	const int w = mView.roundWinner;
	const QString winner = w == mView.me ? tr("You") : mView.players.value(w).name;
	if (match)
		ui->labelResultTitle->setText(w == mView.me ? tr("You won the match!") : tr("%1 won the match").arg(winner));
	else
		ui->labelResultTitle->setText(w == mView.me ? tr("You won the round!") : tr("%1 won the round").arg(winner));

	QVector<int> order;
	for (int i = 0; i < mView.players.size(); ++i) order << i;
	std::sort(order.begin(), order.end(), [this](int a, int b) {
		return mView.players.at(a).score > mView.players.at(b).score;
	});
	QString html = tr("+%1 points for %2").arg(mView.roundPoints).arg(winner.toHtmlEscaped());
	html += QStringLiteral("<br/><br/><table cellspacing='4' align='center'>");
	for (int i : order) {
		const PlayerView &p = mView.players.at(i);
		const QString name = i == mView.me ? tr("You") : p.name;
		html += QStringLiteral("<tr><td align='right'>%1</td><td>&nbsp;&nbsp;<b>%2</b></td><td>&nbsp;%3</td></tr>")
		        .arg(name.toHtmlEscaped()).arg(p.score)
		        .arg(i == w ? QStringLiteral("★") : QString());
	}
	html += QStringLiteral("</table>");
	ui->labelResultText->setText(html);

	ui->btnNextRound->setVisible(mHost);
	ui->btnNextRound->setEnabled(mHost && !mEnded);
	ui->btnNextRound->setText(match ? tr("New match") : tr("Next round"));
}

void OneCardTable::updateCountdown()
{
	const int left = int(std::max<qint64>(0, mDeadlineMs - mDeadlineClock.elapsed()));
	if (mView.phase == Engine::Playing) {
		ui->progressTurn->setMaximum(30000);
		ui->progressTurn->setValue(std::min(left, 30000));
		ui->labelNextInfo->clear();
	} else if (mView.phase == Engine::RoundOver) {
		ui->labelNextInfo->setText(left > 0 ? tr("Next round starts in %1 s").arg((left + 999) / 1000)
		                                    : (mHost ? QString() : tr("Waiting for the host…")));
	} else if (mView.phase == Engine::MatchOver) {
		ui->labelNextInfo->setText(mHost ? QString() : tr("Waiting for the host to start a new match…"));
	}
	if (left <= 0) mCountdown.stop();
}

void OneCardTable::cardClicked(int cardId)
{
	if (mPending || mEnded || !mView.myTurn() || !mView.playable.contains(cardId)) return;
	int color = NoColor;
	if (cardFromId(cardId).isWild()) {
		QPointer<OneCardTable> self(this);
		const int chosen = OneCardColorDialog::chooseColor(this);
		if (!self) return;
		// The state may have moved on while the dialog was open.
		if (chosen < 0 || mPending || mEnded || !mView.myTurn() || !mView.playable.contains(cardId)) return;
		color = chosen;
	}
	lockInput();
	emit playCard(cardId, color);
}

void OneCardTable::setEnded(const QString &reason)
{
	mEnded = true;
	mCountdown.stop();
	ui->progressTurn->hide();
	ui->btnDraw->setEnabled(false);
	ui->btnPass->setEnabled(false);
	ui->btnOne->setEnabled(false);
	ui->btnNextRound->setEnabled(false);
	ui->handWidget->setCards(mView.hand, mView.playable, false, -1);
	ui->pileWidget->setState(mView.top, mView.color, mView.direction, mView.drawPile, false);
	ui->labelTurn->setText(reason);
	addLog(reason);
}

} // namespace onecard
