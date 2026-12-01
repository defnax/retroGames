/*******************************************************************************
 * gui/RetroGamesPage.cpp                                                      *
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

#include "gui/RetroGamesPage.h"
#include "ui_RetroGamesPage.h"

#include "gui/GameDebugDialog.h"
#include "gui/GameSettingsDialog.h"

#include "core/GameAvatar.h"
#include "core/GameIdentity.h"
#include "core/GameManager.h"
#include "core/GameModule.h"
#include "core/GameRegistry.h"
#include "core/GameSettings.h"
#include "core/GameTunnelService.h"
#include "core/GamePlayers.h"
#include "gui/IncomingInviteDialog.h"
#include "gui/PlayerItemDelegate.h"
#include "gui/RetroGamesUserNotify.h"

#include "gui/settings/rsharesettings.h"

#include <QApplication>
#include <QBuffer>
#include <QClipboard>
#include <QCoreApplication>
#include <QFontMetricsF>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QRegularExpression>
#include <QTimer>

#include <algorithm>

#include <retroshare/rsidentity.h>
#include <retroshare/rsreputations.h>
#include <util/rsthreads.h>

namespace {
const QString kSettingsGroup = QStringLiteral("RetroGames");
constexpr int kIdRole = PlayerRoles::Id;

struct ContactInfo
{
	QString id;
	QString name;
	bool contact = false;
	bool signedId = false;
};

QString relativeDay(const QDateTime &when)
{
	if (!when.isValid()) return QString();
	const qint64 days = when.date().daysTo(QDate::currentDate());
	if (days <= 0) return QObject::tr("today");
	if (days == 1) return QObject::tr("yesterday");
	if (days < 30) return QObject::tr("%1 days ago").arg(days);
	return QLocale().toString(when.date(), QLocale::ShortFormat);
}

// One row of the player lists (painted by PlayerItemDelegate). The tooltip
// card is built only when it is shown.
class PlayerRow : public QTreeWidgetItem
{
public:
	PlayerRow(QTreeWidget *tree, const QString &id, const QString &name)
	    : QTreeWidgetItem(tree), mId(id)
	{
		setText(0, name.isEmpty() ? id.left(10) : name);
		setData(0, kIdRole, id);
		setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
		setCheckState(0, Qt::Unchecked);
		refreshAvatar();
	}

	QString id() const { return mId; }
	void setDetails(const QString &line1, const QString &line2) { mLine1 = line1; mLine2 = line2; mToolTip.clear(); }

	// Identities not loaded yet get an identicon; called again later so the
	// real avatar shows once RetroShare has it.
	void refreshAvatar()
	{
		if (mHasAvatar) return;
		RsIdentityDetails details;
		const bool known = rsIdentity && rsIdentity->getIdDetails(GameIdentity::fromString(mId), details);
		mHasAvatar = known && details.mAvatar.mSize > 0;
		if (known && !details.mNickname.empty() && text(0).startsWith(mId.left(10)))
			setText(0, QString::fromUtf8(details.mNickname.c_str()));
		if (mHasAvatar || icon(0).isNull()) {
			setIcon(0, QIcon(GameAvatar::forId(mId, 80)));
			mToolTip.clear();
		}
	}

	QVariant data(int column, int role) const override
	{
		if (role == Qt::ToolTipRole && column == 0) {
			if (mToolTip.isEmpty()) mToolTip = buildToolTip();
			return mToolTip;
		}
		return QTreeWidgetItem::data(column, role);
	}

	bool operator<(const QTreeWidgetItem &other) const override
	{
		const int cmp = QString::compare(text(0), other.text(0), Qt::CaseInsensitive);
		return cmp != 0 ? cmp < 0 : data(0, kIdRole).toString() < other.data(0, kIdRole).toString();
	}

private:
	QString buildToolTip() const
	{
		QByteArray png;
		QBuffer buffer(&png);
		buffer.open(QIODevice::WriteOnly);
		GameAvatar::forId(mId, 70).save(&buffer, "PNG");
		return QStringLiteral(
		        "<table cellspacing='4'><tr><td rowspan='3' valign='top'>"
		        "<img src=\"data:image/png;base64,%1\"></td>"
		        "<td><span style='font-size:large; font-weight:600;'>%2</span></td></tr>"
		        "<tr><td>%3</td></tr><tr><td>%4</td></tr>"
		        "<tr><td colspan='2'><hr/><small>%5 %6</small></td></tr></table>")
		        .arg(QString::fromLatin1(png.toBase64()), text(0).toHtmlEscaped(),
		             mLine1.toHtmlEscaped(), mLine2.toHtmlEscaped(),
		             QObject::tr("ID:").toHtmlEscaped(), mId.toHtmlEscaped());
	}

	QString mId;
	QString mLine1, mLine2;
	bool mHasAvatar = false;
	mutable QString mToolTip;
};

PlayerRow *rowAt(QTreeWidget *tree, int i)
{
	return static_cast<PlayerRow *>(tree->topLevelItem(i));
}
}

RetroGamesPage::RetroGamesPage(QWidget *parent)
    : MainPage(parent), ui(new Ui::RetroGamesPage)
{
	ui->setupUi(this);
	connect(ui->btnSettings, &QPushButton::clicked, this, [this] {
		GameSettingsDialog dlg(this);
		dlg.exec();
	});
	connect(ui->btnDebug, &QPushButton::clicked, this, [this] { GameDebugDialog::showDialog(this); });
	// Stretch comes from the panels' size policies in the .ui: games and new
	// table keep their width, invitations and tables get the rest. The
	// position the user drags the splitter to is kept.
	const QByteArray splitterState = Settings->valueFromGroup(kSettingsGroup, "PageSplitter", QByteArray()).toByteArray();
	if (splitterState.isEmpty() || !ui->splitter->restoreState(splitterState))
		ui->splitter->setSizes({ 240, 340, 1330 });   // shared out in this ratio
	connect(ui->splitter, &QSplitter::splitterMoved, this, [this] {
		Settings->setValueToGroup(kSettingsGroup, "PageSplitter", ui->splitter->saveState());
	});
	for (QTreeWidget *tree : { ui->treePlayers, ui->treeContacts }) {
		tree->setItemDelegate(new PlayerItemDelegate(tree));
		tree->setSelectionMode(QAbstractItemView::SingleSelection);
		tree->setFocusPolicy(Qt::NoFocus);
		connect(tree, &QTreeWidget::itemChanged, this, &RetroGamesPage::playerItemChanged);
		connect(tree, &QTreeWidget::customContextMenuRequested, this, [this, tree](const QPoint &pos) {
			showPlayerMenu(tree, pos);
		});
	}
	ui->treeContacts->setSortingEnabled(true);
	ui->treeContacts->sortByColumn(0, Qt::AscendingOrder);
	mTunnelTimer.setInterval(1500);
	connect(&mTunnelTimer, &QTimer::timeout, this, &RetroGamesPage::updateTunnelStates);
	// Columns can be resized by the user; the widths are kept. The last
	// column holds the row's buttons and takes the remaining space.
	struct HeaderSetup { QTreeWidget *tree; const char *key; QList<int> widths; };
	for (const HeaderSetup &h : { HeaderSetup{ ui->treeInvites, "InvitesHeader", { 170, 170, 80 } },
	                              HeaderSetup{ ui->treeTables, "TablesHeader", { 170, 260, 200 } } }) {
		QHeaderView *header = h.tree->header();
		header->setSectionResizeMode(QHeaderView::Interactive);
		header->setStretchLastSection(true);
		header->setSectionsMovable(false);
		const QByteArray state = Settings->valueFromGroup(kSettingsGroup, h.key, QByteArray()).toByteArray();
		if (state.isEmpty() || !header->restoreState(state))
			for (int i = 0; i < h.widths.size(); ++i) header->resizeSection(i, h.widths.at(i));
		const QString key = QString::fromLatin1(h.key);
		connect(header, &QHeaderView::sectionResized, this, [header, key] {
			Settings->setValueToGroup(kSettingsGroup, key, header->saveState());
		});
	}
	ui->checkAllIds->setChecked(Settings->valueFromGroup(kSettingsGroup, "ShowAllIds", false).toBool());
	const int iconHeight = int(QFontMetricsF(ui->treeInvites->font()).height() * 1.5);
	ui->treeInvites->setIconSize(QSize(iconHeight, iconHeight));
	ui->treeTables->setIconSize(QSize(iconHeight, iconHeight));
	ui->comboOwnId->setIconSize(QSize(iconHeight, iconHeight));

	fillGames();

	connect(ui->listGames, &QListWidget::currentRowChanged, this, [this] { gameSelected(); });
	connect(ui->comboOwnId, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this] {
		const QString id = ui->comboOwnId->currentData().toString();
		if (!id.isEmpty()) Settings->setValueToGroup(kSettingsGroup, "OwnId", id);
		rewarmCheckedTunnels();
	});
	connect(ui->lineFilter, &QLineEdit::textChanged, this, [this] { applyContactFilter(); });
	connect(ui->btnRefreshContacts, &QToolButton::clicked, this, [this] { refreshContacts(); });
	connect(ui->checkAllIds, &QCheckBox::toggled, this, [this](bool on) {
		Settings->setValueToGroup(kSettingsGroup, "ShowAllIds", on);
		refreshContacts();
	});
	connect(ui->btnAddId, &QPushButton::clicked, this, &RetroGamesPage::addPlayerById);
	connect(ui->lineAddId, &QLineEdit::returnPressed, this, &RetroGamesPage::addPlayerById);
	connect(ui->btnRemovePlayer, &QPushButton::clicked, this, [this] {
		if (auto *row = static_cast<PlayerRow *>(ui->treePlayers->currentItem()))
			GamePlayers::instance().remove(row->id());
	});
	connect(ui->btnAddToPlayers, &QPushButton::clicked, this, [this] {
		if (auto *row = static_cast<PlayerRow *>(ui->treeContacts->currentItem()))
			GamePlayers::instance().add(row->id(), row->text(0));
	});
	connect(ui->treePlayers, &QTreeWidget::currentItemChanged, this, [this] {
		ui->btnRemovePlayer->setEnabled(ui->treePlayers->currentItem() != nullptr);
	});
	connect(ui->treeContacts, &QTreeWidget::currentItemChanged, this, [this] {
		const auto *row = static_cast<PlayerRow *>(ui->treeContacts->currentItem());
		ui->btnAddToPlayers->setEnabled(row && !GamePlayers::instance().contains(row->id()));
	});
	connect(&GamePlayers::instance(), &GamePlayers::changed, this, [this] {
		fillPlayers();
		updateSavedMarks();
	});
	connect(ui->spinSeats, QOverload<int>::of(&QSpinBox::valueChanged), this, [this] { updateSeatSummary(); });
	connect(ui->btnCreate, &QPushButton::clicked, this, [this] { createTable(true); });
	connect(ui->btnPractice, &QPushButton::clicked, this, [this] { createTable(false); });

	connect(ui->treeInvites, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *item) {
		if (item) acceptInvitation(item->data(0, kIdRole).toString());
	});
	connect(ui->treeTables, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *item) {
		if (item) openTable(item->data(0, kIdRole).toString());
	});

	GameManager *manager = GameManager::instance();
	connect(manager, &GameManager::invitationsChanged, this, &RetroGamesPage::refreshInvitations);
	connect(manager, &GameManager::invitationReceived, this, &RetroGamesPage::showInvitation);
	connect(manager, &GameManager::sessionsChanged, this, &RetroGamesPage::refreshTables);

	refreshOwnIds();
	fillPlayers();
	refreshContacts();
	refreshInvitations();
	refreshTables();
	updateInvitedLabel();
	updateSeatSummary();
	ui->btnRemovePlayer->setEnabled(false);
	ui->btnAddToPlayers->setEnabled(false);
	// Start on "All identities" until the user has played with someone.
	ui->tabsPlayers->setCurrentWidget(GamePlayers::instance().players().isEmpty() ? ui->tabAllIds : ui->tabMyPlayers);

	ui->labelNetwork->setText(GameTunnelService::instance().available()
	                          ? QString() : tr("GXS tunnels not ready yet"));
}

RetroGamesPage::~RetroGamesPage()
{
	coolAllTunnels();
	delete ui;
}

/* ------------------------------------------------------------------------ */
/* Games                                                                     */

