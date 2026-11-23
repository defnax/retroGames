/*******************************************************************************
 * games/poker/PokerStyleDialog.h                                              *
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

// "Table…" dialog of the poker table (layout in PokerStyleDialog.ui).
// Edits tableLook(); the caller saves it when accepted.

#pragma once

#include <QDialog>

namespace Ui { class PokerStyleDialog; }

namespace poker {

class PokerStyleDialog : public QDialog
{
	Q_OBJECT
public:
	explicit PokerStyleDialog(QWidget *parent = nullptr);
	~PokerStyleDialog() override;

	void accept() override;

private:
	Ui::PokerStyleDialog *ui;
};

} // namespace poker
