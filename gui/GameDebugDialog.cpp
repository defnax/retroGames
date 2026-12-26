/*******************************************************************************
 * gui/GameDebugDialog.cpp                                                     *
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

#include "gui/GameDebugDialog.h"
#include "ui_GameDebugDialog.h"

#include "core/GameManager.h"
#include "core/GameModule.h"
#include "core/GameRegistry.h"
#include "core/GameSession.h"
#include "core/GameTunnelService.h"

#include <QApplication>
#include <QClipboard>
#include <QDateTime>
#include <QHeaderView>
#include <QPointer>

namespace {
constexpr int kMaxRows = 4000;
enum Column { ColTime, ColWhat, ColPeer, ColTunnel, ColTable, ColMessage, ColBytes, ColNote };
const int kProblemRole = Qt::UserRole + 1;

QString seatStateText(GameSession::SeatState s)
{
	switch (s) {
	case GameSession::SeatHost: return QObject::tr("host");
	case GameSession::SeatInvited: return QObject::tr("invited");
	case GameSession::SeatJoined: return QObject::tr("joined");
	case GameSession::SeatDeclined: return QObject::tr("declined / no answer");
	case GameSession::SeatLeft: return QObject::tr("left");
	case GameSession::SeatBot: return QObject::tr("bot");
	}
	return QString();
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

QString tunnelStatus(const RsGxsTunnelId &tunnel)
{
	if (tunnel.isNull()) return QObject::tr("none");
	RsGxsTunnelService::GxsTunnelInfo info;
	if (!GameTunnelService::instance().tunnelInfo(tunnel, info)) return QObject::tr("gone");
	QString text = GameDebug::statusText(info.tunnel_status);
	if (info.pending_data_packets > 0)
		text += QObject::tr(", %n not acknowledged", "", int(info.pending_data_packets));
	return text;
}
}

void GameDebugDialog::showDialog(QWidget *parent)
{
	static QPointer<GameDebugDialog> dialog;
	if (!dialog) {
		dialog = new GameDebugDialog(parent ? parent->window() : nullptr);
		dialog->setAttribute(Qt::WA_DeleteOnClose);
	}
	dialog->show();
	dialog->raise();
	dialog->activateWindow();
}

GameDebugDialog::GameDebugDialog(QWidget *parent)
    : QDialog(parent), ui(new Ui::GameDebugDialog)
{
	ui->setupUi(this);
	setWindowFlags(windowFlags() | Qt::Window | Qt::WindowMinMaxButtonsHint);
	ui->treeTraffic->header()->setSectionResizeMode(ColNote, QHeaderView::Stretch);
	ui->treeTraffic->header()->setStretchLastSection(true);

	GameDebug &debug = GameDebug::instance();
	for (const GameDebugEntry &e : debug.entries()) addEntry(e);
	for (int c = 0; c < ColNote; ++c) ui->treeTraffic->resizeColumnToContents(c);
	ui->treeTraffic->scrollToBottom();
	connect(&debug, &GameDebug::added, this, [this](const GameDebugEntry &e) {
		if (ui->checkPause->isChecked()) return;
		addEntry(e);
		ui->treeTraffic->scrollToBottom();
		refreshSummary();
	});
	connect(&debug, &GameDebug::cleared, this, [this] {
		ui->treeTraffic->clear();
		mIn = mOut = mDropped = 0;
		refreshSummary();
	});
	connect(ui->btnClear, &QPushButton::clicked, this, [] { GameDebug::instance().clear(); });
	connect(ui->btnCopy, &QPushButton::clicked, this, &GameDebugDialog::copyAll);
	connect(ui->lineFilter, &QLineEdit::textChanged, this, &GameDebugDialog::applyFilterAll);
	connect(ui->checkProblems, &QCheckBox::toggled, this, &GameDebugDialog::applyFilterAll);
	connect(ui->checkPause, &QCheckBox::toggled, this, [this](bool paused) {
		if (paused) return;
		// Catch up with what happened while paused.
		ui->treeTraffic->clear();
		mIn = mOut = mDropped = 0;
		for (const GameDebugEntry &e : GameDebug::instance().entries()) addEntry(e);
		ui->treeTraffic->scrollToBottom();
		refreshSummary();
	});

	mRefresh.setInterval(1000);
	connect(&mRefresh, &QTimer::timeout, this, [this] {
		if (ui->tabs->currentWidget() == ui->tabTunnels) refreshTunnels();
		else if (ui->tabs->currentWidget() == ui->tabTables) refreshTables();
	});
	connect(ui->tabs, &QTabWidget::currentChanged, this, [this] {
		refreshTunnels();
		refreshTables();
	});
	mRefresh.start();
	refreshTunnels();
	refreshTables();
	refreshSummary();
}

GameDebugDialog::~GameDebugDialog()
{
	delete ui;
}

void GameDebugDialog::addEntry(const GameDebugEntry &e)
{
	auto *item = new QTreeWidgetItem;
	item->setText(ColTime, QDateTime::fromMSecsSinceEpoch(e.msecs).toString(QStringLiteral("HH:mm:ss.zzz")));
	item->setText(ColWhat, GameDebug::kindText(e.kind));
	item->setText(ColPeer, e.peer);
	item->setText(ColTunnel, e.tunnel);
	item->setText(ColTable, e.table);
	item->setText(ColMessage, e.message);
	item->setText(ColBytes, e.bytes > 0 ? QString::number(e.bytes) : QString());
	item->setText(ColNote, e.note);
	item->setData(0, kProblemRole, e.problem);
	QColor color;
	if (e.problem) color = QColor(200, 40, 40);
	else if (e.kind == GameDebugEntry::In) color = QColor(20, 120, 40);
	else if (e.kind == GameDebugEntry::Out) color = QColor(30, 80, 170);
	else if (e.kind == GameDebugEntry::Status) color = QColor(150, 100, 0);
	if (color.isValid()) for (int c = 0; c <= ColNote; ++c) item->setForeground(c, color);
	switch (e.kind) {
	case GameDebugEntry::In: ++mIn; break;
	case GameDebugEntry::Out: ++mOut; break;
	case GameDebugEntry::Drop: ++mDropped; break;
	default: break;
	}
	ui->treeTraffic->addTopLevelItem(item);
	applyFilter(item);
	while (ui->treeTraffic->topLevelItemCount() > kMaxRows) delete ui->treeTraffic->takeTopLevelItem(0);
}

void GameDebugDialog::applyFilter(QTreeWidgetItem *item) const
{
	const QString filter = ui->lineFilter->text().trimmed();
	bool show = !ui->checkProblems->isChecked() || item->data(0, kProblemRole).toBool();
	if (show && !filter.isEmpty()) {
		show = false;
		for (int c = 0; c <= ColNote && !show; ++c)
			if (item->text(c).contains(filter, Qt::CaseInsensitive)) show = true;
	}
	item->setHidden(!show);
}

void GameDebugDialog::applyFilterAll()
{
	for (int i = 0; i < ui->treeTraffic->topLevelItemCount(); ++i) applyFilter(ui->treeTraffic->topLevelItem(i));
}

void GameDebugDialog::refreshSummary()
{
	ui->labelSummary->setText(tr("%1 packets in, %2 out, %3 dropped").arg(mIn).arg(mOut).arg(mDropped));
}

void GameDebugDialog::refreshTunnels()
{
	std::vector<RsGxsTunnelService::GxsTunnelInfo> tunnels;
	GameTunnelService &net = GameTunnelService::instance();
	net.allTunnels(tunnels);
	ui->treeTunnels->clear();
	for (const RsGxsTunnelService::GxsTunnelInfo &t : tunnels) {
		auto *item = new QTreeWidgetItem(ui->treeTunnels);
		const int refs = net.refs(t.tunnel_id);
		item->setText(0, GameDebug::shortTunnel(t.tunnel_id));
		item->setToolTip(0, QString::fromStdString(t.tunnel_id.toStdString()));
		item->setText(1, GameDebug::peerText(t.destination_gxs_id));
		item->setText(2, GameDebug::peerText(t.source_gxs_id));
		item->setText(3, !t.client_side_services.empty() ? tr("we opened it") : tr("opened by the peer"));
		item->setText(4, GameDebug::statusText(t.tunnel_status));
		item->setText(5, refs > 0 ? tr("used %n time(s)", "", refs) : QString());
		item->setText(6, QString::number(t.pending_data_packets));
		item->setText(7, QString::number(t.total_data_packets_sent));
		item->setText(8, QString::number(t.total_data_packets_received));
		item->setText(9, QString::number(t.total_size_sent));
		item->setText(10, QString::number(t.total_size_received));
		if (refs > 0) {
			QFont f = item->font(0);
			f.setBold(true);
			for (int c = 0; c < 11; ++c) item->setFont(c, f);
		}
		if (t.tunnel_status != RsGxsTunnelService::GxsTunnelStatus::CAN_TALK || t.pending_data_packets > 0)
			for (int c = 0; c < 11; ++c) item->setForeground(c, QColor(200, 40, 40));
	}
	if (tunnels.empty()) {
		auto *item = new QTreeWidgetItem(ui->treeTunnels);
		item->setText(0, tr("no GXS tunnels"));
	}
	for (int c = 0; c < 11; ++c) ui->treeTunnels->resizeColumnToContents(c);
}

void GameDebugDialog::refreshTables()
{
	GameManager *manager = GameManager::instance();
	ui->treeTables->clear();
	if (!manager) return;
	for (GameSession *s : manager->sessions()) {
		const GameModule *module = GameRegistry::instance().find(s->gameId());
		auto *table = new QTreeWidgetItem(ui->treeTables);
		table->setText(0, QStringLiteral("%1 %2").arg(module ? module->name() : s->gameId(), GameDebug::shortTable(s->sessionId())));
		table->setToolTip(0, s->sessionId());
		if (s->isHost()) {
			table->setText(1, tr("we host (%1)").arg(GameDebug::peerText(s->ownId())));
			table->setText(2, phaseText(s->phase()));
		} else {
			table->setText(1, tr("guest of %1").arg(GameDebug::peerText(s->hostId())));
			table->setText(2, phaseText(s->phase()) + (s->phase() == GameSession::Waiting
			        ? (s->confirmedByHost() ? tr(", confirmed by the host") : tr(", NOT confirmed by the host yet")) : QString()));
			table->setText(3, GameDebug::shortTunnel(s->hostTunnel()));
			table->setText(4, tunnelStatus(s->hostTunnel()));
		}
		const QVector<GameSession::SeatRecord> &seats = s->seatRecords();
		for (int i = 0; i < seats.size(); ++i) {
			const GameSession::SeatRecord &r = seats[i];
			auto *seat = new QTreeWidgetItem(table);
			seat->setText(0, tr("Seat %1%2").arg(i + 1).arg(i == s->localSeat() ? tr(" (we)") : QString()));
			seat->setText(1, r.seat.name);
			QString state = seatStateText(r.state);
			if (!r.reservedFor.isNull()) state += tr(", kept for %1").arg(GameDebug::peerText(r.reservedFor));
			if (r.state == GameSession::SeatInvited)
				state += r.seen ? tr(", invitation arrived") : (r.tunnelUp ? tr(", tunnel up, no receipt yet") : tr(", tunnel not up"));
			seat->setText(2, state);
			if (s->isHost() && i != s->localSeat() && r.seat.kind != GameSeat::Bot) {
				seat->setText(3, GameDebug::shortTunnel(r.tunnel));
				seat->setText(4, tunnelStatus(r.tunnel));
			}
			seat->setText(5, r.seat.connected ? tr("yes") : tr("no"));
		}
	}
	for (const GameInvitation &inv : manager->invitations()) {
		const GameModule *module = GameRegistry::instance().find(inv.gameId);
		auto *item = new QTreeWidgetItem(ui->treeTables);
		item->setText(0, tr("Invitation %1 %2").arg(module ? module->name() : inv.gameId, GameDebug::shortTable(inv.sessionId)));
		item->setText(1, tr("from %1").arg(GameDebug::peerText(inv.hostId)));
		item->setText(2, tr("received %1").arg(inv.received.toString(QStringLiteral("HH:mm:ss"))));
		item->setText(3, GameDebug::shortTunnel(inv.tunnel));
		item->setText(4, tunnelStatus(inv.tunnel));
	}
	if (ui->treeTables->topLevelItemCount() == 0) {
		auto *item = new QTreeWidgetItem(ui->treeTables);
		item->setText(0, tr("no tables or invitations"));
	}
	ui->treeTables->expandAll();
	for (int c = 0; c < 6; ++c) ui->treeTables->resizeColumnToContents(c);
}

void GameDebugDialog::copyAll()
{
	QStringList lines;
	for (int i = 0; i < ui->treeTraffic->topLevelItemCount(); ++i) {
		const QTreeWidgetItem *item = ui->treeTraffic->topLevelItem(i);
		if (item->isHidden()) continue;
		QStringList cols;
		for (int c = 0; c <= ColNote; ++c) cols << item->text(c);
		lines << cols.join(QLatin1Char('\t'));
	}
	QApplication::clipboard()->setText(lines.join(QLatin1Char('\n')));
}