void RetroGamesPage::fillGames()
{
	ui->listGames->clear();
	for (const GameModule *m : GameRegistry::instance().modules()) {
		auto *item = new QListWidgetItem(m->icon(), m->name(), ui->listGames);
		item->setData(kIdRole, m->id());
		item->setToolTip(m->description());
	}
	const QString last = Settings->valueFromGroup(kSettingsGroup, "Game", QString()).toString();
	int row = 0;
	for (int i = 0; i < ui->listGames->count(); ++i)
		if (ui->listGames->item(i)->data(kIdRole).toString() == last) row = i;
	if (ui->listGames->count() > 0) ui->listGames->setCurrentRow(row);
	gameSelected();
}

const GameModule *RetroGamesPage::currentModule() const
{
	const QListWidgetItem *item = ui->listGames->currentItem();
	return item ? GameRegistry::instance().find(item->data(kIdRole).toString()) : nullptr;
}

void RetroGamesPage::gameSelected()
{
	const GameModule *m = currentModule();
	ui->groupNewTable->setEnabled(m != nullptr);
	if (!m) { ui->labelGameInfo->clear(); return; }
	Settings->setValueToGroup(kSettingsGroup, "Game", m->id());
	ui->labelGameInfo->setText(QStringLiteral("<b>%1</b><br/>%2<br/><i>%3</i>")
	        .arg(m->name().toHtmlEscaped(), m->description().toHtmlEscaped(),
	             m->minPlayers() == m->maxPlayers()
	                 ? tr("%1 players").arg(m->maxPlayers())
	                 : tr("%1 to %2 players").arg(m->minPlayers()).arg(m->maxPlayers())));
	ui->spinSeats->setVisible(m->supportsBots());
	ui->labelSeats->setVisible(m->supportsBots());
	ui->btnPractice->setVisible(m->supportsBots());
	updateSeatSummary();
}

