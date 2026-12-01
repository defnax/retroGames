/*******************************************************************************
 * core/GamePlayers.cpp                                                        *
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

#include "core/GamePlayers.h"
#include "core/GameSettings.h"

#include "gui/settings/rsharesettings.h"

#include <QVariantList>
#include <QVariantMap>

#include <algorithm>

#include <retroshare/rsidentity.h>

namespace {
const QString kGroup = QStringLiteral("RetroGames");
const QString kKey = QStringLiteral("Players");
constexpr int kMaxPlayers = 500;

bool validId(const QString &id)
{
	if (id.size() != 32) return false;
	const RsGxsId gxs(id.toStdString());
	return !gxs.isNull() && !(rsIdentity && rsIdentity->isOwnId(gxs));
}
}

GamePlayers &GamePlayers::instance()
{
	static GamePlayers *players = new GamePlayers; // lives as long as the GUI
	return *players;
}

GamePlayers::GamePlayers()
{
	load();
}

void GamePlayers::load()
{
	mPlayers.clear();
	const QVariantList list = Settings->valueFromGroup(kGroup, kKey, QVariantList()).toList();
	for (const QVariant &v : list) {
		const QVariantMap m = v.toMap();
		SavedPlayer p;
		p.id = m.value(QStringLiteral("id")).toString().toLower();
		p.name = m.value(QStringLiteral("name")).toString().left(64);
		p.added = QDateTime::fromString(m.value(QStringLiteral("added")).toString(), Qt::ISODate);
		p.lastPlayed = QDateTime::fromString(m.value(QStringLiteral("last")).toString(), Qt::ISODate);
		p.games = std::max(0, m.value(QStringLiteral("games")).toInt());
		if (p.id.size() == 32 && indexOf(p.id) < 0) mPlayers.push_back(p);
	}
	sort();
}

void GamePlayers::save()
{
	QVariantList list;
	for (const SavedPlayer &p : mPlayers) {
		QVariantMap m;
		m.insert(QStringLiteral("id"), p.id);
		m.insert(QStringLiteral("name"), p.name);
		m.insert(QStringLiteral("added"), p.added.toString(Qt::ISODate));
		if (p.lastPlayed.isValid()) m.insert(QStringLiteral("last"), p.lastPlayed.toString(Qt::ISODate));
		m.insert(QStringLiteral("games"), p.games);
		list.push_back(m);
	}
	Settings->setValueToGroup(kGroup, kKey, list);
	emit changed();
}

void GamePlayers::sort()
{
	// Recently played first, then those never played (newest additions first).
	std::stable_sort(mPlayers.begin(), mPlayers.end(), [](const SavedPlayer &a, const SavedPlayer &b) {
		const QDateTime ka = a.lastPlayed.isValid() ? a.lastPlayed : a.added;
		const QDateTime kb = b.lastPlayed.isValid() ? b.lastPlayed : b.added;
		return ka > kb;
	});
	while (mPlayers.size() > kMaxPlayers) mPlayers.removeLast();
}

int GamePlayers::indexOf(const QString &id) const
{
	for (int i = 0; i < mPlayers.size(); ++i)
		if (mPlayers[i].id == id) return i;
	return -1;
}

bool GamePlayers::contains(const QString &id) const
{
	return indexOf(id.toLower()) >= 0;
}

bool GamePlayers::add(const QString &rawId, const QString &name)
{
	const QString id = rawId.trimmed().toLower();
	if (!validId(id) || indexOf(id) >= 0) return false;
	SavedPlayer p;
	p.id = id;
	p.name = name.left(64);
	p.added = QDateTime::currentDateTime();
	mPlayers.push_back(p);
	sort();
	save();
	return true;
}

void GamePlayers::remove(const QString &id)
{
	const int i = indexOf(id.toLower());
	if (i < 0) return;
	mPlayers.removeAt(i);
	save();
}

void GamePlayers::recordGame(const QString &rawId, const QString &name)
{
	const QString id = rawId.trimmed().toLower();
	if (!validId(id)) return;
	int i = indexOf(id);
	if (i < 0) {
		if (!GameSettings::autoAddPlayers()) return;   // only keep track of saved players
		SavedPlayer p;
		p.id = id;
		p.added = QDateTime::currentDateTime();
		mPlayers.push_back(p);
		i = mPlayers.size() - 1;
	}
	SavedPlayer &p = mPlayers[i];
	if (!name.isEmpty()) p.name = name.left(64);
	p.games += 1;
	p.lastPlayed = QDateTime::currentDateTime();
	sort();
	save();
}
