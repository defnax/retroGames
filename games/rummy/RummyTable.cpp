/*******************************************************************************
 * games/rummy/RummyTable.cpp                                                  *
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

#include "RummyTable.h"
#include "ui_RummyTable.h"

#include "RummySound.h"
#include "RummyWidgets.h"

#include "core/GameAvatar.h"
#include "games/common/CardAppearanceDialog.h"
#include "games/common/PlayingCards.h"
#include "gui/settings/rsharesettings.h"

#include <QApplication>
#include <QPointer>

#include <algorithm>

namespace rummy {

namespace pc = playingcards;

RummyTable::RummyTable(QWidget *parent)
    : QWidget(parent), ui(new Ui::RummyTable)
{
	ui->setupUi(this);
	pc::loadStyle();
	ui->opponentTop->setSide(pc::PlayerPlate::Top);
	ui->opponentLeft->setSide(pc::PlayerPlate::Left);
	ui->opponentRight->setSide(pc::PlayerPlate::Right);
	ui->progressTurn->hide();
	mSortByRank = Settings->valueFromGroup(QStringLiteral("RetroGames"), QStringLiteral("RummySortByRank"), false).toBool();
	ui->btnSort->setText(mSortByRank ? tr("Sort by suit") : tr("Sort by rank"));

	connect(ui->handFan, &pc::CardFan::cardClicked, this, &RummyTable::cardClicked);
	connect(ui->handFan, &pc::CardFan::cardDoubleClicked, this, &RummyTable::tryDiscard);
	connect(ui->piles, &RummyPiles::stockClicked, this, [this] {
		if (mPending || mEnded || !mView.mustDraw()) return;
		lock();
		emit drawCard(false);
	});
	connect(ui->piles, &RummyPiles::discardClicked, this, [this] {
		if (mPending || mEnded) return;
		if (mView.mustDraw() && mView.top >= 0) { lock(); emit drawCard(true); return; }
		if (mSelected.size() == 1) tryDiscard(*mSelected.begin());
	});
	connect(ui->meldArea, &MeldArea::meldClicked, this, [this](int meld) {
		if (mPending || mEnded || !mView.canPlay() || mSelected.size() != 1) return;
		const int card = *mSelected.begin();
		if (!mView.fits(card, meld)) return;
		lock();
		emit layOff(card, meld);
	});
	connect(ui->btnMeld, &QPushButton::clicked, this, [this] {
		if (mPending || mEnded || !mView.canPlay()) return;
		QVector<int> cards;
		for (int c : mSelected) cards.push_back(c);
		lock();
		emit meldCards(cards);
	});
	connect(ui->btnDiscard, &QPushButton::clicked, this, [this] {
		if (mSelected.size() == 1) tryDiscard(*mSelected.begin());
	});
	connect(ui->btnSort, &QPushButton::clicked, this, [this] {
		mSortByRank = !mSortByRank;
		Settings->setValueToGroup(QStringLiteral("RetroGames"), QStringLiteral("RummySortByRank"), mSortByRank);
		ui->btnSort->setText(mSortByRank ? tr("Sort by suit") : tr("Sort by rank"));
		refresh();
	});
	connect(ui->btnNextRound, &QPushButton::clicked, this, [this] {
		ui->btnNextRound->setEnabled(false);
		emit nextRound();
	});
	connect(ui->btnAppearance, &QPushButton::clicked, this, [this] {
		pc::CardAppearanceDialog dlg(this);
		if (dlg.exec() != QDialog::Accepted) return;
		pc::saveStyle();
		for (QWidget *w : findChildren<QWidget *>()) w->update();
	});

	RummySound *sound = RummySound::instance();
	ui->btnSound->setChecked(sound->enabled());
	ui->btnSound->setText(sound->enabled() ? tr("Sound on") : tr("Sound off"));
	connect(ui->btnSound, &QPushButton::toggled, this, [this, sound](bool on) {
		sound->setEnabled(on);
		ui->btnSound->setText(on ? tr("Sound on") : tr("Sound off"));
		if (on) sound->play(RummySound::Discard);
	});

	mCountdown.setInterval(200);
	connect(&mCountdown, &QTimer::timeout, this, &RummyTable::updateCountdown);
	ui->labelHint->setText(tr("Waiting for the host to deal the cards…"));
	ui->btnMeld->setEnabled(false);
	ui->btnDiscard->setEnabled(false);
}

RummyTable::~RummyTable()
{
	delete ui;
}

QString RummyTable::nameOf(int seat) const
{
	if (seat == mView.me) return tr("You");
	return seat >= 0 && seat < mView.players.size() ? mView.players.at(seat).name : QString();
}

QPixmap RummyTable::avatarFor(const PlayerView &player)
{
	const QString key = player.bot ? QString() : player.gxsId;
	auto it = mAvatars.find(key);
	if (it == mAvatars.end()) it = mAvatars.insert(key, GameAvatar::forId(key, 80));
	return it.value();
}

void RummyTable::addLog(const QString &text)
{
	ui->listLog->addItem(text);
	while (ui->listLog->count() > 100) delete ui->listLog->takeItem(0);
	ui->listLog->scrollToBottom();
}

void RummyTable::lock()
{
	mPending = true;
	refresh();
}

bool RummyTable::canDiscard(int card) const
{
	if (!mView.canPlay() || !mView.hand.contains(card)) return false;
	return card != mView.taken || mView.hand.size() == 1;
}

QVector<int> RummyTable::sortedHand() const
{
	QVector<int> h = mView.hand;
	// Ace first: in Rummy it is mostly low.
	auto rankKey = [](int c) { return pc::rankOf(c) == 12 ? -1 : pc::rankOf(c); };
	std::sort(h.begin(), h.end(), [this, rankKey](int a, int b) {
		if (mSortByRank) {
			if (rankKey(a) != rankKey(b)) return rankKey(a) < rankKey(b);
			return pc::suitOf(a) < pc::suitOf(b);
		}
		if (pc::suitOf(a) != pc::suitOf(b)) return pc::suitOf(a) < pc::suitOf(b);
		return rankKey(a) < rankKey(b);
	});
	return h;
}

void RummyTable::setView(const TableView &view, bool isHost)
{
	if (!view.valid || mEnded) return;
	const bool turnArrived = view.myTurn() && !(mView.valid && mView.myTurn());
	if (!mView.valid || view.round != mView.round) { mAvatars.clear(); mNewCards.clear(); }

	// Badge the card(s) just drawn so the player sees what came in.
	if (mView.valid && view.turn == view.me && view.phase == Engine::Playing && mView.phase == Engine::Drawing)
		for (int c : view.hand) if (!mView.hand.contains(c)) mNewCards.insert(c);
	if (view.turn != view.me) mNewCards.clear();

	mView = view;
	mHost = isHost;
	mPending = false;
	// Keep only selected cards that are still in the hand, and only on our turn.
	QSet<int> keep;
	if (view.canPlay()) for (int c : mSelected) if (view.hand.contains(c)) keep.insert(c);
	mSelected = keep;

	for (const Event &e : view.events) {
		const QString text = eventText(e, view);
		if (!text.isEmpty()) addLog(text);
	}

	updateOpponents();
	refresh();
	updateScores();

	const PlayerView &me = view.players.at(view.me);
	ui->labelInfo->setText(tr("<b>Round %1</b><br/>First to %2 points<br/>Your score: <b>%3</b>")
	                       .arg(view.round).arg(kTargetScore).arg(me.score));

	mDeadlineMs = view.deadlineMs;
	mDeadlineClock.restart();
	ui->progressTurn->setVisible(view.myTurn() && mDeadlineMs > 0);
	if (mDeadlineMs > 0) mCountdown.start(); else mCountdown.stop();
	updateCountdown();

	playSounds(view, turnArrived);
	if (turnArrived) QApplication::alert(window(), 0);
}

void RummyTable::updateOpponents()
{
	const int n = mView.players.size();
	QVector<pc::PlayerPlate *> places;
	if (n == 2) places = { ui->opponentTop };
	else if (n == 3) places = { ui->opponentLeft, ui->opponentRight };
	else places = { ui->opponentLeft, ui->opponentTop, ui->opponentRight };
	for (pc::PlayerPlate *w : { ui->opponentTop, ui->opponentLeft, ui->opponentRight })
		if (!places.contains(w)) w->clearPlayer();
	const bool playing = mView.phase == Engine::Drawing || mView.phase == Engine::Playing;
	for (int rel = 1; rel < n && rel - 1 < places.size(); ++rel) {
		const int seat = (mView.me + rel) % n;
		const PlayerView &p = mView.players.at(seat);
		QString info = tr("%n card(s)", "", p.cards) + QStringLiteral("  ·  ") + tr("%1 pts").arg(p.score);
		if (p.bot) info += QStringLiteral("  ·  ") + tr("bot");
		places.at(rel - 1)->setPlayer(p.name, avatarFor(p), p.cards, info, playing && mView.turn == seat,
		                              p.cards == 1 && playing ? tr("1 card!") : QString(), p.connected);
	}
}

void RummyTable::refresh()
{
	const bool active = !mPending && !mEnded;
	const bool canPlay = mView.canPlay() && active;

	// Hand
	QSet<int> clickable;
	if (canPlay) for (int c : mView.hand) clickable.insert(c);
	ui->handFan->setCards(sortedHand(), clickable, mSelected, mNewCards, canPlay);

	// Piles
	const int single = mSelected.size() == 1 ? *mSelected.begin() : -1;
	ui->piles->setState(mView.stock, mView.top, mView.discards,
	                    active && mView.mustDraw(), active && mView.mustDraw() && mView.top >= 0,
	                    canPlay && single >= 0 && canDiscard(single));

	// Melds
	QVector<QVector<int>> melds;
	QVector<int> owners;
	QSet<int> targets;
	for (int i = 0; i < mView.melds.size(); ++i) {
		melds.push_back(mView.melds[i].cards);
		owners.push_back(mView.melds[i].owner);
		if (canPlay && single >= 0 && mView.fits(single, i)) targets.insert(i);
	}
	QStringList names;
	for (int s = 0; s < mView.players.size(); ++s) names << nameOf(s);
	ui->meldArea->setMelds(melds, owners, names, targets);

	// Buttons
	std::vector<int> sel(mSelected.begin(), mSelected.end());
	const bool meldOk = canPlay && makeMeld(sel, nullptr);
	ui->btnMeld->setEnabled(meldOk);
	ui->btnMeld->setText(meldOk ? tr("Meld %n card(s)", "", int(sel.size())) : tr("Meld"));
	ui->btnDiscard->setEnabled(canPlay && single >= 0 && canDiscard(single));

	// Hint
	QString hint, turn;
	if (mView.phase == Engine::Drawing || mView.phase == Engine::Playing) {
		if (mView.mustDraw()) {
			turn = tr("Your turn");
			hint = tr("Draw a card: click the deck or the discard pile");
		} else if (mView.canPlay()) {
			turn = tr("Your turn");
			if (mSelected.isEmpty())
				hint = tr("Select cards to meld or lay off – then discard one card to end your turn");
			else if (meldOk)
				hint = tr("Press “Meld” to put these cards down");
			else if (single >= 0 && !targets.isEmpty())
				hint = tr("Click a glowing meld to lay off %1, or discard it").arg(pc::cardName(single));
			else if (single >= 0)
				hint = canDiscard(single) ? tr("Discard %1 to end your turn").arg(pc::cardName(single))
				                          : tr("You cannot discard the card you just took from the pile");
			else
				hint = tr("These cards do not make a set or a run");
		} else {
			turn = tr("%1 is playing…").arg(nameOf(mView.turn));
		}
	}
	ui->labelHint->setText(hint);
	ui->labelTurn->setText(turn);
}

void RummyTable::updateScores()
{
	const bool over = mView.phase == Engine::RoundOver || mView.phase == Engine::GameOver;
	ui->centerStack->setCurrentWidget(over ? ui->pageScore : ui->pagePlay);
	if (!over) return;
	const bool game = mView.phase == Engine::GameOver;
	const int w = mView.roundWinner;
	if (game)
		ui->labelScoreTitle->setText(mView.winner == mView.me ? tr("You win the game!") : tr("%1 wins the game").arg(nameOf(mView.winner)));
	else if (w < 0)
		ui->labelScoreTitle->setText(tr("Nobody could go out"));
	else if (mView.rummy)
		ui->labelScoreTitle->setText(w == mView.me ? tr("Rummy! You went out in one turn") : tr("Rummy! %1 went out in one turn").arg(nameOf(w)));
	else
		ui->labelScoreTitle->setText(w == mView.me ? tr("You went out!") : tr("%1 went out").arg(nameOf(w)));

	QVector<int> order;
	for (int i = 0; i < mView.players.size(); ++i) order << i;
	std::sort(order.begin(), order.end(), [this](int a, int b) {
		return mView.players.at(a).score > mView.players.at(b).score;
	});
	QString html = QStringLiteral("<table cellspacing='6' align='center'><tr><th align='left'>%1</th><th>%2</th><th>%3</th><th>%4</th></tr>")
	        .arg(tr("Player"), tr("Cards left"), tr("This round"), tr("Total"));
	for (int s : order) {
		const PlayerView &p = mView.players.at(s);
		html += QStringLiteral("<tr><td>%1%2</td><td align='center'>%3</td><td align='center'>%4</td><td align='center'><b>%5</b></td></tr>")
		        .arg(s == w ? QStringLiteral("★ ") : QString(), (s == mView.me ? tr("You") : p.name).toHtmlEscaped())
		        .arg(p.cards)
		        .arg(p.lastRound > 0 ? QStringLiteral("+%1").arg(p.lastRound) : QStringLiteral("–"))
		        .arg(p.score);
	}
	html += QStringLiteral("</table>");
	if (!game) html += tr("<br/>First to %1 points wins. Cards left count against the others: ace 1, faces 10.").arg(kTargetScore);
	ui->labelScoreTable->setText(html);
	ui->btnNextRound->setVisible(mHost);
	ui->btnNextRound->setEnabled(mHost && !mEnded);
	ui->btnNextRound->setText(game ? tr("New game") : tr("Next round"));
}

void RummyTable::updateCountdown()
{
	const int left = int(std::max<qint64>(0, mDeadlineMs - mDeadlineClock.elapsed()));
	if (mView.phase == Engine::Drawing || mView.phase == Engine::Playing) {
		ui->progressTurn->setMaximum(45000);
		ui->progressTurn->setValue(std::min(left, 45000));
		ui->labelNextInfo->clear();
	} else if (mView.phase == Engine::RoundOver) {
		ui->labelNextInfo->setText(left > 0 ? tr("Next round in %1 s").arg((left + 999) / 1000)
		                                    : (mHost ? QString() : tr("Waiting for the host…")));
	} else if (mView.phase == Engine::GameOver) {
		ui->labelNextInfo->setText(mHost ? QString() : tr("Waiting for the host to start a new game…"));
	}
	if (left <= 0) mCountdown.stop();
}

void RummyTable::cardClicked(int card)
{
	if (mPending || mEnded || !mView.canPlay()) return;
	if (mSelected.contains(card)) mSelected.remove(card);
	else mSelected.insert(card);
	RummySound::instance()->play(RummySound::Select);
	refresh();
}

void RummyTable::tryDiscard(int card)
{
	if (mPending || mEnded || !canDiscard(card)) return;
	mSelected.clear();
	lock();
	emit discardCard(card);
}

void RummyTable::playSounds(const TableView &view, bool turnArrived)
{
	int best = -1;
	auto pick = [&best](RummySound::Effect e, int priority) {
		if (priority > (best >> 8)) best = (priority << 8) | e;
	};
	for (const Event &e : view.events) {
		switch (e.type) {
		case Event::GameWon:      pick(e.seat == view.me ? RummySound::Win : RummySound::Lose, 9); break;
		case Event::WentOut:      pick(e.card ? RummySound::Rummy : (e.seat == view.me ? RummySound::Win : RummySound::Lose), 8); break;
		case Event::Melded:       pick(RummySound::Meld, 6); break;
		case Event::LaidOff:      pick(RummySound::LayOff, 5); break;
		case Event::Discarded:    pick(RummySound::Discard, 4); break;
		case Event::DrewStock:
		case Event::DrewDiscard:  pick(RummySound::Draw, 3); break;
		case Event::RoundStarted:
		case Event::Reshuffled:   pick(RummySound::Shuffle, 2); break;
		default: break;
		}
	}
	RummySound *sound = RummySound::instance();
	if (best >= 0) sound->play(static_cast<RummySound::Effect>(best & 0xff));
	if (turnArrived) {
		QPointer<RummyTable> self(this);
		QTimer::singleShot(best >= 0 ? 350 : 0, this, [self, sound] {
			if (self && !self->mEnded && self->mView.myTurn()) sound->play(RummySound::Turn);
		});
	}
}

void RummyTable::setEnded(const QString &reason)
{
	mEnded = true;
	mCountdown.stop();
	ui->progressTurn->hide();
	ui->btnNextRound->setEnabled(false);
	refresh();
	ui->labelTurn->setText(reason);
	addLog(reason);
}

} // namespace rummy
