/*******************************************************************************
 * gui/GameSettingsDialog.cpp                                                  *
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

#include "gui/GameSettingsDialog.h"
#include "ui_GameSettingsDialog.h"

#include "core/GameModule.h"
#include "core/GameRegistry.h"
#include "core/GameSettings.h"
#include "games/common/CardAppearanceDialog.h"
#include "games/common/PlayingCards.h"

namespace {
const int kKeyRole = Qt::UserRole + 1;
}

GameSettingsDialog::GameSettingsDialog(QWidget *parent)
    : QDialog(parent), ui(new Ui::GameSettingsDialog)
{
	ui->setupUi(this);
	ui->checkPopup->setChecked(GameSettings::invitePopup());
	ui->checkBeep->setChecked(GameSettings::inviteBeep());
	ui->checkOnlyMyPlayers->setChecked(GameSettings::onlyMyPlayers());
	ui->checkAutoAdd->setChecked(GameSettings::autoAddPlayers());

	// One switch per game that has sounds.
	for (const GameModule *m : GameRegistry::instance().modules()) {
		const QString key = m->soundSetting();
		if (key.isEmpty()) continue;
		auto *item = new QListWidgetItem(m->icon(), m->name(), ui->listSounds);
		item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
		item->setCheckState(GameSettings::sound(key) ? Qt::Checked : Qt::Unchecked);
		item->setData(kKeyRole, key);
	}
	ui->groupSounds->setVisible(ui->listSounds->count() > 0);
	connect(ui->btnSoundsAll, &QPushButton::clicked, this, [this] { setAllSounds(true); });
	connect(ui->btnSoundsNone, &QPushButton::clicked, this, [this] { setAllSounds(false); });

	connect(ui->btnCards, &QPushButton::clicked, this, [this] {
		playingcards::loadStyle();
		playingcards::CardAppearanceDialog dlg(this);
		if (dlg.exec() == QDialog::Accepted) playingcards::saveStyle();
	});
}

GameSettingsDialog::~GameSettingsDialog()
{
	delete ui;
}

void GameSettingsDialog::setAllSounds(bool on)
{
	for (int i = 0; i < ui->listSounds->count(); ++i)
		ui->listSounds->item(i)->setCheckState(on ? Qt::Checked : Qt::Unchecked);
}

void GameSettingsDialog::accept()
{
	GameSettings::setInvitePopup(ui->checkPopup->isChecked());
	GameSettings::setInviteBeep(ui->checkBeep->isChecked());
	GameSettings::setOnlyMyPlayers(ui->checkOnlyMyPlayers->isChecked());
	GameSettings::setAutoAddPlayers(ui->checkAutoAdd->isChecked());
	for (int i = 0; i < ui->listSounds->count(); ++i) {
		const QListWidgetItem *item = ui->listSounds->item(i);
		GameSettings::setSound(item->data(kKeyRole).toString(), item->checkState() == Qt::Checked);
	}
	QDialog::accept();
}