/* ------------------------------------------------------------------------ */
/* Identities                                                                */

void RetroGamesPage::refreshOwnIds()
{
	const std::list<RsGxsId> ids = GameIdentity::ownIds();
	if (ids.empty()) {
		// Identities load a little after start-up.
		if (++mOwnIdRetries < 30) QTimer::singleShot(2000, this, [this] { refreshOwnIds(); });
		return;
	}
	const QString wanted = ui->comboOwnId->currentData().toString().isEmpty()
	        ? Settings->valueFromGroup(kSettingsGroup, "OwnId", QString()).toString()
	        : ui->comboOwnId->currentData().toString();
	ui->comboOwnId->blockSignals(true);
	ui->comboOwnId->clear();
	for (const RsGxsId &id : ids) {
		const QString sid = GameIdentity::toString(id);
		ui->comboOwnId->addItem(QIcon(GameAvatar::forId(sid, 48)), GameIdentity::displayName(id), sid);
	}
	const int idx = ui->comboOwnId->findData(wanted);
	ui->comboOwnId->setCurrentIndex(idx >= 0 ? idx : 0);
	ui->comboOwnId->blockSignals(false);
	ui->labelNetwork->setText(GameTunnelService::instance().available()
	                          ? QString() : tr("GXS tunnels not ready yet"));
}

