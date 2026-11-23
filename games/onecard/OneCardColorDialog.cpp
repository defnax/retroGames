/*******************************************************************************
 * games/onecard/OneCardColorDialog.cpp                                        *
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

#include "OneCardColorDialog.h"
#include "ui_OneCardColorDialog.h"

#include "OneCardEngine.h"

#include <QPointer>

namespace onecard {

OneCardColorDialog::OneCardColorDialog(QWidget *parent)
    : QDialog(parent), ui(new Ui::OneCardColorDialog)
{
	ui->setupUi(this);
	auto pick = [this](int color) { mColor = color; accept(); };
	connect(ui->btnRed, &QPushButton::clicked, this, [pick] { pick(Red); });
	connect(ui->btnYellow, &QPushButton::clicked, this, [pick] { pick(Yellow); });
	connect(ui->btnGreen, &QPushButton::clicked, this, [pick] { pick(Green); });
	connect(ui->btnBlue, &QPushButton::clicked, this, [pick] { pick(Blue); });
}

OneCardColorDialog::~OneCardColorDialog()
{
	delete ui;
}

int OneCardColorDialog::chooseColor(QWidget *parent)
{
	QPointer<OneCardColorDialog> dlg = new OneCardColorDialog(parent);
	const int result = dlg->exec();
	if (!dlg) return -1; // parent went away while the dialog was open
	const int color = result == QDialog::Accepted ? dlg->mColor : -1;
	delete dlg;
	return color;
}

} // namespace onecard
