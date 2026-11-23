/*******************************************************************************
 * core/GamePlayers.h                                                          *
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

// "My players": identities the user plays with. Everyone met at a table is
// added automatically; more can be added by hand. Stored in the GUI settings
// of the RetroShare profile. GUI thread only.

#pragma once

#include <QDateTime>
#include <QList>
#include <QObject>
#include <QString>

struct SavedPlayer
{
	QString id;          // GXS id
	QString name;        // nickname when last seen
	QDateTime added;
	QDateTime lastPlayed; // invalid: never played yet
	int games = 0;
};

class GamePlayers : public QObject
{
	Q_OBJECT
public:
	static GamePlayers &instance();

	QList<SavedPlayer> players() const { return mPlayers; } // most recently played first
	bool contains(const QString &id) const;
	bool add(const QString &id, const QString &name);       // false if already there / invalid
	void remove(const QString &id);
	// A game with this identity started: counts it and adds it if needed.
	void recordGame(const QString &id, const QString &name);

signals:
	void changed();

private:
	GamePlayers();
	void load();
	void save();
	void sort();
	int indexOf(const QString &id) const;

	QList<SavedPlayer> mPlayers;
};
