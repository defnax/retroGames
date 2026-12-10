/*******************************************************************************
 * gui/GameWindow.cpp                                                          *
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

#include "gui/GameWindow.h"
#include "ui_GameWindow.h"

#include "core/GameSettings.h"

#include <QCloseEvent>
#include <QEvent>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QHeaderView>
#include <QIcon>
#include <QMessageBox>

GameWindow::GameWindow(QWidget *parent)
    : QWidget(parent, Qt::Window), ui(new Ui::GameWindow)
{
	ui->setupUi(this);
	setAttribute(Qt::WA_DeleteOnClose);
	setWindowIcon(QIcon(QStringLiteral(":/retrogames/images/retrogames.svg")));
	QHeaderView *header = ui->treeSeats->header();
	header->setStretchLastSection(false);
	header->setSectionResizeMode(0, QHeaderView::ResizeToContents);
	header->setSectionResizeMode(1, QHeaderView::Stretch);
	header->setSectionResizeMode(2, QHeaderView::ResizeToContents);

	// Soft shadow under the waiting room card.
	auto *shadow = new QGraphicsDropShadowEffect(ui->waitingFrame);
	shadow->setBlurRadius(42);
	shadow->setOffset(0, 10);
	shadow->setColor(QColor(0, 0, 0, 130));
	ui->waitingFrame->setGraphicsEffect(shadow);

	mDotsTimer.setInterval(450);
	connect(&mDotsTimer, &QTimer::timeout, this, &GameWindow::animateWaiting);
	mDotsTimer.start();
	connect(ui->btnStart, &QPushButton::clicked, this, &GameWindow::startClicked);
	connect(ui->btnDebug, &QPushButton::clicked, this, &GameWindow::debugClicked);
	ui->btnDebug->setVisible(GameSettings::tableDebug());
	connect(ui->btnLeave, &QPushButton::clicked, this, &QWidget::close);
}

GameWindow::~GameWindow()
{
	delete ui;
}

void GameWindow::changeEvent(QEvent *event)
{
	// Settings may have changed while the table was open: the "Debug…"
	// button follows them when the window becomes active again.
	if (event->type() == QEvent::ActivationChange && isActiveWindow())
		ui->btnDebug->setVisible(GameSettings::tableDebug());
	QWidget::changeEvent(event);
}

void GameWindow::setTitle(const QString &title)
{
	ui->labelTitle->setText(title);
	setWindowTitle(title);
}

void GameWindow::setSeats(const QVector<GameSeatRow> &rows)
{
	ui->treeSeats->clear();
	for (int i = 0; i < rows.size(); ++i) {
		const GameSeatRow &row = rows.at(i);
		auto *item = new QTreeWidgetItem(ui->treeSeats);
		item->setText(0, QString::number(i + 1));
		item->setForeground(0, QColor(0x9a, 0xa8, 0xa1));
		item->setTextAlignment(0, Qt::AlignCenter);
		item->setText(1, row.name);
		item->setForeground(1, QColor(0x1d, 0x2b, 0x24)); // the card is white on every theme
		item->setIcon(1, QIcon(row.avatar));
		item->setSizeHint(1, QSize(0, 50));
		if (row.you) {
			QFont f = item->font(1);
			f.setBold(true);
			item->setFont(1, f);
		}

		// Status as a coloured pill on the right.
		const char *colors = "background:#eef1ef; color:#5d6d65;";
		switch (row.tone) {
		case GameSeatRow::Host:    colors = "background:#fff4cf; color:#8a6400;"; break;
		case GameSeatRow::Good:    colors = "background:#dff5e6; color:#1d7a3d;"; break;
		case GameSeatRow::Pending: colors = "background:#e3eefc; color:#235fae;"; break;
		case GameSeatRow::Problem: colors = "background:#fde3e1; color:#a8322a;"; break;
		case GameSeatRow::Neutral: break;
		}
		auto *cell = new QWidget;
		auto *layout = new QHBoxLayout(cell);
		layout->setContentsMargins(4, 0, 4, 0);
		layout->addStretch();
		auto *pill = new QLabel(row.state);
		pill->setStyleSheet(QStringLiteral("QLabel { %1 border-radius: 11px; padding: 3px 12px; font-weight: 600; }")
		                    .arg(QLatin1String(colors)));
		layout->addWidget(pill);
		ui->treeSeats->setItemWidget(item, 2, cell);
	}
}

void GameWindow::setGameIcon(const QIcon &icon)
{
	setWindowIcon(icon);
	ui->labelGameIcon->setPixmap(icon.pixmap(120, 120));
}

void GameWindow::animateWaiting()
{
	// "Waiting for players", "…players.", "…players..", "…players..."
	if (!mActive || mHasGame || mWaitingText.isEmpty() || mWaitingText.endsWith(QLatin1Char('!'))) return;
	mDots = (mDots + 1) % 4;
	ui->labelWaiting->setText(mWaitingText + QString(mDots, QLatin1Char('.')));
}

void GameWindow::setWaitingText(const QString &text)
{
	if (text == mWaitingText) return;
	mWaitingText = text;
	ui->labelWaiting->setText(text);
}
void GameWindow::setStartVisible(bool visible) { ui->btnStart->setVisible(visible); }
void GameWindow::setStartEnabled(bool enabled) { ui->btnStart->setEnabled(enabled); }
void GameWindow::setStatus(const QString &text) { ui->labelStatus->setText(text); }

void GameWindow::setGameWidget(QWidget *widget)
{
	if (!widget || mHasGame) return;
	mHasGame = true;
	mDotsTimer.stop();
	ui->gameLayout->addWidget(widget);
	ui->stackedWidget->setCurrentWidget(ui->pageGame);
}

void GameWindow::setActive(bool active)
{
	mActive = active;
	ui->btnLeave->setText(active ? tr("Leave table") : tr("Close"));
}

void GameWindow::setEnded(const QString &reason)
{
	setActive(false);
	setStatus(reason);
	mDotsTimer.stop();
	if (!mHasGame) {
		mWaitingText.clear();
		ui->labelWaiting->setText(reason);
	}
	ui->btnStart->hide();
}

void GameWindow::closeEvent(QCloseEvent *event)
{
	if (mActive && QMessageBox::question(this, windowTitle(), tr("Leave this table?"),
	                                     QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) {
		event->ignore();
		return;
	}
	event->accept();
	mDotsTimer.stop();
	emit closing();
}