void RetroGamesPage::fillPlayers()
{
	QTreeWidget *tree = ui->treePlayers;
	const QString current = tree->currentItem() ? tree->currentItem()->data(0, kIdRole).toString() : QString();
	tree->blockSignals(true);
	tree->clear();
	for (const SavedPlayer &p : GamePlayers::instance().players()) {
		auto *row = new PlayerRow(tree, p.id, p.name);
		QString line;
		if (p.games > 0)
			line = tr("%n game(s)", "", p.games) + QStringLiteral(" · ") + tr("last played %1").arg(relativeDay(p.lastPlayed));
		else
			line = tr("Added %1 · no games yet").arg(relativeDay(p.added));
		row->setData(0, PlayerRoles::Subtitle, line);
		row->setDetails(line, tr("In your players"));
		if (p.id == current) tree->setCurrentItem(row);
	}
	tree->blockSignals(false);
	const bool empty = tree->topLevelItemCount() == 0;
	tree->setVisible(!empty);
	ui->labelPlayersEmpty->setVisible(empty);
	ui->tabsPlayers->setTabText(ui->tabsPlayers->indexOf(ui->tabMyPlayers),
	                            empty ? tr("My players") : tr("My players (%1)").arg(tree->topLevelItemCount()));
	ui->btnRemovePlayer->setEnabled(tree->currentItem() != nullptr);
	syncChecks();
	updateTunnelStates();
	QTimer::singleShot(4000, this, [this] { refreshAvatars(); });
}

