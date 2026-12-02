/*******************************************************************************
 * core/GameSettings.cpp                                                       *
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

#include "core/GameSettings.h"

#include "gui/settings/rsharesettings.h"

namespace GameSettings {

namespace {
const QString kGroup = QStringLiteral("RetroGames");

bool get(const QString &key, bool fallback)
{
	return Settings->valueFromGroup(kGroup, key, fallback).toBool();
}
void set(const QString &key, bool on)
{
	Settings->setValueToGroup(kGroup, key, on);
}
}

bool invitePopup() { return get(QStringLiteral("InvitePopup"), true); }
void setInvitePopup(bool on) { set(QStringLiteral("InvitePopup"), on); }
bool inviteBeep() { return get(QStringLiteral("InviteBeep"), true); }
void setInviteBeep(bool on) { set(QStringLiteral("InviteBeep"), on); }
bool onlyMyPlayers() { return get(QStringLiteral("InvitesOnlyFromMyPlayers"), false); }
void setOnlyMyPlayers(bool on) { set(QStringLiteral("InvitesOnlyFromMyPlayers"), on); }
bool autoAddPlayers() { return get(QStringLiteral("AutoAddPlayers"), true); }
void setAutoAddPlayers(bool on) { set(QStringLiteral("AutoAddPlayers"), on); }
bool tableDebug() { return get(QStringLiteral("TableDebugButton"), false); }
void setTableDebug(bool on) { set(QStringLiteral("TableDebugButton"), on); }

bool sound(const QString &key) { return key.isEmpty() || get(key, true); }
void setSound(const QString &key, bool on) { if (!key.isEmpty()) set(key, on); }

} // namespace GameSettings
