/*******************************************************************************
 * games/common/CardAppearanceDialog.h                                         *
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

// Choose the card back, card face style and table colour (live preview).

#pragma once

#include <QDialog>

#include "games/common/PlayingCards.h"

namespace Ui { class CardAppearanceDialog; }

namespace playingcards {

class CardAppearanceDialog : public QDialog
{
	Q_OBJECT
public:
	explicit CardAppearanceDialog(QWidget *parent = nullptr);
	~CardAppearanceDialog() override;

	void reject() override;

private:
	void refresh();

	Ui::CardAppearanceDialog *ui;
	Style mOriginal;
	QVector<CardPreview *> mBacks, mFaces, mTables;
};

} // namespace playingcards