void RetroGamesPage::refreshContacts()
{
	if (mLoadingContacts || !rsIdentity) return;
	mLoadingContacts = true;
	ui->btnRefreshContacts->setEnabled(false);
	const bool all = ui->checkAllIds->isChecked();
	QPointer<RetroGamesPage> self(this);

	// getIdentitiesSummaries() waits for the GXS database: keep it off the GUI thread.
	RsThread::async([self, all] {
		std::list<RsGroupMetaData> groups;
		if (rsIdentity) rsIdentity->getIdentitiesSummaries(groups);
		QList<ContactInfo> found;
		for (const RsGroupMetaData &g : groups) {
			const RsGxsId id(g.mGroupId);
			if (rsIdentity->isOwnId(id)) continue;
			const bool contact = rsIdentity->isARegularContact(id);
			if (!all && !contact) continue;
			if (rsReputations && rsReputations->isIdentityBanned(id)) continue;
			ContactInfo info;
			info.id = GameIdentity::toString(id);
			info.name = QString::fromUtf8(g.mGroupName.c_str());
			info.contact = contact;
			RsIdentityDetails details;
			info.signedId = rsIdentity->getIdDetails(id, details)
			                && (details.mFlags & RS_IDENTITY_FLAGS_PGP_LINKED);
			found.append(info);
		}
		QMetaObject::invokeMethod(QCoreApplication::instance(), [self, found] {
			if (!self) return;
			RetroGamesPage *page = self.data();
			page->mLoadingContacts = false;
			page->ui->btnRefreshContacts->setEnabled(true);

			QTreeWidget *tree = page->ui->treeContacts;
			tree->blockSignals(true);
			tree->setSortingEnabled(false);
			tree->clear();
			for (const ContactInfo &info : found) {
				auto *row = new PlayerRow(tree, info.id, info.name);
				const QString kind = info.signedId ? tr("Signed identity") : tr("Anonymous identity");
				const QString contact = info.contact ? tr("Contact") : tr("Not a contact");
				row->setData(0, PlayerRoles::Subtitle,
				             kind + QStringLiteral(" · ") + contact + QStringLiteral(" · ") + info.id.left(8) + QStringLiteral("…"));
				row->setData(0, PlayerRoles::Dim, !info.contact);
				row->setDetails(kind, contact);
			}
			tree->setSortingEnabled(true);
			tree->sortItems(0, Qt::AscendingOrder);
			tree->blockSignals(false);
			page->updateSavedMarks();
			page->syncChecks();
			page->updateTunnelStates();
			// Avatars arrive a little after the identities are requested.
			for (int delay : { 3000, 10000, 30000 })
				QTimer::singleShot(delay, page, [page] { page->refreshAvatars(); });
			page->applyContactFilter();
		}, Qt::QueuedConnection);
	});
}

void RetroGamesPage::refreshAvatars()
{
	for (QTreeWidget *tree : { ui->treePlayers, ui->treeContacts }) {
		tree->blockSignals(true); // icon changes must not look like check changes
		for (int i = 0; i < tree->topLevelItemCount(); ++i) rowAt(tree, i)->refreshAvatar();
		tree->blockSignals(false);
		tree->viewport()->update();
	}
}

void RetroGamesPage::updateSavedMarks()
{
	QTreeWidget *tree = ui->treeContacts;
	tree->blockSignals(true);
	for (int i = 0; i < tree->topLevelItemCount(); ++i) {
		PlayerRow *row = rowAt(tree, i);
		row->setData(0, PlayerRoles::Saved, GamePlayers::instance().contains(row->id()));
	}
	tree->blockSignals(false);
	const auto *current = static_cast<PlayerRow *>(tree->currentItem());
	ui->btnAddToPlayers->setEnabled(current && !GamePlayers::instance().contains(current->id()));
}

void RetroGamesPage::addPlayerById()
{
	QString text = ui->lineAddId->text().trimmed();
	// Accept a pasted identity link or any text that contains the 32 hex digits.
	const QRegularExpressionMatch m = QRegularExpression(QStringLiteral("[0-9a-fA-F]{32}")).match(text);
	if (!m.hasMatch()) {
		QMessageBox::information(this, tr("Add player"),
		                         tr("Paste the identity ID (32 hexadecimal characters) of the player to add."));
		return;
	}
	const QString id = m.captured(0).toLower();
	if (rsIdentity && rsIdentity->isOwnId(GameIdentity::fromString(id))) {
		QMessageBox::information(this, tr("Add player"), tr("That is one of your own identities."));
		return;
	}
	if (GamePlayers::instance().contains(id)) {
		QMessageBox::information(this, tr("Add player"), tr("This player is already in your list."));
		return;
	}
	GamePlayers::instance().add(id, GameIdentity::displayName(GameIdentity::fromString(id)));
	ui->lineAddId->clear();
	ui->tabsPlayers->setCurrentWidget(ui->tabMyPlayers);
}

