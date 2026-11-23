/*******************************************************************************
 * gui/IncomingInviteDialog.h                                                  *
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

// Non-modal popup for one incoming invitation. Closes itself when the
// invitation disappears (accepted elsewhere, expired, cancelled by the host).

#pragma once

#include <QDialog>

namespace Ui { class IncomingInviteDialog; }

class IncomingInviteDialog : public QDialog
{
	Q_OBJECT
public:
	explicit IncomingInviteDialog(const QString &sessionId, QWidget *parent = nullptr);
	~IncomingInviteDialog() override;

	QString sessionId() const { return mSessionId; }

private:
	void accept() override;
	void decline();
	void checkStillValid();

	Ui::IncomingInviteDialog *ui;
	QString mSessionId;
};
