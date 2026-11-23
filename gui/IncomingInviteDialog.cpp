/*******************************************************************************
 * gui/IncomingInviteDialog.cpp                                                *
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

#include "gui/IncomingInviteDialog.h"
#include "ui_IncomingInviteDialog.h"

#include "core/GameAvatar.h"
#include "core/GameIdentity.h"
#include "core/GameManager.h"
#include "core/GameModule.h"
#include "core/GameRegistry.h"

#include <QApplication>
#include <QJsonObject>
#include <QMessageBox>

IncomingInviteDialog::IncomingInviteDialog(const QString &sessionId, QWidget *parent)
    : QDialog(parent), ui(new Ui::IncomingInviteDialog), mSessionId(sessionId)
{
	ui->setupUi(this);
	setAttribute(Qt::WA_DeleteOnClose);
	setWindowFlags(windowFlags() | Qt::WindowStaysOnTopHint);

	GameInvitation inv;
	if (GameManager::instance()->invitation(sessionId, inv)) {
		const GameModule *module = GameRegistry::instance().find(inv.gameId);
		const QString game = module ? module->name() : inv.gameId;
		if (module) {
			setWindowIcon(module->icon());
			ui->labelGameIcon->setPixmap(module->icon().pixmap(64, 64));
			ui->labelGameIcon->setToolTip(game);
		} else {
			ui->labelGameIcon->hide();
		}
		ui->labelIcon->setPixmap(GameAvatar::forId(GameIdentity::toString(inv.hostId), 64));
		ui->labelText->setText(tr("<b>%1</b> invites you to a table of <b>%2</b>.")
		                       .arg(inv.hostName.toHtmlEscaped(), game.toHtmlEscaped()));
		QStringList players;
		for (int i = 0; i < inv.seats.size(); ++i) {
			const QJsonObject o = inv.seats.at(i).toObject();
			const QString name = i == inv.seat ? tr("you")
			                   : o.value(QStringLiteral("n")).toString().left(64).toHtmlEscaped();
			players << name;
		}
		ui->labelPlayers->setText(tr("Seats: %1").arg(players.join(QStringLiteral(", "))));
	}

	connect(ui->btnAccept, &QPushButton::clicked, this, &IncomingInviteDialog::accept);
	connect(ui->btnDecline, &QPushButton::clicked, this, &IncomingInviteDialog::decline);
	connect(ui->btnLater, &QPushButton::clicked, this, &QDialog::reject);
	connect(GameManager::instance(), &GameManager::invitationsChanged, this, &IncomingInviteDialog::checkStillValid);
	QApplication::beep();
}

IncomingInviteDialog::~IncomingInviteDialog()
{
	delete ui;
}

void IncomingInviteDialog::accept()
{
	QString error;
	if (!GameManager::instance()->acceptInvitation(mSessionId, &error))
		QMessageBox::warning(this, windowTitle(), error);
	QDialog::accept();
}

void IncomingInviteDialog::decline()
{
	GameManager::instance()->declineInvitation(mSessionId);
	QDialog::reject();
}

void IncomingInviteDialog::checkStillValid()
{
	GameInvitation inv;
	if (!GameManager::instance()->invitation(mSessionId, inv)) close();
}