void RetroGamesPage::showPlayerMenu(QTreeWidget *tree, const QPoint &pos)
{
	auto *row = static_cast<PlayerRow *>(tree->itemAt(pos));
	if (!row) return;
	const QString id = row->id();
	const QString name = row->text(0);
	QMenu menu(this);
	const bool invited = mInvited.contains(id);
	menu.addAction(invited ? tr("Don't invite") : tr("Invite"), this, [this, id, invited] { setInvited(id, !invited); });
	if (GamePlayers::instance().contains(id))
		menu.addAction(tr("Remove from my players"), this, [id] { GamePlayers::instance().remove(id); });
	else
		menu.addAction(tr("Add to my players"), this, [id, name] { GamePlayers::instance().add(id, name); });
	menu.addSeparator();
	menu.addAction(tr("Copy identity ID"), this, [id] { QApplication::clipboard()->setText(id); });
	menu.exec(tree->viewport()->mapToGlobal(pos));
}

/* ------------------------------------------------------------------------ */
/* Invitation list                                                           */

void RetroGamesPage::playerItemChanged(QTreeWidgetItem *item, int column)
{
	if (column != 0 || !item) return;
	setInvited(item->data(0, kIdRole).toString(), item->checkState(0) == Qt::Checked);
}

void RetroGamesPage::setInvited(const QString &id, bool on)
{
	if (id.isEmpty()) return;
	if (on && !mInvited.contains(id)) {
		const GameModule *m = currentModule();
		if (m && mInvited.size() >= m->maxPlayers() - 1) {
			syncChecks(); // undo the tick
			ui->labelInvited->setText(tr("<span style='color:#c0392b'>%1 has at most %2 players.</span>")
			                          .arg(m->name().toHtmlEscaped()).arg(m->maxPlayers()));
			return;
		}
		mInvited << id;
		warmTunnel(id);
	} else if (!on && mInvited.contains(id)) {
		mInvited.removeAll(id);
		coolTunnel(id);
	}
	syncChecks();
	updateInvitedLabel();
	updateSeatSummary();
}

void RetroGamesPage::syncChecks()
{
	for (QTreeWidget *tree : { ui->treePlayers, ui->treeContacts }) {
		tree->blockSignals(true);
		for (int i = 0; i < tree->topLevelItemCount(); ++i) {
			PlayerRow *row = rowAt(tree, i);
			const Qt::CheckState want = mInvited.contains(row->id()) ? Qt::Checked : Qt::Unchecked;
			if (row->checkState(0) != want) row->setCheckState(0, want);
		}
		tree->blockSignals(false);
		tree->viewport()->update();
	}
}

void RetroGamesPage::updateInvitedLabel()
{
	if (mInvited.isEmpty()) {
		ui->labelInvited->setText(tr("<span style='color:gray'>Nobody invited yet – click players above to invite them.</span>"));
		return;
	}
	QStringList names;
	for (const QString &id : mInvited) names << GameIdentity::displayName(GameIdentity::fromString(id)).toHtmlEscaped();
	ui->labelInvited->setText(tr("<b>Invited:</b> %1").arg(names.join(QStringLiteral(", "))));
}

void RetroGamesPage::warmTunnel(const QString &id)
{
	if (id.isEmpty() || mWarmTunnels.contains(id)) return;
	const RsGxsId own = GameIdentity::fromString(ui->comboOwnId->currentData().toString());
	RsGxsTunnelId tunnel;
	if (!GameTunnelService::instance().openTunnel(GameIdentity::fromString(id), own, tunnel)) return;
	GameTunnelService::instance().retain(tunnel);
	mWarmTunnels.insert(id, tunnel);
	mTunnelTimer.start();
	updateTunnelStates();
}

void RetroGamesPage::coolTunnel(const QString &id)
{
	auto it = mWarmTunnels.find(id);
	if (it == mWarmTunnels.end()) return;
	GameTunnelService::instance().release(it.value());
	mWarmTunnels.erase(it);
	updateTunnelStates();
}

