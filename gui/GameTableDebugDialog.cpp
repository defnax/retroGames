/*******************************************************************************
 * gui/GameTableDebugDialog.cpp                                                *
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

#include "gui/GameTableDebugDialog.h"
#include "ui_GameTableDebugDialog.h"

#include "core/GameModule.h"
#include "core/GameSession.h"
#include "core/GameTunnelService.h"

#include <QApplication>
#include <QClipboard>
#include <QDateTime>
#include <QFile>
#include <QFileDialog>
#include <QFontDatabase>
#include <QHeaderView>
#include <QJsonDocument>
#include <QMessageBox>
#include <QScrollBar>
#include <QTextStream>

#include <algorithm>

namespace {
constexpr int kMaxRows = 4000;
enum Column { ColTime, ColWhat, ColPeer, ColTunnel, ColMessage, ColBytes, ColNote };
const int kProblemRole = Qt::UserRole + 1;
const int kStateRole = Qt::UserRole + 2;

bool isStateEntry(const GameDebugEntry &e)
{
	return e.kind == GameDebugEntry::Note && e.message == QLatin1String("state");
}

QString kindText(GameSeat::Kind kind)
{
	switch (kind) {
	case GameSeat::Local: return QObject::tr("this computer");
	case GameSeat::Remote: return QObject::tr("remote player");
	case GameSeat::Bot: return QObject::tr("bot");
	}
	return QString();
}

QString tunnelStatus(const RsGxsTunnelId &tunnel)
{
	if (tunnel.isNull()) return QString();
	RsGxsTunnelService::GxsTunnelInfo info;
	if (!GameTunnelService::instance().tunnelInfo(tunnel, info)) return QObject::tr("gone");
	QString text = GameDebug::statusText(info.tunnel_status);
	if (info.pending_data_packets > 0)
		text += QObject::tr(", %n not acknowledged", "", int(info.pending_data_packets));
	return text;
}

QString phaseText(GameSession::Phase p)
{
	switch (p) {
	case GameSession::Waiting: return QObject::tr("waiting room");
	case GameSession::Playing: return QObject::tr("playing");
	case GameSession::Ended: return QObject::tr("ended");
	}
	return QString();
}
}

GameTableDebugDialog::GameTableDebugDialog(GameSession *session, QWidget *parent)
    : QDialog(parent), ui(new Ui::GameTableDebugDialog), mSession(session),
      mTable(GameDebug::shortTable(session->sessionId()))
{
	ui->setupUi(this);
	setWindowFlags(windowFlags() | Qt::Window | Qt::WindowMinMaxButtonsHint);
	setWindowTitle(tr("%1 – Debug").arg(session->title()));
	ui->editState->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
	ui->treeEvents->header()->setStretchLastSection(true);
	ui->treeSeats->header()->setStretchLastSection(true);

	// Entries of this table from the traffic log, plus the states this seat
	// showed, in time order.
	QVector<GameDebugEntry> entries;
	for (const GameDebugEntry &e : GameDebug::instance().entries())
		if (belongsToTable(e)) entries.append(e);
	entries += session->stateLog();
	std::stable_sort(entries.begin(), entries.end(),
	                 [](const GameDebugEntry &a, const GameDebugEntry &b) { return a.msecs < b.msecs; });
	for (const GameDebugEntry &e : entries) addEntry(e);
	for (int c = 0; c < ColNote; ++c) ui->treeEvents->resizeColumnToContents(c);
	ui->treeEvents->scrollToBottom();

	auto append = [this](const GameDebugEntry &e) {
		QScrollBar *bar = ui->treeEvents->verticalScrollBar();
		const bool atEnd = bar->value() == bar->maximum();
		addEntry(e);
		if (atEnd) ui->treeEvents->scrollToBottom();
	};
	connect(&GameDebug::instance(), &GameDebug::added, this, [this, append](const GameDebugEntry &e) {
		if (belongsToTable(e)) append(e);
	});
	connect(session, &GameSession::stateLogged, this, [this, append](const GameDebugEntry &e) {
		append(e);
		refreshHeader();
		refreshState();
	});
	connect(session, &GameSession::changed, this, &GameTableDebugDialog::refreshHeader);
	connect(ui->checkProblems, &QCheckBox::toggled, this, &GameTableDebugDialog::applyFilterAll);
	connect(ui->checkStates, &QCheckBox::toggled, this, &GameTableDebugDialog::applyFilterAll);
	connect(ui->btnCopyState, &QPushButton::clicked, this, [this] {
		QApplication::clipboard()->setText(ui->editState->toPlainText());
	});
	connect(ui->btnCopyReport, &QPushButton::clicked, this, [this] {
		QApplication::clipboard()->setText(report());
	});
	connect(ui->btnSaveReport, &QPushButton::clicked, this, &GameTableDebugDialog::saveReport);

	// Tunnel status and seat connections change without a signal.
	mRefresh.setInterval(1000);
	connect(&mRefresh, &QTimer::timeout, this, [this] {
		if (ui->tabs->currentWidget() == ui->tabSeats) refreshSeats();
	});
	connect(ui->tabs, &QTabWidget::currentChanged, this, &GameTableDebugDialog::refreshSeats);
	mRefresh.start();

	refreshHeader();
	refreshState();
	refreshSeats();
}

GameTableDebugDialog::~GameTableDebugDialog()
{
	delete ui;
}

bool GameTableDebugDialog::belongsToTable(const GameDebugEntry &e) const
{
	if (e.table == mTable) return true;
	// Tunnel status changes carry no table: keep those of our tunnels.
	if (!e.table.isEmpty() || e.tunnel.isEmpty() || !mSession) return false;
	if (GameDebug::shortTunnel(mSession->hostTunnel()) == e.tunnel) return true;
	for (const GameSession::SeatRecord &r : mSession->seatRecords())
		if (GameDebug::shortTunnel(r.tunnel) == e.tunnel) return true;
	return false;
}

void GameTableDebugDialog::addEntry(const GameDebugEntry &e)
{
	auto *item = new QTreeWidgetItem;
	const bool state = isStateEntry(e);
	item->setText(ColTime, QDateTime::fromMSecsSinceEpoch(e.msecs).toString(QStringLiteral("HH:mm:ss.zzz")));
	item->setText(ColWhat, state ? tr("State") : GameDebug::kindText(e.kind));
	item->setText(ColPeer, e.peer);
	item->setText(ColTunnel, e.tunnel);
	item->setText(ColMessage, e.message);
	item->setText(ColBytes, e.bytes > 0 ? QString::number(e.bytes) : QString());
	item->setText(ColNote, e.note);
	item->setData(0, kProblemRole, e.problem);
	item->setData(0, kStateRole, state);
	QColor color;
	if (e.problem) color = QColor(200, 40, 40);
	else if (state) color = QColor(120, 60, 160);
	else if (e.kind == GameDebugEntry::In) color = QColor(20, 120, 40);
	else if (e.kind == GameDebugEntry::Out) color = QColor(30, 80, 170);
	else if (e.kind == GameDebugEntry::Status) color = QColor(150, 100, 0);
	if (color.isValid()) for (int c = 0; c <= ColNote; ++c) item->setForeground(c, color);
	ui->treeEvents->addTopLevelItem(item);
	applyFilter(item);
	while (ui->treeEvents->topLevelItemCount() > kMaxRows) delete ui->treeEvents->takeTopLevelItem(0);
}

void GameTableDebugDialog::applyFilter(QTreeWidgetItem *item) const
{
	bool show = !ui->checkProblems->isChecked() || item->data(0, kProblemRole).toBool();
	if (!ui->checkStates->isChecked() && item->data(0, kStateRole).toBool()) show = false;
	item->setHidden(!show);
}

void GameTableDebugDialog::applyFilterAll()
{
	for (int i = 0; i < ui->treeEvents->topLevelItemCount(); ++i) applyFilter(ui->treeEvents->topLevelItem(i));
}

QString GameTableDebugDialog::gameName() const
{
	if (!mSession) return QString();
	const GameModule *module = mSession->module();
	if (!module) return mSession->gameId();
	return tr("%1 (%2, protocol %3)").arg(module->name(), module->id()).arg(module->protocolVersion());
}

QString GameTableDebugDialog::roleText() const
{
	if (!mSession) return QString();
	const QString seat = tr("seat %1").arg(mSession->localSeat() + 1);
	QString text = mSession->isHost()
	        ? tr("host (%1), %2").arg(GameDebug::peerText(mSession->ownId()), seat)
	        : tr("guest of %1 as %2, %3").arg(GameDebug::peerText(mSession->hostId()),
	                                         GameDebug::peerText(mSession->ownId()), seat);
	text += QStringLiteral(" – ") + phaseText(mSession->phase());
	if (!mSession->isHost())
		text += tr(" – tunnel to the host %1: %2").arg(GameDebug::shortTunnel(mSession->hostTunnel()),
		                                              tunnelStatus(mSession->hostTunnel()));
	return text;
}

QString GameTableDebugDialog::stateLine() const
{
	GameInstance *game = mSession ? mSession->gameInstance() : nullptr;
	const QJsonObject state = game ? game->debugState() : QJsonObject();
	if (state.isEmpty()) return tr("no game state yet");
	return tr("seq %1 · hash %2")
	        .arg(qint64(state.value(QStringLiteral("seq")).toDouble()))
	        .arg(GameDebug::stateHash(GameDebug::sharedState(state, game->debugPrivateKeys())));
}

void GameTableDebugDialog::refreshHeader()
{
	if (!mSession) return;
	ui->labelGame->setText(gameName());
	ui->labelTable->setText(mSession->sessionId());
	ui->labelRole->setText(roleText());
	ui->labelState->setText(stateLine());
}

void GameTableDebugDialog::refreshState()
{
	GameInstance *game = mSession ? mSession->gameInstance() : nullptr;
	const QJsonObject state = game ? game->debugState() : QJsonObject();
	const QString text = state.isEmpty()
	        ? tr("No game state yet: the game has not started, or this seat has not received a state from the host.")
	        : QString::fromUtf8(QJsonDocument(state).toJson(QJsonDocument::Indented));
	if (text != ui->editState->toPlainText()) ui->editState->setPlainText(text);
}

void GameTableDebugDialog::refreshSeats()
{
	if (!mSession) return;
	refreshHeader();
	ui->treeSeats->clear();
	const QVector<GameSession::SeatRecord> &seats = mSession->seatRecords();
	for (int i = 0; i < seats.size(); ++i) {
		const GameSession::SeatRecord &r = seats[i];
		auto *item = new QTreeWidgetItem(ui->treeSeats);
		item->setText(0, i == mSession->localSeat() ? tr("%1 (we)").arg(i + 1) : QString::number(i + 1));
		item->setText(1, r.seat.name);
		item->setText(2, kindText(r.seat.kind));
		item->setText(3, r.seat.kind == GameSeat::Bot ? GameDebug::peerText(r.reservedFor)
		                                               : r.seat.gxsId.left(16));
		item->setToolTip(3, r.seat.gxsId);
		item->setText(4, mSession->seatStateText(r));
		if (mSession->isHost() && !r.tunnel.isNull()) {
			item->setText(5, GameDebug::shortTunnel(r.tunnel));
			item->setText(6, tunnelStatus(r.tunnel));
		}
		item->setText(7, r.seat.connected ? tr("yes") : tr("no"));
		if (!r.seat.connected)
			for (int c = 0; c < 8; ++c) item->setForeground(c, QColor(200, 40, 40));
	}
	for (int c = 0; c < 7; ++c) ui->treeSeats->resizeColumnToContents(c);
}

QString GameTableDebugDialog::report() const
{
	QStringList lines;
	lines << QStringLiteral("RetroGames table debug report")
	      << tr("Created: %1").arg(QDateTime::currentDateTime().toString(Qt::ISODateWithMs))
	      << tr("Game: %1").arg(gameName())
	      << tr("Table: %1").arg(mSession ? mSession->sessionId() : QString())
	      << tr("We are: %1").arg(roleText())
	      << tr("State: %1").arg(stateLine())
	      << QString() << tr("Seats:");
	for (int i = 0; i < ui->treeSeats->topLevelItemCount(); ++i) {
		const QTreeWidgetItem *item = ui->treeSeats->topLevelItem(i);
		QStringList cols;
		for (int c = 0; c < 8; ++c) cols << item->text(c);
		lines << cols.join(QLatin1Char('\t'));
	}
	lines << QString() << tr("State (as shown by this seat):") << ui->editState->toPlainText()
	      << QString() << tr("Events:");
	for (int i = 0; i < ui->treeEvents->topLevelItemCount(); ++i) {
		const QTreeWidgetItem *item = ui->treeEvents->topLevelItem(i);
		QStringList cols;
		for (int c = 0; c <= ColNote; ++c) cols << item->text(c);
		lines << cols.join(QLatin1Char('\t'));
	}
	return lines.join(QLatin1Char('\n')) + QLatin1Char('\n');
}

void GameTableDebugDialog::saveReport()
{
	const QString name = QStringLiteral("retrogames-%1-%2.txt")
	        .arg(mSession ? mSession->gameId() : QStringLiteral("table"), mTable);
	const QString path = QFileDialog::getSaveFileName(this, tr("Save table debug report"), name,
	                                                  tr("Text files (*.txt)"));
	if (path.isEmpty()) return;
	QFile file(path);
	if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
		QMessageBox::warning(this, tr("Save failed"), file.errorString());
		return;
	}
	QTextStream(&file) << report();
}
