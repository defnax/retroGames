/*******************************************************************************
 * games/common/CardAppearanceDialog.cpp                                       *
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

#include "games/common/CardAppearanceDialog.h"
#include "ui_CardAppearanceDialog.h"

namespace playingcards {

CardAppearanceDialog::CardAppearanceDialog(QWidget *parent)
    : QDialog(parent), ui(new Ui::CardAppearanceDialog), mOriginal(playingcards::style())
{
	ui->setupUi(this);
	mBacks = { ui->back0, ui->back1, ui->back2, ui->back3, ui->back4 };
	mFaces = { ui->face0, ui->face1, ui->face2 };
	mTables = { ui->table0, ui->table1, ui->table2, ui->table3 };

	for (int i = 0; i < mBacks.size(); ++i) {
		mBacks[i]->setPreview(CardPreview::BackPreview, i);
		connect(mBacks[i], &CardPreview::clicked, this, [this, i] { playingcards::style().back = i; refresh(); });
	}
	for (int i = 0; i < mFaces.size(); ++i) {
		mFaces[i]->setPreview(CardPreview::FacePreview, i);
		connect(mFaces[i], &CardPreview::clicked, this, [this, i] { playingcards::style().face = i; refresh(); });
	}
	for (int i = 0; i < mTables.size(); ++i) {
		mTables[i]->setPreview(CardPreview::TablePreview, i);
		connect(mTables[i], &CardPreview::clicked, this, [this, i] { playingcards::style().table = i; refresh(); });
	}
	connect(ui->buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
	connect(ui->buttonBox, &QDialogButtonBox::rejected, this, &CardAppearanceDialog::reject);
	refresh();
}

CardAppearanceDialog::~CardAppearanceDialog()
{
	delete ui;
}

void CardAppearanceDialog::refresh()
{
	const Style &s = playingcards::style();
	for (int i = 0; i < mBacks.size(); ++i) mBacks[i]->setSelected(i == s.back);
	for (int i = 0; i < mFaces.size(); ++i) mFaces[i]->setSelected(i == s.face);
	for (int i = 0; i < mTables.size(); ++i) mTables[i]->setSelected(i == s.table);
	// Live preview on the table behind the dialog.
	if (parentWidget())
		for (QWidget *w : parentWidget()->findChildren<QWidget *>()) w->update();
}

void CardAppearanceDialog::reject()
{
	playingcards::style() = mOriginal;
	refresh();
	QDialog::reject();
}

} // namespace playingcards