void RetroGamesPage::coolAllTunnels()
{
	for (const RsGxsTunnelId &t : mWarmTunnels) GameTunnelService::instance().release(t);
	mWarmTunnels.clear();
	mTunnelTimer.stop();
	if (ui) updateTunnelStates();
}

void RetroGamesPage::rewarmCheckedTunnels()
{
	coolAllTunnels();
	for (const QString &id : mInvited) warmTunnel(id);
}

void RetroGamesPage::updateTunnelStates()
{
	for (QTreeWidget *tree : { ui->treePlayers, ui->treeContacts }) {
		tree->blockSignals(true);
		for (int i = 0; i < tree->topLevelItemCount(); ++i) {
			PlayerRow *row = rowAt(tree, i);
			int state = 0;
			auto it = mWarmTunnels.constFind(row->id());
			if (it != mWarmTunnels.constEnd()) {
				RsGxsTunnelService::GxsTunnelInfo info;
				const bool up = GameTunnelService::instance().tunnelInfo(it.value(), info)
				                && info.tunnel_status == RsGxsTunnelService::RS_GXS_TUNNEL_STATUS_CAN_TALK;
				state = up ? 2 : 1;
			}
			if (row->data(0, PlayerRoles::Connection).toInt() != state)
				row->setData(0, PlayerRoles::Connection, state);
		}
		tree->blockSignals(false);
	}
	if (mWarmTunnels.isEmpty()) mTunnelTimer.stop();
}

void RetroGamesPage::applyContactFilter()
{
	const QString filter = ui->lineFilter->text().trimmed();
	for (int i = 0; i < ui->treeContacts->topLevelItemCount(); ++i) {
		PlayerRow *row = rowAt(ui->treeContacts, i);
		const bool match = filter.isEmpty() || row->text(0).contains(filter, Qt::CaseInsensitive)
		                   || row->id().contains(filter, Qt::CaseInsensitive);
		row->setHidden(!match && !mInvited.contains(row->id()));
	}
}

QList<QString> RetroGamesPage::checkedContacts() const
{
	return mInvited;
}

void RetroGamesPage::updateSeatSummary()
{
	const GameModule *m = currentModule();
	if (!m) return;
	const int invited = mInvited.size();
	const int minSeats = std::max(m->minPlayers(), invited + 1);
	ui->spinSeats->blockSignals(true);
	ui->spinSeats->setRange(minSeats, m->maxPlayers());
	ui->spinSeats->blockSignals(false);

	if (!m->supportsBots()) {
		ui->labelSeatSummary->setText(tr("You + %n invited", "", invited));
		ui->btnCreate->setEnabled(invited + 1 >= m->minPlayers());
		return;
	}
	const int bots = ui->spinSeats->value() - invited - 1;
	ui->labelSeatSummary->setText(tr("You + %1 invited + %2 computer").arg(invited).arg(bots));
	ui->btnCreate->setEnabled(invited > 0);
}

void RetroGamesPage::createTable(bool withInvites)
{
	const GameModule *m = currentModule();
	if (!m) return;
	const RsGxsId own = GameIdentity::fromString(ui->comboOwnId->currentData().toString());
	QList<RsGxsId> invitees;
	if (withInvites)
		for (const QString &id : mInvited) invitees << GameIdentity::fromString(id);

	QString error;
	const int seats = withInvites ? ui->spinSeats->value() : m->maxPlayers();
	GameSession *session = GameManager::instance()->hostTable(m, own, invitees, seats, &error);
	if (!session) {
		QMessageBox::warning(this, tr("RetroGames"), error);
		return;
	}
	if (!withInvites) session->startGame(); // nobody to wait for
	coolAllTunnels(); // the table holds its own references to the tunnels
	if (withInvites) {
		mInvited.clear();
		syncChecks();
		updateInvitedLabel();
		updateSeatSummary();
	}
}

/* ------------------------------------------------------------------------ */
/* Invitations and tables                                                    */

