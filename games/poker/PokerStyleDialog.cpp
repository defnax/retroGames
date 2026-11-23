/*******************************************************************************
 * games/poker/PokerStyleDialog.cpp                                            *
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

#include "PokerStyleDialog.h"
#include "ui_PokerStyleDialog.h"

#include "PokerStyle.h"

namespace poker {

PokerStyleDialog::PokerStyleDialog(QWidget *parent)
    : QDialog(parent), ui(new Ui::PokerStyleDialog)
{
	ui->setupUi(this);
	const TableLook &look = tableLook();
	(look.layout == TableLook::Oval ? ui->radioOval : ui->radioPokerTH)->setChecked(true);
	(look.betInside ? ui->radioBetInside : ui->radioBetNext)->setChecked(true);
}

PokerStyleDialog::~PokerStyleDialog()
{
	delete ui;
}

void PokerStyleDialog::accept()
{
	TableLook &look = tableLook();
	look.layout = ui->radioOval->isChecked() ? TableLook::Oval : TableLook::PokerTH;
	look.betInside = ui->radioBetInside->isChecked();
	QDialog::accept();
}

} // namespace poker
