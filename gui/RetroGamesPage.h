/*******************************************************************************
 * gui/RetroGamesPage.h                                                        *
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

// The lobby: pick a game, pick an identity and players, create a table;
// answer invitations; reopen running tables.

#pragma once

#include <retroshare-gui/mainpage.h>

#include <QMap>
#include <QPointer>
#include <QSet>
#include <QTimer>

#include <functional>

#include <retroshare/rsgxstunnel.h>

namespace Ui { class RetroGamesPage; }

class GameModule;
class IncomingInviteDialog;
class QPushButton;
class QTreeWidget;
class UserNotify;
class QTreeWidgetItem;

class RetroGamesPage : public MainPage
{
	Q_OBJECT
public:
	explicit RetroGamesPage(QWidget *parent = nullptr);
	~RetroGamesPage() override;

	UserNotify *createUserNotify(QObject *parent) override;
	// Pending invitations, shown as a counter on the toolbar button.
	unsigned int notifyCount() const { return unsigned(mNotifyCount); }

signals:
	void notifyCountChanged();

private:
	const GameModule *currentModule() const;
	void fillGames();
	void gameSelected();
	void refreshOwnIds();
	void fillPlayers();
	void refreshContacts();
	void updateSavedMarks();
	void addPlayerById();
	void showPlayerMenu(QTreeWidget *tree, const QPoint &pos);
	void playerItemChanged(QTreeWidgetItem *item, int column);
	// The invitation list is shared by "My players" and "All identities".
	void setInvited(const QString &id, bool on);
	void syncChecks();
	void updateInvitedLabel();
	void applyContactFilter();
	void refreshAvatars();
	void updateSeatSummary();
	void createTable(bool withInvites);
	void refreshInvitations();
	void refreshTables();
	void showInvitation(const QString &sessionId);
	void acceptInvitation(const QString &sessionId);
	void openTable(const QString &sessionId);
	void leaveTable(const QString &sessionId);
	// Buttons shown inside a row of the invitations / tables list.
	QWidget *rowActions(const QList<QPushButton *> &buttons);
	void later(std::function<void()> fn);
	static constexpr int kActionColumn = 3;
	QList<QString> checkedContacts() const;
	// Tunnels to ticked contacts are opened right away, so they are ready
	// (or nearly) when the table is created.
	void warmTunnel(const QString &id);
	void coolTunnel(const QString &id);
	void coolAllTunnels();
	void rewarmCheckedTunnels();
	void updateTunnelStates();

	Ui::RetroGamesPage *ui;
	QMap<QString, QPointer<IncomingInviteDialog>> mInviteDialogs;
	int mOwnIdRetries = 0;
	bool mLoadingContacts = false;
	QList<QString> mInvited; // identities to invite, in the order they were picked
	QMap<QString, RsGxsTunnelId> mWarmTunnels;
	QTimer mTunnelTimer;
	int mNotifyCount = 0;
};