void RetroGamesPage::refreshInvitations()
{
	ui->treeInvites->clear();
	for (const GameInvitation &inv : GameManager::instance()->invitations()) {
		const GameModule *m = GameRegistry::instance().find(inv.gameId);
		auto *item = new QTreeWidgetItem(ui->treeInvites);
		item->setText(0, inv.hostName);
		item->setIcon(0, QIcon(GameAvatar::forId(GameIdentity::toString(inv.hostId), 48)));
		item->setText(1, m ? m->name() : inv.gameId);
		if (m) item->setIcon(1, m->icon());
		item->setText(2, inv.received.toString(QStringLiteral("HH:mm")));
		item->setData(0, kIdRole, inv.sessionId);
		const QString sid = inv.sessionId;
		auto *join = new QPushButton(tr("Join"));
		join->setToolTip(tr("Join the table"));
		connect(join, &QPushButton::clicked, this, [this, sid] { later([this, sid] { acceptInvitation(sid); }); });
		auto *decline = new QPushButton(tr("Decline"));
		connect(decline, &QPushButton::clicked, this, [this, sid] { later([sid] { GameManager::instance()->declineInvitation(sid); }); });
		ui->treeInvites->setItemWidget(item, kActionColumn, rowActions({ join, decline }));
	}
	const int n = ui->treeInvites->topLevelItemCount();
	ui->groupInvites->setTitle(n ? tr("Invitations (%1)").arg(n) : tr("Invitations"));
	if (n != mNotifyCount) {
		mNotifyCount = n;
		emit notifyCountChanged();   // counter on the RetroGames toolbar button
	}
}

// A row button must not run code that rebuilds the list (and deletes the
// button) while its own clicked() signal is still being delivered.
void RetroGamesPage::later(std::function<void()> fn)
{
	QTimer::singleShot(0, this, std::move(fn));
}

QWidget *RetroGamesPage::rowActions(const QList<QPushButton *> &buttons)
{
	auto *box = new QWidget;
	auto *layout = new QHBoxLayout(box);
	layout->setContentsMargins(2, 1, 2, 1);
	layout->setSpacing(4);
	for (QPushButton *b : buttons) {
		b->setAutoDefault(false);
		b->setFocusPolicy(Qt::NoFocus);
		layout->addWidget(b);
	}
	layout->addStretch();
	return box;
}

UserNotify *RetroGamesPage::createUserNotify(QObject *parent)
{
	return new RetroGamesUserNotify(this, parent);
}

void RetroGamesPage::showInvitation(const QString &sessionId)
{
	if (mInviteDialogs.value(sessionId)) return;
	if (GameSettings::inviteBeep()) QApplication::beep();
	if (!GameSettings::invitePopup()) return;   // Settings: only in the Invitations list
	auto *dlg = new IncomingInviteDialog(sessionId, nullptr);
	mInviteDialogs.insert(sessionId, dlg);
	connect(dlg, &QObject::destroyed, this, [this, sessionId] { mInviteDialogs.remove(sessionId); });
	dlg->show();
	dlg->raise();
}

void RetroGamesPage::acceptInvitation(const QString &sessionId)
{
	QString error;
	if (!GameManager::instance()->acceptInvitation(sessionId, &error))
		QMessageBox::warning(this, tr("RetroGames"), error);
}

void RetroGamesPage::refreshTables()
{
	ui->treeTables->clear();
	for (GameSession *s : GameManager::instance()->sessions()) {
		auto *item = new QTreeWidgetItem(ui->treeTables);
		item->setText(0, s->module()->name());
		item->setIcon(0, s->module()->icon());
		QStringList names;
		for (const GameSeat &seat : s->seats()) names << seat.name;
		item->setText(1, names.join(QStringLiteral(", ")));
		item->setText(2, s->statusText());
		item->setData(0, kIdRole, s->sessionId());
		const QString sid = s->sessionId();
		auto *show = new QPushButton(tr("Show"));
		connect(show, &QPushButton::clicked, this, [this, sid] { later([this, sid] { openTable(sid); }); });
		auto *leave = new QPushButton(tr("Leave"));
		connect(leave, &QPushButton::clicked, this, [this, sid] { later([this, sid] { leaveTable(sid); }); });
		ui->treeTables->setItemWidget(item, kActionColumn, rowActions({ show, leave }));
	}
}

void RetroGamesPage::openTable(const QString &sid)
{
	for (GameSession *s : GameManager::instance()->sessions())
		if (s->sessionId() == sid) s->showWindow();
}

void RetroGamesPage::leaveTable(const QString &sid)
{
	for (GameSession *s : GameManager::instance()->sessions()) {
		if (s->sessionId() != sid) continue;
		if (QMessageBox::question(this, tr("RetroGames"), tr("Leave this table?")) == QMessageBox::Yes)
			s->leaveTable();
		return;
	}
}
