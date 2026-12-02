/*******************************************************************************
 * gui/GameSettingsDialog.h                                                    *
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

// "Settings…" of the RetroGames page (layout in GameSettingsDialog.ui): a
// category list on the left (General, Players, Sounds, Cards) switches
// the pages of a stacked widget.
// Changes are saved when the dialog is accepted.

#pragma once

#include <QDialog>

namespace Ui { class GameSettingsDialog; }

class GameSettingsDialog : public QDialog
{
	Q_OBJECT
public:
	explicit GameSettingsDialog(QWidget *parent = nullptr);
	~GameSettingsDialog() override;

	void accept() override;

private:
	void setAllSounds(bool on);

	Ui::GameSettingsDialog *ui;
};
