/*******************************************************************************
 * games/tilerummy/TileTable.cpp                                               *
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

#include "TileTable.h"
#include "ui_TileTable.h"

#include "TileSound.h"
#include "TileWidgets.h"

#include "core/GameAvatar.h"

#include <QApplication>
#include <QPointer>

#include <algorithm>

namespace tilerummy {

namespace {
constexpr int kTurnMs = 90000;   // must match TileGame
constexpr int kDraftMs = 250;    // the others see your arrangement this often
}

TileTable::TileTable(QWidget *parent)
    : QWidget(parent), ui(new Ui::TileTable)
{
	ui->setupUi(this);
	mOpponents = { ui->opp1, ui->opp2, ui->opp3 };
	ui->centerStack->setCurrentWidget(ui->pageBoard);

	TileSound *sound = TileSound::instance();
	connect(ui->arena, &TileArena::changed, this, &TileTable::arenaChanged);
	connect(ui->arena, &TileArena::picked, this, [sound] { sound->play(TileSound::Pick); });
	connect(ui->arena, &TileArena::dropped, this, [this, sound](bool) {
		sound->play(TileSound::Place);
		refreshActions();
	});
	connect(ui->btnDone, &QPushButton::clicked, this, &TileTable::done);
	connect(ui->btnUndo, &QPushButton::clicked, this, [this] { ui->arena->resetTurn(); });
	connect(ui->btnSort777, &QPushButton::clicked, this, [this] { ui->arena->sortRack(false); });
	connect(ui->btnSort789, &QPushButton::clicked, this, [this] { ui->arena->sortRack(true); });
	connect(ui->btnNextRound, &QPushButton::clicked, this, [this] {
		ui->btnNextRound->setEnabled(false);
		emit nextRound();
	});

	ui->btnSound->setChecked(sound->enabled());
	ui->btnSound->setText(sound->enabled() ? tr("Sound on") : tr("Sound off"));
	connect(ui->btnSound, &QPushButton::toggled, this, [this, sound](bool on) {
		sound->setEnabled(on);
		ui->btnSound->setText(on ? tr("Sound on") : tr("Sound off"));
		if (on) sound->play(TileSound::Place);
	});

	mDraftTimer.setSingleShot(true);
	mDraftTimer.setInterval(kDraftMs);
	connect(&mDraftTimer, &QTimer::timeout, this, [this] {
		if (mView.myTurn() && !mPending && !mEnded) emit draftTable(mView.turnId, ui->arena->cells());
	});
	mClock.setInterval(250);
	connect(&mClock, &QTimer::timeout, this, &TileTable::updateClock);

	ui->labelTurn->setText(tr("Waiting for the host to shuffle the tiles…"));
	for (TileOpponent *o : mOpponents) o->clearPlayer();
	refreshActions();
}

TileTable::~TileTable()
{
	delete ui;
}

QString TileTable::nameOf(int seat) const
{
	if (seat == mView.me) return tr("You");
	return seat >= 0 && seat < mView.players.size() ? mView.players.at(seat).name : QString();
}

QPixmap TileTable::avatarFor(const PlayerView &player)
{
	const QString key = player.bot ? QString() : player.gxsId;
	auto it = mAvatars.find(key);
	if (it == mAvatars.end()) it = mAvatars.insert(key, GameAvatar::forId(key, 96));
	return it.value();
}

void TileTable::addLog(const QString &text, bool strong)
{
	auto *item = new QListWidgetItem(text);
	if (strong) {
		QFont f = item->font();
		f.setBold(true);
		item->setFont(f);
		item->setForeground(QColor(255, 206, 84));
	}
	ui->listLog->addItem(item);
	while (ui->listLog->count() > 300) delete ui->listLog->takeItem(0);
	ui->listLog->scrollToBottom();
}

void TileTable::setView(const TableView &view, bool isHost)
{
	if (!view.valid || mEnded) return;
	const bool newTurn = view.turnId != mShownTurn;
	const bool turnArrived = view.myTurn() && newTurn;
	mView = view;
	mHost = isHost;
	mPending = false;

	for (const Event &e : view.events) {
		const QString text = eventText(e, view);
		if (!text.isEmpty())
			addLog(text, e.type == Event::RoundStarted || e.type == Event::RoundWon || e.type == Event::Blocked);
	}

	QSet<int> last;
	for (int t : view.lastPlaced) last.insert(t);
	std::vector<int> cells;
	for (int c : view.cells) cells.push_back(c);
	ui->arena->setState(cells, view.rack, view.myTurn(), view.myTurn() && !mEnded, view.melded(), newTurn, last);
	if (newTurn) mError.clear();
	if (view.error != MoveOk && view.myTurn()) {
		mError = moveError(view.error);
		TileSound::instance()->play(TileSound::Invalid);
	}
	mShownTurn = view.turnId;

	mDeadlineMs = view.deadlineMs;
	mDeadlineClock.restart();
	refreshPlayers();
	refreshInfo();
	refreshResult();
	refreshActions();
	updateClock();
	if (mDeadlineMs > 0) mClock.start(); else mClock.stop();

	playSounds(view, turnArrived);
	if (turnArrived) QApplication::alert(window(), 0);
}

void TileTable::setDraft(int turnId, const std::vector<int> &cells)
{
	if (mEnded || turnId != mView.turnId || mView.myTurn()) return;
	ui->arena->setDraft(cells);
}

void TileTable::arenaChanged()
{
	mError.clear();
	refreshActions();
	if (mView.myTurn() && !mPending && !mEnded && !mDraftTimer.isActive()) mDraftTimer.start();
}

void TileTable::done()
{
	if (!mView.myTurn() || mPending || mEnded) return;
	mPending = true;
	mDraftTimer.stop();
	if (ui->arena->cells() == ui->arena->baseCells()) {
		emit drawTile(mView.turnId);
	} else {
		emit playTable(mView.turnId, ui->arena->cells());
	}
	ui->arena->setEditable(false);
	refreshActions();
}

void TileTable::refreshActions()
{
	const bool active = mView.valid && mView.myTurn() && !mPending && !mEnded;
	const bool changed = ui->arena->cells() != ui->arena->baseCells();
	ui->btnUndo->setEnabled(active && changed);
	QString info;
	if (!active) {
		ui->btnDone->setEnabled(false);
		ui->btnDone->setText(tr("Draw"));
	} else if (!changed) {
		ui->btnDone->setEnabled(true);
		ui->btnDone->setText(mView.pool > 0 ? tr("Draw a tile") : tr("Pass"));
		info = mView.melded()
		        ? tr("Play tiles from your rack – or draw.")
		        : tr("First play: sets of your own tiles worth %1 points or more.").arg(kInitialMeld);
	} else {
		int points = 0, played = 0;
		const MoveResult r = checkTable(ui->arena->baseCells(), ui->arena->cells(), ui->arena->rackTiles(),
		                                mView.melded(), &points, &played);
		ui->btnDone->setEnabled(r == MoveOk);
		ui->btnDone->setText(tr("Done"));
		if (r == MoveOk)
			info = mView.melded() ? tr("Looks good – press <b>Done</b>.")
			                      : tr("First play: <b>%1</b> points – press <b>Done</b>.").arg(points);
		else if (!mView.melded() && (r == InitialTooLow || r == InvalidSets))
			info = QStringLiteral("<span style='color:#ffb03b'>%1</span>")
			       .arg(tr("First play: %1 / %2 points").arg(points).arg(kInitialMeld)
			            + (r == InvalidSets ? QStringLiteral(" – ") + moveError(r) : QString()));
		else
			info = QStringLiteral("<span style='color:#ffb03b'>%1</span>").arg(moveError(r).toHtmlEscaped());
	}
	if (!mError.isEmpty()) info = QStringLiteral("<span style='color:#ff6b5e'>%1</span>").arg(mError.toHtmlEscaped());
	ui->labelInfo->setText(info);

	QString turn;
	if (!mView.valid) turn = tr("Waiting for the host to shuffle the tiles…");
	else if (mEnded) turn = ui->labelTurn->text();
	else if (mView.myTurn()) turn = mPending ? tr("…") : tr("Your turn");
	else if (mView.playing()) turn = tr("%1 is playing…").arg(nameOf(mView.turn));
	else turn = tr("Round over");
	ui->labelTurn->setText(turn);
}

void TileTable::refreshPlayers()
{
	const int n = mView.players.size();
	const double clock = mDeadlineMs > 0 ? double(std::max<qint64>(0, mDeadlineMs - mDeadlineClock.elapsed())) / kTurnMs : -1;
	for (int i = 0; i < mOpponents.size(); ++i) {
		const int seat = (mView.me + 1 + i) % std::max(1, n);
		if (i >= n - 1) { mOpponents[i]->clearPlayer(); mOpponents[i]->hide(); continue; }
		const PlayerView &p = mView.players.at(seat);
		const bool turn = mView.playing() && mView.turn == seat;
		mOpponents[i]->show();
		mOpponents[i]->setPlayer(p.name, avatarFor(p), p.tiles, p.score, p.melded, turn, turn ? clock : -1,
		                         p.connected || p.bot);
	}
}

void TileTable::refreshInfo()
{
	if (!mView.valid) return;
	ui->labelRound->setText(QString::number(mView.round));
	ui->labelPool->setText(tr("%n tile(s)", "", mView.pool));
	ui->labelScore->setText(QString::number(mView.players.at(mView.me).score));
}

void TileTable::refreshResult()
{
	const bool over = mView.phase == Engine::RoundOver;
	ui->centerStack->setCurrentWidget(over ? ui->pageResult : ui->pageBoard);
	if (!over) return;
	const int w = mView.winner;
	if (mView.blocked)
		ui->labelResultTitle->setText(w == mView.me ? tr("Nobody can play – you have the lowest rack!")
		                                            : tr("Nobody can play – %1 has the lowest rack").arg(nameOf(w)));
	else
		ui->labelResultTitle->setText(w == mView.me ? tr("Rummy! You won the round!") : tr("%1 won the round").arg(nameOf(w)));
	QString html = QStringLiteral("<table cellspacing='8' align='center'><tr><th align='left'>%1</th><th>%2</th><th>%3</th><th>%4</th></tr>")
	        .arg(tr("Player"), tr("Tiles left"), tr("Round"), tr("Total"));
	QVector<int> order;
	for (int i = 0; i < mView.players.size(); ++i) order << i;
	std::sort(order.begin(), order.end(), [this](int a, int b) { return mView.players[a].score > mView.players[b].score; });
	for (int s : order) {
		const PlayerView &p = mView.players.at(s);
		html += QStringLiteral("<tr><td>%1</td><td align='center'>%2</td><td align='right'>%3</td><td align='right'><b>%4</b></td></tr>")
		        .arg((s == mView.me ? tr("You") : p.name).toHtmlEscaped())
		        .arg(p.tiles)
		        .arg(p.roundScore > 0 ? QStringLiteral("+%1").arg(p.roundScore) : QString::number(p.roundScore))
		        .arg(p.score);
	}
	html += QStringLiteral("</table>");
	ui->labelResultTable->setText(html);
	ui->btnNextRound->setVisible(mHost);
	ui->btnNextRound->setEnabled(mHost && !mEnded);
}

void TileTable::updateClock()
{
	const int left = int(std::max<qint64>(0, mDeadlineMs - mDeadlineClock.elapsed()));
	const int secs = (left + 999) / 1000;
	if (mView.playing() && mDeadlineMs > 0) {
		ui->labelTime->setText(QStringLiteral("%1:%2").arg(secs / 60).arg(secs % 60, 2, 10, QLatin1Char('0')));
		if (mView.myTurn() && !mPending && !mEnded) {
			ui->labelTurn->setText(tr("Your turn – %1 s").arg(secs));
			ui->labelTurn->setStyleSheet(secs <= 10 ? QStringLiteral("color: #ff6b5e;") : QString());
		}
	} else {
		ui->labelTime->setText(QStringLiteral("–"));
		ui->labelTurn->setStyleSheet(QString());
	}
	if (mView.phase == Engine::RoundOver && !mEnded)
		ui->labelResultInfo->setText(left > 0 ? tr("The next round starts in %1 s.").arg(secs)
		                                      : tr("Waiting for the next round…"));
	refreshPlayers();
	if (left <= 0) mClock.stop();
}

void TileTable::playSounds(const TableView &view, bool turnArrived)
{
	int best = -1;
	auto pick = [&best](TileSound::Effect e, int priority) {
		if (priority > (best >> 8)) best = (priority << 8) | e;
	};
	for (const Event &e : view.events) {
		switch (e.type) {
		case Event::RoundWon:
		case Event::Blocked: pick(e.seat == view.me ? TileSound::Win : TileSound::Lose, 9); break;
		case Event::Penalty: pick(TileSound::Penalty, 7); break;
		case Event::RoundStarted: pick(TileSound::Shuffle, 6); break;
		case Event::Played: if (e.seat != view.me) pick(TileSound::Play, 5); else pick(TileSound::Play, 4); break;
		case Event::Drew: pick(TileSound::Draw, 3); break;
		default: break;
		}
	}
	TileSound *sound = TileSound::instance();
	if (best >= 0) sound->play(static_cast<TileSound::Effect>(best & 0xff));
	if (turnArrived) {
		QPointer<TileTable> self(this);
		QTimer::singleShot(best >= 0 ? 450 : 0, this, [self, sound] {
			if (self && !self->mEnded && self->mView.myTurn()) sound->play(TileSound::Turn);
		});
	}
}

void TileTable::setEnded(const QString &reason)
{
	mEnded = true;
	mClock.stop();
	mDraftTimer.stop();
	ui->arena->setEditable(false);
	ui->btnNextRound->setEnabled(false);
	refreshActions();
	ui->labelTurn->setText(reason);
	addLog(reason, true);
}

} // namespace tilerummy
